#include "game_echo.h"

#include "time_math.h"

namespace pet::games {

void EchoGame::start(uint32_t nowMs, pet::IRng& rng) {
  *this = EchoGame();
  for (int i = 0; i < 9; ++i) {
    do {
      seq_[i] = uint8_t(rng.below(3));
    } while (i >= 2 && seq_[i] == seq_[i - 1] && seq_[i] == seq_[i - 2]);
  }
  stepMs_ = nowMs + 800u;
}

void EchoGame::onButton(pet::Button btn, PressKind kind, uint32_t nowMs) {
  if (phase_ == 3) return;
  if (btn == pet::Button::Mid && kind == PressKind::Long) {
    aborted_ = true;
    return;
  }
  if (phase_ != 1 || kind != PressKind::Short) return;
  int pick = int(btn);
  if (pick < 0 || pick > 2) return;
  lit_ = pick;
  stepMs_ = nowMs + 250u;
  if (pick != int(seq_[input_])) {
    ok_ = false;
    phase_ = 2;
    stepMs_ = nowMs + 1200u;
  } else if (++input_ >= len_) {
    best_ = len_;
    phase_ = 2;
    stepMs_ = nowMs + 900u;
  }
}

GameOutcome EchoGame::step(uint32_t nowMs) {
  GameOutcome out;
  out.game = pet::Game::Echo;
  if (phase_ == 3) return out;
  if (aborted_) {
    phase_ = 3;
    out.aborted = true;
    out.score = uint16_t(best_);
    return out;
  }
  if (phase_ == 0 && pet::timeReached(nowMs, stepMs_)) {
    if (lit_ >= 0) {
      lit_ = -1;
      stepMs_ = nowMs + 180u;
      if (++shown_ >= len_) {
        phase_ = 1;
        input_ = 0;
      }
    } else {
      lit_ = int(seq_[shown_]);
      stepMs_ = nowMs + uint32_t(520 - len_ * 30);
    }
  } else if (phase_ == 1 && lit_ >= 0 && pet::timeReached(nowMs, stepMs_)) {
    lit_ = -1;
  } else if (phase_ == 2 && pet::timeReached(nowMs, stepMs_)) {
    if (ok_ && len_ < 9) {
      ++len_;
      shown_ = 0;
      lit_ = -1;
      phase_ = 0;
      stepMs_ = nowMs + 600u;
    } else {
      phase_ = 3;
      out.finished = true;
      out.won = best_ >= int(winLine(out.game));
      out.score = uint16_t(best_);
    }
  }
  return out;
}

}  // namespace pet::games
