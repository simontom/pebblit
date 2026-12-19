// "Pat pat": the double-tap part of MotionGestures (motion.h). A knock is the moment the acceleration
// jumps away from its resting value; the case may tremble after it. See the tuning notes in motion.h.
#include "motion.h"
#include "motion_math.h"

namespace pet {

using motion_math::isqrt;
using motion_math::makeDeadline;

// The resting vector follows slow changes (a new angle) in ~10 samples; a knock barely moves it.
void MotionGestures::trackTapBase(const int16_t a[3]) {
  for (int i = 0; i < 3; ++i) tapBase_[i] = int16_t(tapBase_[i] + (a[i] - tapBase_[i]) / 8);
}

void MotionGestures::note(TapNote n, int32_t jolt, uint32_t ms, char why) {
  trace_.note = n;
  trace_.jolt = int16_t(jolt > 32767 ? 32767 : jolt);
  trace_.ms = uint16_t(ms > 65535u ? 65535u : ms);
  trace_.why = why;
  ++trace_.seq;
}

// Paused by a button, the pat cooldown, a confirmed fall or toss, a shake in progress (3+ peaks: each
// firm knock of a pat may add one), or a bang harder than any pat.
bool MotionGestures::tapPaused(uint32_t now, int32_t dev, bool locked, char* why) const {
  if (locked) *why = 'b';
  else if (tapCooldownUntil_ != 0) *why = 'c';
  else if (fallConfirmed_ || fallState_ == FallState::WaitCatch) *why = 'f';  // a knock's rebound may dip
  else if (recentShakePeaks(now, 500) >= 3) *why = 's';
  else if (dev > kTapMaxMg) *why = 'h';
  else return false;
  return true;
}

bool MotionGestures::detectDoubleTap(uint32_t now, const int16_t a[3], int32_t mag, bool locked) {
  int32_t dev = mag - 1000;
  if (dev < 0) dev = -dev;
  if (!hasTapBase_) {
    for (int i = 0; i < 3; ++i) tapBase_[i] = a[i];
    hasTapBase_ = true;
    return false;
  }
  uint32_t sq = 0;
  for (int i = 0; i < 3; ++i) {
    int32_t d = int32_t(a[i]) - tapBase_[i];
    sq += uint32_t(d * d);
  }
  const int32_t jolt = isqrt(sq);  // any direction: screen, top or side of the case
  char why = 0;
  if (tapPaused(now, dev, locked, &why)) {
    if (tapState_ == TapState::Idle && jolt - prevJolt_ >= kTapRiseMg) note(TapNote::Paused, jolt, 0, why);
    if (jolt >= kTapQuietMg) lastLoudMs_ = now;
    tapState_ = TapState::Idle;
    prevJolt_ = jolt;
    tapLoud_ = false;  // the settle time starts afresh after the pause
    // A button restarts the rest here; otherwise keep following it, so a firm jolt that caused the
    // pause never becomes the rest (and the next sample a phantom first tap).
    if (locked) {
      for (int i = 0; i < 3; ++i) tapBase_[i] = a[i];
    } else {
      trackTapBase(a);
    }
    return false;
  }
  return stepTap(now, a, jolt);
}

// Follows the resting value while quiet. Moving for kTapSettleMs after the last knock restarts it at
// the current vector (a push, a new angle, a hand that tilted with the knock); returns true then.
bool MotionGestures::settleRest(uint32_t now, const int16_t a[3], int32_t jolt) {
  if (jolt < kTapQuietMg) {
    tapLoud_ = false;
    trackTapBase(a);
    return false;
  }
  if (!tapLoud_) {
    tapLoud_ = true;
    tapLoudSinceMs_ = now;
    return false;
  }
  if (now - tapLoudSinceMs_ <= kTapSettleMs) return false;
  for (int i = 0; i < 3; ++i) tapBase_[i] = a[i];
  prevJolt_ = 0;
  tapLoud_ = false;
  return true;
}

// One sample through the pat steps: knock, a second knock within kTapMaxGapMs at least a third as firm
// (the first one's trembling is not a knock), then no third knock for kTapConfirmMs.
bool MotionGestures::stepTap(uint32_t now, const int16_t a[3], int32_t jolt) {
  const int32_t rise = jolt - prevJolt_;
  prevJolt_ = jolt;
  const uint32_t stillMs = now - lastLoudMs_;  // how long the case was at rest before this sample
  if (jolt >= kTapQuietMg) lastLoudMs_ = now;
  bool knock = rise >= kTapRiseMg && jolt <= kTapMaxMg;
  if (knock) tapLoudSinceMs_ = now;  // each knock restarts the settle time (the case trembles in a hand)
  if (tapState_ != TapState::Idle && now - lastKnockMs_ <= kTapRingMs) {
    if (jolt > knockPeak_) knockPeak_ = jolt;  // a knock may peak a sample late
    if (knock) note(TapNote::TooSoon, jolt, now - tapFirstMs_);  // the case ringing after the last knock
    knock = false;
  }
  if (settleRest(now, a, jolt) && tapState_ == TapState::One) {  // a push or handling, not a pat
    note(TapNote::TooLong, jolt, now - tapLoudSinceMs_);
    tapState_ = TapState::Idle;
    return false;
  }
  if (tapState_ == TapState::One && now - tapFirstMs_ > kTapMaxGapMs) {
    tapState_ = TapState::Idle;
    note(TapNote::NoSecond, 0, now - tapFirstMs_);
  }
  switch (tapState_) {
    case TapState::Idle:
      if (knock && stillMs < kTapStillMs) {
        note(TapNote::Busy, jolt, stillMs);  // moving, carried or handled: not the start of a pat
      } else if (knock) {
        tapState_ = TapState::One;
        tapFirstMs_ = lastKnockMs_ = now;
        knockPeak_ = jolt;
        note(TapNote::Knock, jolt);
      } else if (rise >= kTapRiseMg / 2 && trace_.note != TapNote::Soft) {
        note(TapNote::Soft, jolt);
      }
      return false;
    case TapState::One:
      if (knock && jolt * 3 >= knockPeak_) {
        tapState_ = TapState::Two;
        lastKnockMs_ = now;
        note(TapNote::Second, jolt, now - tapFirstMs_);
      } else if (knock) {
        note(TapNote::Weak, jolt, now - tapFirstMs_);
      }
      return false;
    case TapState::Two:  // a pat is two knocks; a third one soon after is a rhythm such as walking
      if (knock) {
        tapState_ = TapState::Idle;
        tapCooldownUntil_ = makeDeadline(now, kTapConfirmMs);  // let the rhythm pass before re-arming
        note(TapNote::Third, jolt, now - lastKnockMs_);
      } else if (now - lastKnockMs_ >= kTapConfirmMs) {
        tapState_ = TapState::Idle;
        tapCooldownUntil_ = makeDeadline(now, kTapCooldownMs);
        note(TapNote::Pat);
        return true;
      }
      return false;
  }
  return false;
}

}  // namespace pet
