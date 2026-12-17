#pragma once
#include <cstdint>

#include "pet_games.h"

namespace pet::games {

class DanceGame {
 public:
  static constexpr int kNotes = 12;

  void start(uint32_t nowMs, bool slowTempo, pet::IRng& rng);
  GameOutcome step(uint32_t nowMs);
  void onButton(pet::Button btn, PressKind kind, uint32_t nowMs);

  uint32_t startMs() const { return startMs_; }
  uint32_t beatMs() const { return beatMs_; }
  uint32_t noteTime(int i) const { return startMs_ + uint32_t(i + 2) * beatMs_; }
  uint8_t lane(int i) const { return lane_[i < 0 ? 0 : (i >= kNotes ? kNotes - 1 : i)]; }
  uint8_t noteState(int i) const { return state_[i < 0 ? 0 : (i >= kNotes ? kNotes - 1 : i)]; }
  int hits() const { return hits_; }
  int combo() const { return combo_; }
  int bestCombo() const { return bestCombo_; }
  bool flashing(uint32_t nowMs) const;
  bool flashOk() const { return flashOk_; }

 private:
  uint8_t lane_[kNotes] = {};
  uint8_t state_[kNotes] = {};  // 0 pending, 1 hit, 2 missed
  uint32_t startMs_ = 0;
  uint32_t beatMs_ = 780;
  int hits_ = 0;
  int combo_ = 0;
  int bestCombo_ = 0;
  uint32_t flashUntil_ = 0;
  bool flashActive_ = false;
  bool flashOk_ = false;
  bool aborted_ = false;
  bool done_ = false;
};

}  // namespace pet::games
