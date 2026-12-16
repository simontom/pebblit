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

enum class Motion : uint8_t { None, Shake, FaceDown, FaceUp };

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
  void resetTiltAnchor() { hasTiltAnchor_ = false; tiltMoved_ = false; }
  bool faceDown() const { return faceDown_; }

 private:
  ImuCal cal_;
  int8_t lean_ = 0, pendingLean_ = 0;
  uint32_t leanSinceMs_ = 0;
  int16_t tiltAnchorMg_ = 0;
  bool hasTiltAnchor_ = false, tiltMoved_ = false;
  uint32_t peaks_[8] = {};
  uint8_t peakCount_ = 0;
  bool inPeak_ = false;
  int8_t peakSign_ = 0;
  uint32_t lastShakeMs_ = 0;
  bool faceDown_ = false, downTiming_ = false;
  uint32_t downSinceMs_ = 0;
  uint32_t lockUntil_ = 0;
};

}  // namespace pet
