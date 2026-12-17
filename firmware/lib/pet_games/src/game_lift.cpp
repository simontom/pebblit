#include "game_lift.h"

#include <cstdlib>

#include "time_math.h"

namespace pet::games {

void LiftGame::start(uint32_t nowMs) {
  *this = LiftGame();
  t0_ = nowMs;
}

int LiftGame::computeMeter(uint32_t nowMs) const {
  uint32_t per = periodMs();
  uint32_t ph = (nowMs - t0_) % per;
  return int(ph < per / 2u ? ph * 200u / per : (per - ph) * 200u / per);
}

void LiftGame::onButton(pet::Button btn, PressKind kind, uint32_t nowMs) {
  if (phase_ == 2) return;
  if ((btn == pet::Button::Mid && kind == PressKind::Long) ||
      (phase_ == 0 && btn == pet::Button::Right && kind == PressKind::Short)) {
    aborted_ = true;
    return;
  }
  if (phase_ != 0 || btn != pet::Button::Mid || kind != PressKind::Down) return;
  meter_ = computeMeter(nowMs);
  ok_ = std::abs(meter_ - 65) <= zoneHalf();
  if (ok_) ++lifted_;
  phase_ = 1;
  until_ = nowMs + 1300u;
}

GameOutcome LiftGame::step(uint32_t nowMs) {
  GameOutcome out;
  out.game = pet::Game::Lift;
  out.workout = true;
  if (phase_ == 2) return out;
  if (aborted_) {
    phase_ = 2;
    out.aborted = true;
    out.score = uint16_t(lifted_);
    return out;
  }
  if (phase_ == 0) {
    meter_ = computeMeter(nowMs);
  } else if (phase_ == 1 && pet::timeReached(nowMs, until_)) {
    if (++round_ >= 3) {
      phase_ = 2;
      out.finished = true;
      out.won = lifted_ >= 2;
      out.score = uint16_t(lifted_);
    } else {
      phase_ = 0;
      t0_ = nowMs;
      meter_ = 0;
    }
  }
  return out;
}

}  // namespace pet::games
