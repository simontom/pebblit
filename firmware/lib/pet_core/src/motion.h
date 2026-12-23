// Motion gestures from the accelerometer (PLAN.md M5). Pure C++: fed with samples in mg at ~50 Hz.
// The axis mapping comes from the on-device "Motion setup" (imucal): which raw axis is the
// left/right tilt axis and which is "screen up", with signs.
#pragma once
#include <cstdint>

namespace pet {

struct ImuCal {
  uint8_t tiltAxis = 0;   // 0 x, 1 y, 2 z
  int8_t tiltSign = 1;    // +1: positive raw value = tilted to the RIGHT
  uint8_t upAxis = 2;
  int8_t upSign = 1;      // +1: positive raw value = screen facing up
  bool valid = false;
};

enum class Motion : uint8_t { None, Shake, FaceDown, FaceUp, DoubleTap, TossCatch };

// What the double-tap detector last decided, for tuning on the board (console "taplog on").
enum class TapNote : uint8_t {
  None,
  Soft,      // a jolt too small to be a tap (jolt)
  Knock,     // first tap began (jolt)
  TooLong,   // kept moving: a push or handling, not a pat (ms)
  NoSecond,  // no second tap in time (ms since the first)
  TooSoon,   // an echo of the last knock, ignored (ms since the first)
  Second,    // second tap began (jolt, ms since the first)
  Weak,      // a later knock under a third of the first: its trembling, not a second tap (jolt, ms)
  Third,     // a third jolt soon after: a rhythm such as walking (ms)
  Pat,       // confirmed
  Paused,    // a jolt while pats are paused (jolt; why: b button, c cooldown, s shake, h bang, f fall)
  Busy,      // a knock while the case was moving (jolt, ms since it last moved): no pat starts
};
struct TapTrace {
  uint16_t seq = 0;  // bumps on every new note
  TapNote note = TapNote::None;
  int16_t jolt = 0;
  uint16_t ms = 0;
  char why = 0;
};

class MotionGestures {
 public:
  static constexpr int kTiltOnMg = 350, kTiltOffMg = 200;  // hysteresis
  static constexpr int kTiltMoveMg = 80;                   // ~5 deg change counts as active tilting
  static constexpr uint32_t kTiltHoldMs = 250;
  static constexpr int kShakePeakMg = 800;                 // |a| - 1 g
  static constexpr uint8_t kShakePeaks = 4;
  static constexpr uint32_t kShakeWindowMs = 1200;
  static constexpr uint32_t kFaceDownMs = 4000;  // user: 4 s (2026-12-12)
  static constexpr uint32_t kLockoutMs = 150;              // after any button edge
  // Double-tap ("pat pat"): two knocks in any direction, at any angle, no Motion setup needed. A knock
  // is the moment the acceleration jumps away from its resting value ("jolt"); the case may keep
  // trembling after it, which does not matter. Tuned from knocks traced on the board (2026-12-19):
  // real second knocks come 120-280 ms after the first, echoes within ~100 ms, firm knocks reach 4.3 g.
  static constexpr int kTapRiseMg = 400;    // the jolt grows at least this much in one sample (a knock)
  static constexpr int kTapMaxMg = 5000;    // only a harder bang is not a knock
  static constexpr int kTapQuietMg = 140;   // at rest: the resting value follows slow tilts
  static constexpr uint32_t kTapRingMs = 110;     // the case's own echo of a knock, not a new knock
  static constexpr uint32_t kTapSettleMs = 300;   // moving this long after a knock: a push or handling
  static constexpr uint32_t kTapMaxGapMs = 300;   // the second knock comes this soon (traced: 120-270 ms)
  static constexpr uint32_t kTapStillMs = 150;    // a pat starts from a still case (not while handling)
  static constexpr uint32_t kTapCooldownMs = 2000;
  static constexpr uint32_t kTapConfirmMs = 450;  // then no third knock (longer than any gap: walking)
  static constexpr uint32_t kTapHoldOffMs = 1000;  // no pats right after a shake or a toss (settling bobs)
  // Gentle free-fall / toss-catch splash thresholds
  static constexpr int kFreeFallMg = 350;
  static constexpr uint32_t kFreeFallMinMs = 120;
  static constexpr uint32_t kFreeFallMaxMs = 700;
  static constexpr int kCatchMagMg = 1350;
  static constexpr uint32_t kCatchWindowMs = 200;
  static constexpr uint32_t kTossCooldownMs = 10000;
  static constexpr uint32_t kTossShakeSuppressMs = 400;

  void setCal(const ImuCal& c) { cal_ = c; }
  const ImuCal& cal() const { return cal_; }
  void buttonEdge(uint32_t nowMs) {
    uint32_t u = nowMs + kLockoutMs;
    lockUntil_ = u ? u : 1u;
  }
  // Feed one sample; returns an event (at most one per sample).
  Motion update(uint32_t nowMs, int16_t x, int16_t y, int16_t z);
  int8_t lean() const { return lean_; }  // -1 left, 0 level, +1 right (debounced)
  bool tiltMoved() const { return tiltMoved_; }  // true on samples where tilt changed >= kTiltMoveMg
  // The samples stopped for a while: every half-seen gesture starts over. Shake peaks stay: they expire by
  // themselves (kShakeWindowMs), and until then they keep the rest of a shake from looking like a toss.
  void resetAfterGap() {
    hasTiltAnchor_ = false;
    pendingLean_ = lean_;
    inPeak_ = false;
    pendPeakSign_ = 0;
    tiltMoved_ = false;
    tapState_ = TapState::Idle;
    hasTapBase_ = false;
    fallState_ = FallState::Idle;
    fallConfirmed_ = false;
    catchDeadlineMs_ = 0;
    downTiming_ = false;  // a finished face-down stays (faceDown_), so it is not reported twice
  }
  bool faceDown() const { return faceDown_; }
  const TapTrace& tapTrace() const { return trace_; }

 private:
  enum class TapState : uint8_t { Idle, One, Two };
  enum class FallState : uint8_t { Idle, Falling, WaitCatch };

  void updateTiltAndLean(uint32_t nowMs, int tilt, int up);
  void trackTapBase(const int16_t a[3]);
  void note(TapNote n, int32_t jolt = 0, uint32_t ms = 0, char why = 0);
  bool tapPaused(uint32_t nowMs, int32_t dev, bool locked, char* why) const;
  uint8_t recentShakePeaks(uint32_t nowMs, uint32_t windowMs) const;
  bool detectTossCatch(uint32_t nowMs, int32_t mag, bool locked);
  bool detectShake(uint32_t nowMs, int32_t mag, bool suppress);
  bool detectDoubleTap(uint32_t nowMs, const int16_t a[3], int32_t mag, bool locked);
  bool stepTap(uint32_t nowMs, const int16_t a[3], int32_t jolt);
  bool settleRest(uint32_t nowMs, const int16_t a[3], int32_t jolt);
  Motion detectFaceOrientation(uint32_t nowMs, int up);

  ImuCal cal_;
  int8_t lean_ = 0, pendingLean_ = 0;
  uint32_t leanSinceMs_ = 0;
  int16_t tiltAnchorMg_ = 0;
  bool hasTiltAnchor_ = false, tiltMoved_ = false;
  uint32_t peaks_[8] = {};
  uint8_t peakCount_ = 0;
  bool inPeak_ = false;
  int8_t peakSign_ = 0;
  int8_t pendPeakSign_ = 0;  // a shake peak counts once it lasts 2 samples (a knock is a 1-sample blip)
  uint32_t lastShakeMs_ = 0;
  bool faceDown_ = false, downTiming_ = false;
  uint32_t downSinceMs_ = 0;
  uint32_t lockUntil_ = 0;
  // Double-tap state
  TapState tapState_ = TapState::Idle;
  bool hasTapBase_ = false;
  int16_t tapBase_[3] = {};
  uint32_t tapCooldownUntil_ = 0;  // set with any of three lengths, checked against the longest
  static_assert(kTapCooldownMs >= kTapHoldOffMs && kTapCooldownMs >= kTapConfirmMs, "a pat pause would end at once");
  uint32_t tapFirstMs_ = 0, lastKnockMs_ = 0;
  int32_t prevJolt_ = 0, knockPeak_ = 0;
  bool tapLoud_ = false;  // away from rest since tapLoudSinceMs_
  uint32_t tapLoudSinceMs_ = 0;
  uint32_t lastLoudMs_ = 0;  // the last sample away from rest (for kTapStillMs)
  TapTrace trace_;
  // Toss-catch state
  FallState fallState_ = FallState::Idle;
  bool fallConfirmed_ = false;
  uint32_t fallStartMs_ = 0;
  uint32_t catchDeadlineMs_ = 0;
  uint32_t tossCooldownUntil_ = 0;
  uint32_t shakeSuppressUntil_ = 0;
};

// Gentle rhythmic rocking detector (PLAN.md M5b: ~0.4-1.5 Hz swing + desk button fallback).
class RockDetector {
 public:
  static constexpr int kPeakMg = 180;                // ~10 deg gentle tilt each side
  static constexpr int kJoltMg = 650;                // |mag - 1g| above this is too rough
  static constexpr uint32_t kMinHalfMs = 300;        // < 300 ms half-period = too fast (>1.67 Hz)
  static constexpr uint32_t kMaxHalfMs = 1400;       // > 1400 ms half-period = pause / restart
  static constexpr uint32_t kIdleDecayStartMs = 1800;
  static constexpr uint32_t kIdleDecayStepMs = 150;
  static constexpr uint32_t kTooFastShowMs = 900;

  void reset();
  // Feed one 50 Hz IMU sample while in the Bed rocking scene; returns true once drowsy reaches 100.
  bool update(uint32_t nowMs, int16_t x, int16_t y, int16_t z, const ImuCal& cal, bool flipped = false);
  // Desk/button fallback: one gentle rock nudge; returns true once drowsy reaches 100.
  bool nudge(uint32_t nowMs);
  // Advance idle drowsiness decay & sway settle (call on UI frame ticks even without IMU).
  void tick(uint32_t nowMs);

  uint8_t drowsy() const { return drowsy_; }  // 0..100
  int8_t sway() const { return sway_; }       // -8..+8 logical px
  bool tooFast(uint32_t nowMs) const;
  bool done() const { return drowsy_ >= 100; }

 private:
  void recordSwing(uint32_t nowMs, int8_t side);
  void markTooFast(uint32_t nowMs, uint8_t penalty);

  uint8_t drowsy_ = 0;
  int8_t sway_ = 0;
  int8_t lastSide_ = 0;
  bool hasPeak_ = false;
  uint32_t lastPeakMs_ = 0;
  uint32_t prevHalfMs_ = 0;
  uint32_t lastDecayMs_ = 0;
  uint32_t tooFastUntilMs_ = 0;
  uint32_t nudgeSwayUntilMs_ = 0;
  uint32_t lastJoltMs_ = 0;
  bool hasJolt_ = false;
  bool imuTiltActive_ = false;
};

}  // namespace pet
