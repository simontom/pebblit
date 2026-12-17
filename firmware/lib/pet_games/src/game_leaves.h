#pragma once
#include <cstdint>

#include "pet_games.h"

namespace pet::games {

class LeavesGame {
 public:
  void start(uint32_t nowMs, pet::IRng& rng);
  GameOutcome step(uint32_t nowMs, pet::IRng& rng);
  void onButton(pet::Button btn, PressKind kind, uint32_t nowMs);

  int round() const { return round_; }
  int wins() const { return wins_; }
  int phase() const { return phase_; }  // 0 show, 1 swapping, 2 pick, 3 reveal, 4 done
  int slotOfLeaf(int leafIdx) const { return pos_[leafIdx < 0 ? 0 : (leafIdx > 2 ? 2 : leafIdx)]; }
  int hiddenLeaf() const { return hidden_; }
  int pickedLeaf() const { return picked_; }
  int swapA() const { return swapA_; }
  int swapB() const { return swapB_; }
  uint32_t phaseStartMs() const { return phaseMs_; }
  int swapProgressPermille(uint32_t nowMs) const;

 private:
  void startRound(uint32_t nowMs, pet::IRng& rng);
  void beginNextSwap(uint32_t nowMs, pet::IRng& rng);

  int round_ = 0;
  int wins_ = 0;
  int pos_[3] = {0, 1, 2};
  int hidden_ = 0;
  int swapsLeft_ = 0;
  int swapA_ = 0;
  int swapB_ = 1;
  uint32_t swapDurationMs_ = 480;
  uint32_t swapStartMs_ = 0;
  int phase_ = 0;
  uint32_t phaseMs_ = 0;
  int picked_ = -1;
  bool aborted_ = false;
};

}  // namespace pet::games
