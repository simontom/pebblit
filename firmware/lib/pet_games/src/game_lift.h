#pragma once
#include <cstdint>

#include "pet_games.h"

namespace pet::games {

class LiftGame {
 public:
  void start(uint32_t nowMs);
  GameOutcome step(uint32_t nowMs);
  void onButton(pet::Button btn, PressKind kind, uint32_t nowMs);

  int round() const { return round_; }
  int lifted() const { return lifted_; }
  int phase() const { return phase_; }  // 0 aim, 1 result hold, 2 done
  bool roundOk() const { return ok_; }
  int meter() const { return meter_; }
  uint32_t periodMs() const { return 1700u - uint32_t(round_ < 3 ? round_ : 2) * 250u; }
  int zoneHalf() const { return 14 - (round_ < 3 ? round_ : 2) * 3; }

 private:
  int computeMeter(uint32_t nowMs) const;

  int round_ = 0;
  int lifted_ = 0;
  int phase_ = 0;
  uint32_t t0_ = 0;
  uint32_t until_ = 0;
  bool ok_ = false;
  bool aborted_ = false;
  int meter_ = 0;
};

}  // namespace pet::games
