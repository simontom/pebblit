// When to write the pet to flash. Pure C++17. Every write can stall a frame and wears the flash, so the
// steady minute-by-minute changes wait for a 10-minute save; what the player would miss is saved sooner.
#pragma once
#include <cstdint>

#include "time_math.h"

namespace pet {

enum class SaveNeed : uint8_t {
  Routine,  // the minute tick: at most 10 minutes of it are lost in a power cut
  Soon,     // small gestures (pat, brush, toss), a visitor's hello, missed calls: coalesced for 10 s
  Now,      // care reactions, game results, purchases, souvenirs, settings, life events
};

class SaveTimer {
 public:
  static constexpr uint32_t kRoutineMs = 600000, kSoonMs = 10000;
  static constexpr uint32_t kRetryMs = 30000;     // after a failed write, instead of on every loop
  static constexpr uint32_t kHoldMaxMs = 120000;  // longer than the timed rounds; a slow or idle game still saves

  void mark(SaveNeed need, uint32_t nowMs) {
    if (need == SaveNeed::Now) urgent_ = true;
    uint32_t due = nowMs;
    if (need == SaveNeed::Soon) {
      due = nowMs + kSoonMs;
    } else if (need == SaveNeed::Routine) {
      const uint32_t sinceSave = nowMs - savedMs_;  // counted from the last save, not from the change
      if (sinceSave < kRoutineMs) due = nowMs + (kRoutineMs - sinceSave);
    }
    if (!pending_ || timeReached(dueMs_, due)) dueMs_ = due;  // the earliest wish wins
    pending_ = true;
  }

  // `hold` = a game is running: only SaveNeed::Now is written at once, the rest waits for the round to end.
  bool due(uint32_t nowMs, bool hold) const {
    if (!pending_ || (failing_ && !timeReached(nowMs, retryMs_))) return false;
    return urgent_ || timeReached(nowMs, dueMs_ + (hold ? kHoldMaxMs : 0u));
  }

  void saved(uint32_t nowMs) {
    pending_ = urgent_ = failing_ = false;
    savedMs_ = nowMs;
  }

  void failed(uint32_t nowMs) {  // still pending (and still urgent): tried again after kRetryMs
    failing_ = true;
    retryMs_ = nowMs + kRetryMs;
  }

 private:
  bool pending_ = false, urgent_ = false, failing_ = false;
  uint32_t dueMs_ = 0, savedMs_ = 0, retryMs_ = 0;
};

}  // namespace pet
