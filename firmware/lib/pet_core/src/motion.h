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
  // Double-tap ("pat pat"): two short jolts in any direction, at any angle, no Motion setup needed.
  // Sizes are the jump of the whole acceleration vector from its slowly tracked resting value.
  static constexpr int kTapSpikeMg = 320;
  static constexpr int kTapMaxMg = 2500;  // firm knocks count; a harder bang (or a drop) does not
  static constexpr int kTapQuietMg = 140;
  static constexpr uint32_t kTapMaxPulseMs = 100;
  static constexpr uint32_t kTapMinGapMs = 100;
  static constexpr uint32_t kTapMaxGapMs = 500;
  static constexpr uint32_t kTapCooldownMs = 2000;
  static constexpr uint32_t kTapConfirmMs = 500;   // no third jolt this soon after the second (walking)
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
  void resetTiltAnchor() {
    hasTiltAnchor_ = false;
    tiltMoved_ = false;
    tapState_ = TapState::Idle;
    hasTapBase_ = false;
    fallState_ = FallState::Idle;
    fallConfirmed_ = false;
    catchDeadlineMs_ = 0;
  }
  bool faceDown() const { return faceDown_; }

 private:
  enum class TapState : uint8_t { Idle, Pulse1, WaitSecond, Pulse2, Confirm };
  enum class FallState : uint8_t { Idle, Falling, WaitCatch };

  void updateTiltAndLean(uint32_t nowMs, int tilt, int up);
  void trackTapBase(const int16_t a[3]);
  uint8_t recentShakePeaks(uint32_t nowMs, uint32_t windowMs) const;
  bool detectTossCatch(uint32_t nowMs, int32_t mag, bool locked);
  bool detectShake(uint32_t nowMs, int32_t mag, bool suppress);
  bool detectDoubleTap(uint32_t nowMs, const int16_t a[3], int32_t mag, bool locked);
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
  uint32_t tapPhaseStartMs_ = 0;
  uint32_t tapCooldownUntil_ = 0;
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
