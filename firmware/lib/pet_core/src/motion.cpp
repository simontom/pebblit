#include "motion.h"

#include "time_math.h"

namespace pet {

namespace {
int32_t isqrt(uint32_t v) {
  uint32_t r = 0, b = 1u << 30;
  while (b > v) b >>= 2;
  while (b) {
    if (v >= r + b) {
      v -= r + b;
      r = (r >> 1) + b;
    } else {
      r >>= 1;
    }
    b >>= 2;
  }
  return int32_t(r);
}

uint32_t makeDeadline(uint32_t now, uint32_t ms) {
  uint32_t u = now + ms;
  return u ? u : 1u;
}
}  // namespace

void MotionGestures::updateTiltAndLean(uint32_t now, int tilt, int up) {
  // --- active tilt movement (a steady resting tilt does not count as activity)
  tiltMoved_ = false;
  if (!hasTiltAnchor_) {
    tiltAnchorMg_ = int16_t(tilt);
    hasTiltAnchor_ = true;
  } else {
    int d = tilt - tiltAnchorMg_;
    if (d >= kTiltMoveMg || d <= -kTiltMoveMg) {
      tiltAnchorMg_ = int16_t(tilt);
      tiltMoved_ = true;
    }
  }

  // --- lean (only while roughly screen-up)
  int8_t want = lean_;
  if (up < 300) want = 0;
  else if (tilt > kTiltOnMg) want = 1;
  else if (tilt < -kTiltOnMg) want = -1;
  else if (tilt < kTiltOffMg && tilt > -kTiltOffMg) want = 0;
  if (want != pendingLean_) {
    pendingLean_ = want;
    leanSinceMs_ = now;
  }
  if (pendingLean_ != lean_ && now - leanSinceMs_ >= kTiltHoldMs) lean_ = pendingLean_;
}

uint8_t MotionGestures::recentShakePeaks(uint32_t now, uint32_t windowMs) const {
  uint8_t recent = 0;
  for (uint8_t i = 0; i < peakCount_; ++i)
    if (now - peaks_[i] <= windowMs) ++recent;
  return recent;
}

bool MotionGestures::detectTossCatch(uint32_t now, int32_t mag, bool locked) {
  switch (fallState_) {
    case FallState::Idle:
      if (!locked && tossCooldownUntil_ == 0 && mag < kFreeFallMg && recentShakePeaks(now, 600) < 2) {
        fallState_ = FallState::Falling;
        fallStartMs_ = now;
        fallConfirmed_ = false;
      }
      return false;
    case FallState::Falling: {
      uint32_t dur = now - fallStartMs_;
      if (mag < kFreeFallMg) {
        if (dur > kFreeFallMaxMs) {
          fallState_ = FallState::Idle;
          fallConfirmed_ = false;
          return false;
        }
        if (!fallConfirmed_ && dur >= kFreeFallMinMs) {
          fallConfirmed_ = true;
          peakCount_ = 0;
          inPeak_ = false;
        }
        return false;
      }
      if (dur < kFreeFallMinMs || dur > kFreeFallMaxMs) {
        fallState_ = FallState::Idle;
        fallConfirmed_ = false;
        return false;
      }
      peakCount_ = 0;
      inPeak_ = false;
      fallConfirmed_ = false;
      if (mag >= kCatchMagMg) {
        fallState_ = FallState::Idle;
        tossCooldownUntil_ = makeDeadline(now, kTossCooldownMs);
        shakeSuppressUntil_ = makeDeadline(now, kTossShakeSuppressMs);
        return true;
      }
      fallState_ = FallState::WaitCatch;
      catchDeadlineMs_ = makeDeadline(now, kCatchWindowMs);
      return false;
    }
    case FallState::WaitCatch:
      if (catchDeadlineMs_ == 0 || pet::timeReached(now, catchDeadlineMs_)) {
        fallState_ = FallState::Idle;
        catchDeadlineMs_ = 0;
        return false;
      }
      if (mag >= kCatchMagMg) {
        fallState_ = FallState::Idle;
        catchDeadlineMs_ = 0;
        tossCooldownUntil_ = makeDeadline(now, kTossCooldownMs);
        shakeSuppressUntil_ = makeDeadline(now, kTossShakeSuppressMs);
        peakCount_ = 0;
        inPeak_ = false;
        return true;
      }
      return false;
  }
  return false;
}

bool MotionGestures::detectShake(uint32_t now, int32_t mag, bool suppress) {
  // --- shake: several strong acceleration peaks inside a short window
  int32_t sdev = mag - 1000;
  int32_t dev = sdev < 0 ? -sdev : sdev;
  int8_t sign = sdev < 0 ? -1 : 1;
  // a new peak: after calming down, or when the swing flips straight from push to free-fall. It must
  // last 2 samples: a shake swings for tens of ms, a firm knock on the case is a single blip.
  const bool newPeak = dev > kShakePeakMg && (!inPeak_ || sign != peakSign_);
  if (!newPeak) pendPeakSign_ = 0;  // only back-to-back samples make a peak
  if (newPeak && pendPeakSign_ != sign) {
    pendPeakSign_ = sign;
  } else if (newPeak) {
    pendPeakSign_ = 0;
    inPeak_ = true;
    peakSign_ = sign;
    if (!suppress) {
      if (peakCount_ == 8) {
        for (int i = 1; i < 8; ++i) peaks_[i - 1] = peaks_[i];
        peakCount_ = 7;
      }
      peaks_[peakCount_++] = now;
    }
  } else if (inPeak_ && dev < kShakePeakMg / 2) {
    inPeak_ = false;
  }
  if (!suppress && recentShakePeaks(now, kShakeWindowMs) >= kShakePeaks &&
      (!lastShakeMs_ || now - lastShakeMs_ > 2000)) {
    lastShakeMs_ = now;
    peakCount_ = 0;
    return true;
  }
  return false;
}

// The resting vector follows slow changes (a new angle) in ~10 samples; a tap's edge barely moves it.
void MotionGestures::trackTapBase(const int16_t a[3]) {
  for (int i = 0; i < 3; ++i) tapBase_[i] = int16_t(tapBase_[i] + (a[i] - tapBase_[i]) / 8);
}

bool MotionGestures::detectDoubleTap(uint32_t now, const int16_t a[3], int32_t mag, bool locked) {
  int32_t dev = mag - 1000;
  if (dev < 0) dev = -dev;
  // Paused by a shake in progress (3+ peaks: each firm knock of a pat may add one) or a bang harder than
  // any pat.
  if (locked || fallState_ != FallState::Idle || tapCooldownUntil_ != 0 || recentShakePeaks(now, 500) >= 3 ||
      dev > kTapMaxMg || !hasTapBase_) {
    tapState_ = TapState::Idle;
    // Paused. A button (or the first sample) restarts the rest here; otherwise keep following it, so a
    // firm jolt that caused the pause never becomes the rest (and the next sample a phantom first tap).
    if (locked || !hasTapBase_) {
      for (int i = 0; i < 3; ++i) tapBase_[i] = a[i];
    } else {
      trackTapBase(a);
    }
    hasTapBase_ = true;
    return false;
  }
  uint32_t sq = 0;
  for (int i = 0; i < 3; ++i) {
    int32_t d = int32_t(a[i]) - tapBase_[i];
    sq += uint32_t(d * d);
  }
  const int32_t jolt = isqrt(sq);  // any direction: screen, top or side of the case
  const bool spike = jolt >= kTapSpikeMg && jolt <= kTapMaxMg;
  const bool quiet = jolt < kTapQuietMg;

  switch (tapState_) {
    case TapState::Idle:
      if (spike) {
        tapState_ = TapState::Pulse1;
        tapPhaseStartMs_ = now;
      } else {
        trackTapBase(a);
      }
      return false;
    case TapState::Pulse1:
      if (jolt > kTapMaxMg || now - tapPhaseStartMs_ > kTapMaxPulseMs) {  // a push or a move, not a pat
        tapState_ = TapState::Idle;
        for (int i = 0; i < 3; ++i) tapBase_[i] = a[i];
      }
      else if (quiet) { tapState_ = TapState::WaitSecond; tapPhaseStartMs_ = now; }
      return false;
    case TapState::WaitSecond: {
      uint32_t gap = now - tapPhaseStartMs_;
      if (gap > kTapMaxGapMs) tapState_ = TapState::Idle;
      else if (spike) {
        if (gap < kTapMinGapMs) tapState_ = TapState::Idle;
        else { tapState_ = TapState::Pulse2; tapPhaseStartMs_ = now; }
      } else if (jolt >= kTapSpikeMg) {
        tapState_ = TapState::Idle;
      }
      return false;
    }
    case TapState::Pulse2:
      if (jolt > kTapMaxMg || now - tapPhaseStartMs_ > kTapMaxPulseMs) tapState_ = TapState::Idle;
      else if (quiet) { tapState_ = TapState::Confirm; tapPhaseStartMs_ = now; }
      return false;
    case TapState::Confirm:  // a pat is two jolts; a third one soon after is a footstep rhythm
      if (spike) {
        tapState_ = TapState::Idle;
        tapCooldownUntil_ = makeDeadline(now, kTapConfirmMs);  // let the rhythm pass before re-arming
      } else if (now - tapPhaseStartMs_ >= kTapConfirmMs) {
        tapState_ = TapState::Idle;
        tapCooldownUntil_ = makeDeadline(now, kTapCooldownMs);
        return true;
      }
      return false;
  }
  return false;
}

Motion MotionGestures::detectFaceOrientation(uint32_t now, int up) {
  // --- face-down for kFaceDownMs (and back up)
  if (!faceDown_) {
    if (up < -800) {
      if (!downTiming_) {
        downTiming_ = true;
        downSinceMs_ = now;
      } else if (now - downSinceMs_ >= kFaceDownMs) {
        faceDown_ = true;
        downTiming_ = false;
        return Motion::FaceDown;
      }
    } else {
      downTiming_ = false;
    }
  } else if (up > 300) {
    faceDown_ = false;
    return Motion::FaceUp;
  }
  return Motion::None;
}

Motion MotionGestures::update(uint32_t now, int16_t x, int16_t y, int16_t z) {
  const int16_t a[3] = {x, y, z};
  const int tilt = a[cal_.tiltAxis] * cal_.tiltSign;
  const int up = a[cal_.upAxis] * cal_.upSign;
  const int32_t mag = isqrt(uint32_t(int32_t(x) * x + int32_t(y) * y + int32_t(z) * z));

  if (lockUntil_ != 0 && pet::timeReached(now, lockUntil_)) lockUntil_ = 0;
  if (tapCooldownUntil_ != 0 && pet::timeReached(now, tapCooldownUntil_)) tapCooldownUntil_ = 0;
  if (tossCooldownUntil_ != 0 && pet::timeReached(now, tossCooldownUntil_)) tossCooldownUntil_ = 0;
  if (shakeSuppressUntil_ != 0 && pet::timeReached(now, shakeSuppressUntil_)) shakeSuppressUntil_ = 0;
  const bool locked = lockUntil_ != 0;

  updateTiltAndLean(now, tilt, up);
  const bool toss = detectTossCatch(now, mag, locked);
  const bool suppressShake = locked || fallConfirmed_ || fallState_ == FallState::WaitCatch || shakeSuppressUntil_ != 0;
  const bool shake = detectShake(now, mag, suppressShake);
  const bool tap = detectDoubleTap(now, a, mag, locked);
  const Motion face = detectFaceOrientation(now, up);

  if (toss || shake) {  // the board bobs as it settles: those are not pats
    tapState_ = TapState::Idle;
    tapCooldownUntil_ = makeDeadline(now, kTapHoldOffMs);
  }
  if (face != Motion::None) return face;
  if (toss) return Motion::TossCatch;
  if (shake) return Motion::Shake;
  if (tap) return Motion::DoubleTap;
  return Motion::None;
}

void RockDetector::reset() {
  drowsy_ = 0;
  sway_ = 0;
  lastSide_ = 0;
  hasPeak_ = false;
  lastPeakMs_ = 0;
  prevHalfMs_ = 0;
  lastDecayMs_ = 0;
  tooFastUntilMs_ = 0;
  nudgeSwayUntilMs_ = 0;
  lastJoltMs_ = 0;
  hasJolt_ = false;
  imuTiltActive_ = false;
}

bool RockDetector::tooFast(uint32_t nowMs) const {
  return tooFastUntilMs_ != 0 && !pet::timeReached(nowMs, tooFastUntilMs_);
}

void RockDetector::markTooFast(uint32_t nowMs, uint8_t penalty) {
  uint32_t u = nowMs + kTooFastShowMs;
  tooFastUntilMs_ = u ? u : 1u;
  drowsy_ = drowsy_ > penalty ? uint8_t(drowsy_ - penalty) : 0;
  prevHalfMs_ = 0;
}

void RockDetector::recordSwing(uint32_t nowMs, int8_t side) {
  lastSide_ = side;
  if (!hasPeak_) {
    hasPeak_ = true;
    lastPeakMs_ = nowMs;
    lastDecayMs_ = nowMs;
    drowsy_ = drowsy_ + 8 > 100 ? 100 : uint8_t(drowsy_ + 8);
    return;
  }
  uint32_t dt = nowMs - lastPeakMs_;
  lastPeakMs_ = nowMs;
  lastDecayMs_ = nowMs;
  if (dt < kMinHalfMs) {
    markTooFast(nowMs, 5);
    return;
  }
  if (dt <= kMaxHalfMs) {
    bool steady = false;
    if (prevHalfMs_ >= kMinHalfMs && prevHalfMs_ <= kMaxHalfMs) {
      uint32_t diff = dt > prevHalfMs_ ? (dt - prevHalfMs_) : (prevHalfMs_ - dt);
      steady = diff * 100u <= prevHalfMs_ * 35u;
    }
    prevHalfMs_ = dt;
    uint8_t gain = steady ? 18 : 12;
    drowsy_ = drowsy_ + gain > 100 ? 100 : uint8_t(drowsy_ + gain);
  } else {
    prevHalfMs_ = 0;
    drowsy_ = drowsy_ + 6 > 100 ? 100 : uint8_t(drowsy_ + 6);
  }
}

bool RockDetector::update(uint32_t nowMs, int16_t x, int16_t y, int16_t z, const ImuCal& cal, bool flipped) {
  const int16_t a[3] = {x, y, z};
  int tilt = a[cal.tiltAxis] * cal.tiltSign;
  if (flipped) tilt = -tilt;
  const int up = a[cal.upAxis] * cal.upSign;

  // Map gentle tilt to visual cradle sway (-8..+8 logical px), preserving desk button-nudge sway while flat.
  int absTilt = tilt < 0 ? -tilt : tilt;
  bool nudgeHold = nudgeSwayUntilMs_ != 0 && !pet::timeReached(nowMs, nudgeSwayUntilMs_);
  if (!nudgeHold || absTilt >= 100) {
    nudgeSwayUntilMs_ = 0;
    int s = tilt / 60;
    if (s > 8) s = 8;
    if (s < -8) s = -8;
    sway_ = int8_t(s);
    imuTiltActive_ = absTilt >= 60;
  }

  // Rough shake guard: sudden jolts startle instead of lulling.
  int32_t mag = isqrt(uint32_t(int32_t(x) * x + int32_t(y) * y + int32_t(z) * z));
  int32_t dev = mag - 1000;
  if (dev < 0) dev = -dev;
  if (dev > kJoltMg) {
    if (!hasJolt_ || nowMs - lastJoltMs_ >= 350) {
      hasJolt_ = true;
      lastJoltMs_ = nowMs;
      markTooFast(nowMs, 10);
    }
    return false;
  }

  // Only count gentle rocking while roughly screen-up.
  if (up > 250) {
    if (tilt >= kPeakMg && lastSide_ != 1) recordSwing(nowMs, 1);
    else if (tilt <= -kPeakMg && lastSide_ != -1) recordSwing(nowMs, -1);
  }
  tick(nowMs);
  return done();
}

bool RockDetector::nudge(uint32_t nowMs) {
  int8_t nextSide = lastSide_ == 1 ? -1 : 1;
  sway_ = int8_t(nextSide * 6);
  uint32_t hold = nowMs + 500;
  nudgeSwayUntilMs_ = hold ? hold : 1u;
  imuTiltActive_ = false;
  recordSwing(nowMs, nextSide);
  return done();
}

void RockDetector::tick(uint32_t nowMs) {
  if (tooFastUntilMs_ != 0 && pet::timeReached(nowMs, tooFastUntilMs_)) tooFastUntilMs_ = 0;
  if (nudgeSwayUntilMs_ != 0 && pet::timeReached(nowMs, nudgeSwayUntilMs_)) nudgeSwayUntilMs_ = 0;
  if (drowsy_ > 0 && hasPeak_ && nowMs - lastPeakMs_ >= kIdleDecayStartMs) {
    if (nowMs - lastDecayMs_ >= kIdleDecayStepMs) {
      lastDecayMs_ = nowMs;
      --drowsy_;
    }
  }
  if (!imuTiltActive_ && hasPeak_ && nowMs - lastPeakMs_ > 400) {
    if (sway_ > 0) --sway_;
    else if (sway_ < 0) ++sway_;
  }
}

}  // namespace pet
