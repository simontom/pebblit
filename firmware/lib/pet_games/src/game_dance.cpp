#include "game_dance.h"

#include "time_math.h"

namespace pet::games {

void DanceGame::start(uint32_t nowMs, bool slowTempo, pet::IRng& rng) {
  *this = DanceGame();
  for (int i = 0; i < kNotes; ++i) {
    do {
      lane_[i] = uint8_t(rng.below(3));
    } while (i >= 2 && lane_[i] == lane_[i - 1] && lane_[i] == lane_[i - 2]);
  }
  beatMs_ = slowTempo ? 900u : 780u;
  startMs_ = nowMs + 1500u;
}

bool DanceGame::flashing(uint32_t nowMs) const {
  return flashActive_ && !pet::timeReached(nowMs, flashUntil_);
}

void DanceGame::onButton(pet::Button btn, PressKind kind, uint32_t nowMs) {
  if (done_) return;
  if (btn == pet::Button::Mid && kind == PressKind::Long) {
    aborted_ = true;
    return;
  }
  if (kind != PressKind::Down || !pet::timeReached(nowMs, startMs_)) return;
  for (int i = 0; i < kNotes; ++i) {
    if (state_[i] != 0) continue;
    int32_t d = int32_t(nowMs - noteTime(i));
    if (d < -300) break;
    if (d > 300) continue;
    if (lane_[i] == uint8_t(btn)) {
      state_[i] = 1;
      ++hits_;
      if (++combo_ > bestCombo_) bestCombo_ = combo_;
      flashOk_ = true;
    } else {
      combo_ = 0;
      flashOk_ = false;
    }
    flashActive_ = true;
    flashUntil_ = nowMs + 200u;
    return;
  }
}

GameOutcome DanceGame::step(uint32_t nowMs) {
  GameOutcome out;
  out.game = pet::Game::Dance;
  out.workout = true;
  if (done_) return out;
  if (aborted_) {
    done_ = true;
    out.aborted = true;
    out.score = uint16_t(hits_);
    return out;
  }
  for (int i = 0; i < kNotes; ++i) {
    if (state_[i] == 0 && int32_t(nowMs - noteTime(i)) > 300) {
      state_[i] = 2;
      combo_ = 0;
    }
  }
  if (int32_t(nowMs - noteTime(kNotes - 1)) > 900) {
    done_ = true;
    out.finished = true;
    out.won = hits_ >= int(winLine(out.game));
    out.score = uint16_t(hits_);
  }
  return out;
}

}  // namespace pet::games
