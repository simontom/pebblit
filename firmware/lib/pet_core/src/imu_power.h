// Which sleep/wake command the IMU still owes us an answer to. Pure C++17. An unanswered I2C write may or
// may not have taken effect, so it is repeated until acknowledged, and nothing is read meanwhile.
#pragma once
#include <cstdint>

#include "time_math.h"

namespace pet {

class ImuPower {  // starts awake and settled, as after the driver's begin()
 public:
  static constexpr uint32_t kRetryMs = 250;  // a hung bus blocks ~50 ms per try: not on every loop
  static constexpr uint32_t kSettleMs = 35;  // accel + 41 Hz DLPF settle after SLEEP -> 0

  void want(bool asleep) {
    if (asleep == asleep_) return;
    asleep_ = asleep;
    confirmed_ = failing_ = false;  // sent at once, even if the previous command was failing
  }
  bool wantsSleep() const { return asleep_; }
  bool due(uint32_t nowMs) const { return !confirmed_ && (!failing_ || timeReached(nowMs, retryMs_)); }

  void sent(bool acknowledged, uint32_t nowMs) {
    confirmed_ = acknowledged;
    failing_ = !acknowledged;
    if (failing_) retryMs_ = nowMs + kRetryMs;
    settling_ = !asleep_;
    readyMs_ = nowMs + kSettleMs;
  }

  bool readable(uint32_t nowMs) {
    if (asleep_ || !confirmed_) return false;
    if (settling_ && timeReached(nowMs, readyMs_)) settling_ = false;
    return !settling_;
  }

 private:
  bool asleep_ = false, confirmed_ = true, failing_ = false, settling_ = false;
  uint32_t retryMs_ = 0, readyMs_ = 0;
};

}  // namespace pet
