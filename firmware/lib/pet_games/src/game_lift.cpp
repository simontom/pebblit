#include "game_lift.h"

#include <cstdlib>

#include "time_math.h"

namespace pet::games {

void LiftGame::start(uint32_t nowMs) {
  *this = LiftGame();
  startMs_ = nowMs;
  t0_ = nowMs;
}

int LiftGame::computeMeter(uint32_t nowMs) const {
  uint32_t per = periodMs();
  uint32_t ph = (nowMs - t0_) % per;
  return int(ph < per / 2u ? ph * 200u / per : (per - ph) * 200u / per);
}

bool LiftGame::timeUp(uint32_t nowMs) const { return pet::timeReached(nowMs, startMs_ + kDurationMs); }

uint32_t LiftGame::remainingSec(uint32_t nowMs) const {
  if (timeUp(nowMs)) return 0u;
  uint32_t elapsed = pet::timeReached(nowMs, startMs_) ? (nowMs - startMs_) : 0u;
  return (kDurationMs - elapsed + 999u) / 1000u;  // round up: "1s" until the very end
}

void LiftGame::onButton(pet::Button btn, PressKind kind, uint32_t nowMs) {
  if (phase_ == 2) return;
  if ((btn == pet::Button::Mid && kind == PressKind::Long && lifted_ == 0 && !timeUp(nowMs)) ||
      (phase_ == 0 && btn == pet::Button::Right && kind == PressKind::Short)) {
    aborted_ = true;
    return;
  }
  if (phase_ != 0 || btn != pet::Button::Mid || kind != PressKind::Down || timeUp(nowMs)) return;
  meter_ = computeMeter(nowMs);
  ok_ = std::abs(meter_ - kZoneCentre) <= zoneHalf();
  if (ok_) ++lifted_;
  phase_ = 1;
  until_ = nowMs + (ok_ ? kLiftHoldMs : kMissHoldMs);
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
  if (phase_ == 1 && pet::timeReached(nowMs, until_)) {
    phase_ = 0;  // a lift pressed in time still finishes its pose before the round ends
    tierLifts_ = lifted_;
    t0_ = nowMs;
    meter_ = 0;
  }
  if (phase_ == 0) {
    if (timeUp(nowMs)) {
      phase_ = 2;
      out.finished = true;
      out.won = lifted_ >= kWinLifts;
      out.score = uint16_t(lifted_);
      return out;
    }
    meter_ = computeMeter(nowMs);
  }
  return out;
}

}  // namespace pet::games
