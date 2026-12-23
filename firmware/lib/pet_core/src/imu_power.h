// When to repeat an IMU sleep/wake command, and when its samples may be read. Pure C++17.
// An unanswered I2C write may or may not have taken effect, so it is repeated until acknowledged,
// and nothing is read meanwhile.
// A failing bus can block ~50 ms per transfer, so failed commands and repeatedly failed
// reads pause before the next try. A single failed read costs only its own sample.
#pragma once
#include <cstdint>

#include "time_math.h"

namespace pet {

class ImuPower {  // starts owing the boot wake
 public:
  static constexpr uint32_t kRetryMs = 250;
  static constexpr uint32_t kSleepRetryMaxMs = 30000;  // screen off: the pause doubles up to this, nobody is waiting
  static constexpr uint8_t kFailedReadsMax = 3;        // in a row, before reads pause
  static constexpr uint32_t kSettleMs = 35;  // accel + 41 Hz DLPF settle after SLEEP -> 0

  void want(bool asleep) {
    if (asleep == asleep_) return;
    asleep_ = asleep;
    confirmed_ = failing_ = false;  // sent at once, even if the previous command was failing
  }
  bool wantsSleep() const { return asleep_; }
  bool wantsSettings() const { return !asleep_ && !configured_; }  // to be written along with this wake
  void settingsIn() { configured_ = true; }
  bool due(uint32_t nowMs) const { return !confirmed_ && (!failing_ || timeReached(nowMs, retryMs_)); }

  void sent(bool acknowledged, uint32_t nowMs) {
    if (wantsSettings()) acknowledged = false;  // awake without its settings is not done yet
    if (!acknowledged) {
      if (!failing_ || !asleep_) {
        pauseMs_ = kRetryMs;
      } else if (pauseMs_ < kSleepRetryMaxMs / 2) {
        pauseMs_ *= 2;
      } else {
        pauseMs_ = kSleepRetryMaxMs;
      }
      retryMs_ = nowMs + pauseMs_;
    } else {
      failedReads_ = 0;  // the bus works again
    }
    confirmed_ = acknowledged;
    failing_ = !acknowledged;
    settling_ = !asleep_;
    readyMs_ = nowMs + kSettleMs;
  }

  void readDone(bool ok, uint32_t nowMs) {
    if (ok) {
      failedReads_ = 0;
      return;
    }
    if (failedReads_ < kFailedReadsMax) ++failedReads_;
    if (failedReads_ < kFailedReadsMax) return;
    settling_ = true;  // stays at the limit: while the bus is dead, one try per pause
    readyMs_ = nowMs + kRetryMs;
  }

  bool readable(uint32_t nowMs) {
    if (asleep_ || !confirmed_) return false;
    if (settling_ && timeReached(nowMs, readyMs_)) settling_ = false;
    return !settling_;
  }

 private:
  bool asleep_ = false, configured_ = false, confirmed_ = false, failing_ = false, settling_ = false;
  uint8_t failedReads_ = 0;
  uint32_t retryMs_ = 0, pauseMs_ = kRetryMs, readyMs_ = 0;
};

}  // namespace pet
