#pragma once
#include <cstdint>

#include "pet_games.h"

namespace pet::games {

class SkipGame {
 public:
  static constexpr int kThrows = 3;

  void start(uint32_t nowMs, pet::IRng& rng);
  GameOutcome onButton(pet::Button btn, PressKind kind, uint32_t nowMs);
  GameOutcome step(uint32_t nowMs, pet::IRng& rng);

  uint32_t periodMs() const { return 1800u - uint32_t(round_ < kThrows ? round_ : kThrows - 1) * 200u; }
  int phase() const { return phase_; }  // 0 aiming, 1 skipping animation, 2 done
  int round() const { return round_; }
  int meter() const { return meter_; }
  int target() const { return target_; }
  int8_t wind() const { return wind_; }
  int lastSkips() const { return lastSkips_; }
  int totalSkips() const { return totalSkips_; }
  uint32_t throwElapsedMs(uint32_t nowMs) const { return nowMs - phaseStartMs_; }

 private:
  void startThrow(uint32_t nowMs, pet::IRng& rng);
  int computeMeter(uint32_t nowMs) const;

  int round_ = 0;
  int phase_ = 0;
  int meter_ = 0;
  int target_ = 50;
  int8_t wind_ = 0;
  int lastSkips_ = 0;
  int totalSkips_ = 0;
  uint32_t phaseStartMs_ = 0;
  uint32_t phaseEndMs_ = 0;
};

}  // namespace pet::games
