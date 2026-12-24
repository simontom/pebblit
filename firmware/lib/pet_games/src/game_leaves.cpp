#include "game_leaves.h"

#include "time_math.h"

namespace pet::games {

void LeavesGame::start(uint32_t nowMs, pet::IRng& rng) {
  *this = LeavesGame();
  startRound(nowMs, rng);
}

void LeavesGame::startRound(uint32_t nowMs, pet::IRng& rng) {
  phase_ = 0;
  phaseMs_ = nowMs;
  hidden_ = int(rng.below(3));
  swapsLeft_ = 4 + round_ * 2;
  swapDurationMs_ = 480u - uint32_t(round_ < 3 ? round_ : 2) * 100u;
  picked_ = -1;
}

void LeavesGame::beginNextSwap(uint32_t nowMs, pet::IRng& rng) {
  swapStartMs_ = nowMs;
  swapA_ = int(rng.below(3));
  swapB_ = (swapA_ + 1 + int(rng.below(2))) % 3;
}

int LeavesGame::swapProgressPermille(uint32_t nowMs) const {
  if (phase_ != 1 || !swapDurationMs_ || !pet::timeReached(nowMs, swapStartMs_)) return 0;
  uint32_t elapsed = nowMs - swapStartMs_;
  if (elapsed >= swapDurationMs_) return 1000;
  return int(elapsed * 1000u / swapDurationMs_);
}

void LeavesGame::onButton(pet::Button btn, PressKind kind, uint32_t nowMs) {
  if (phase_ == 4) return;
  if (btn == pet::Button::Mid && kind == PressKind::Long) {
    aborted_ = true;
    return;
  }
  if (phase_ != 2 || kind != PressKind::Short) return;
  int slot = int(btn);
  for (int i = 0; i < 3; ++i) {
    if (pos_[i] == slot) picked_ = i;
  }
  if (picked_ == hidden_) ++wins_;
  phase_ = 3;
  phaseMs_ = nowMs;
}

GameOutcome LeavesGame::step(uint32_t nowMs, pet::IRng& rng) {
  GameOutcome out;
  out.game = pet::Game::Leaves;
  if (phase_ == 4) return out;
  if (aborted_) {
    phase_ = 4;
    out.aborted = true;
    out.score = uint16_t(wins_);
    return out;
  }
  switch (phase_) {
    case 0:
      if (pet::timeReached(nowMs, phaseMs_ + 1901u)) {
        phase_ = 1;
        beginNextSwap(nowMs, rng);
      }
      break;
    case 1:
      if (pet::timeReached(nowMs, swapStartMs_ + swapDurationMs_)) {
        int tmp = pos_[swapA_];
        pos_[swapA_] = pos_[swapB_];
        pos_[swapB_] = tmp;
        if (--swapsLeft_ <= 0) {
          phase_ = 2;
        } else {
          beginNextSwap(nowMs, rng);
        }
      }
      break;
    case 3:
      if (pet::timeReached(nowMs, phaseMs_ + 1501u)) {
        if (++round_ >= 3) {
          phase_ = 4;
          out.finished = true;
          out.won = wins_ >= int(winLine(out.game));
          out.score = uint16_t(wins_);
        } else {
          startRound(nowMs, rng);
        }
      }
      break;
    default:
      break;
  }
  return out;
}

}  // namespace pet::games
