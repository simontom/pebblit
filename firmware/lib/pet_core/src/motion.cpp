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

Motion MotionGestures::update(uint32_t now, int16_t x, int16_t y, int16_t z) {
  const int16_t a[3] = {x, y, z};
  const int tilt = a[cal_.tiltAxis] * cal_.tiltSign;
  const int up = a[cal_.upAxis] * cal_.upSign;
  if (lockUntil_ != 0 && pet::timeReached(now, lockUntil_)) lockUntil_ = 0;
  const bool locked = lockUntil_ != 0;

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
    return Motion::Shake;
  }

  // --- face-down for 2 s (and back up)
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

}  // namespace pet
