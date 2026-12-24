#include "game_skip.h"

#include <cstdlib>

#include "time_math.h"

namespace pet::games {

void SkipGame::start(uint32_t nowMs, pet::IRng& rng) {
  *this = SkipGame();
  startThrow(nowMs, rng);
}

void SkipGame::startThrow(uint32_t nowMs, pet::IRng& rng) {
  wind_ = int8_t(int(rng.below(25)) - 12);
  target_ = 50 + int(wind_);
  phase_ = 0;
  phaseStartMs_ = nowMs;
  phaseEndMs_ = nowMs;
  meter_ = 0;
}

int SkipGame::computeMeter(uint32_t nowMs) const {
  uint32_t per = periodMs();
  uint32_t ph = (nowMs - phaseStartMs_) % per;
  return int(ph < per / 2u ? ph * 200u / per : (per - ph) * 200u / per);
}

GameOutcome SkipGame::onButton(pet::Button btn, PressKind kind, uint32_t nowMs) {
  if (phase_ == 2) return GameOutcome{};
  if ((btn == pet::Button::Mid && kind == PressKind::Long) ||
      (phase_ == 0 && btn == pet::Button::Right && kind == PressKind::Short)) {
    phase_ = 2;
    return GameOutcome{pet::Game::Skip, false, true, false, uint16_t(totalSkips_), false};
  }
  if (phase_ == 0 && btn == pet::Button::Mid && kind == PressKind::Down) {
    meter_ = computeMeter(nowMs);
    int err = std::abs(meter_ - target_);
    lastSkips_ = err <= 4 ? 5 : err <= 9 ? 4 : err <= 15 ? 3 : err <= 22 ? 2 : err <= 30 ? 1 : 0;
    totalSkips_ += lastSkips_;
    phase_ = 1;
    phaseStartMs_ = nowMs;
    phaseEndMs_ = nowMs + 600u + uint32_t(lastSkips_) * 280u;
  }
  return GameOutcome{};
}

GameOutcome SkipGame::step(uint32_t nowMs, pet::IRng& rng) {
  GameOutcome out;
  out.game = pet::Game::Skip;
  if (phase_ == 0) {
    meter_ = computeMeter(nowMs);
  } else if (phase_ == 1 && pet::timeReached(nowMs, phaseEndMs_)) {
    if (++round_ >= kThrows) {
      phase_ = 2;
      out.finished = true;
      out.won = totalSkips_ >= int(winLine(out.game));
      out.score = uint16_t(totalSkips_);
    } else {
      startThrow(nowMs, rng);
    }
  }
  return out;
}

}  // namespace pet::games
