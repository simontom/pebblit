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

bool MotionGestures::detectShake(uint32_t now, int16_t x, int16_t y, int16_t z, bool locked) {
  // --- shake: several strong acceleration peaks inside a short window
  int32_t mag = isqrt(uint32_t(int32_t(x) * x + int32_t(y) * y + int32_t(z) * z));
  int32_t sdev = mag - 1000;
  int32_t dev = sdev < 0 ? -sdev : sdev;
  int8_t sign = sdev < 0 ? -1 : 1;
  // a new peak: after calming down, or when the swing flips straight from push to free-fall
  if (dev > kShakePeakMg && (!inPeak_ || sign != peakSign_)) {
    inPeak_ = true;
    peakSign_ = sign;
    if (!locked) {
      if (peakCount_ == 8) {
        for (int i = 1; i < 8; ++i) peaks_[i - 1] = peaks_[i];
        peakCount_ = 7;
      }
      peaks_[peakCount_++] = now;
    }
  } else if (inPeak_ && dev < kShakePeakMg / 2) {
    inPeak_ = false;
  }
  uint8_t recent = 0;
  for (uint8_t i = 0; i < peakCount_; ++i)
    if (now - peaks_[i] <= kShakeWindowMs) ++recent;
  if (recent >= kShakePeaks && (!lastShakeMs_ || now - lastShakeMs_ > 2000)) {
    lastShakeMs_ = now;
    peakCount_ = 0;
    return true;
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
  if (lockUntil_ != 0 && pet::timeReached(now, lockUntil_)) lockUntil_ = 0;
  const bool locked = lockUntil_ != 0;

  updateTiltAndLean(now, tilt, up);
  if (detectShake(now, x, y, z, locked)) return Motion::Shake;
  return detectFaceOrientation(now, up);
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
