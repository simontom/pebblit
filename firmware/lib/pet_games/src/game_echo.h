#pragma once
#include <array>
#include <cstdint>

#include "pet_games.h"

namespace pet::games {

class EchoGame {
 public:
  void start(uint32_t nowMs, const std::array<uint8_t, 5>& motifColours, pet::IRng& rng);
  GameOutcome step(uint32_t nowMs);
  void onButton(pet::Button btn, PressKind kind, uint32_t nowMs);

  int length() const { return len_; }
  int phase() const { return phase_; }  // 0 show, 1 your turn, 2 result, 3 done
  int litStone() const { return lit_; }
  bool roundOk() const { return ok_; }
  int best() const { return best_; }
  uint8_t stoneAt(int i) const { return seq_[i < 0 ? 0 : (i > 8 ? 8 : i)]; }

 private:
  uint8_t seq_[9] = {};
  int len_ = 3;
  int shown_ = 0;
  int input_ = 0;
  int phase_ = 0;
  uint32_t stepMs_ = 0;
  int lit_ = -1;
  bool ok_ = true;
  int best_ = 0;
};

}  // namespace pet::games
