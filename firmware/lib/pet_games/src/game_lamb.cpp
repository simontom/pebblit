#include "game_lamb.h"

#include "time_math.h"

namespace pet::games {

bool LambGame::reached(uint32_t now, uint32_t deadline) { return pet::timeReached(now, deadline); }

void LambGame::start(uint32_t nowMs, pet::IRng& rng) {
  *this = LambGame();
  startMs_ = nowMs;
  layStones(nowMs, rng);
}

// Each stone bobs on its own period (quicker after every crossing) from a random phase; it is up for
// 62% of it. Periods differ by stone, so the safe moments drift and the river never repeats.
void LambGame::layStones(uint32_t nowMs, pet::IRng& rng) {
  uint32_t base = 2600u - uint32_t(crossings_ < 4 ? crossings_ : 4) * 220u;
  for (int i = 1; i <= kStones; ++i) {
    period_[i] = base + uint32_t(i * 173 % 5) * 90u;
    offset_[i] = nowMs - rng.below(period_[i]);
  }
}

LambGame::Level LambGame::stone(int i, uint32_t nowMs) const {
  if (i < 1 || i > kStones) return Up;  // the banks never sink
  uint32_t ph = (nowMs - offset_[i]) % period_[i], up = period_[i] * 62u / 100u;
  if (ph >= up) return Under;
  return ph + kWarnMs >= up ? Sinking : Up;
}

uint32_t LambGame::timeLeftMs(uint32_t nowMs) const {
  uint32_t used = nowMs - startMs_;
  return used >= kRoundMs ? 0u : kRoundMs - used;
}

void LambGame::hopTo(int to, uint32_t nowMs) {
  from_ = pos_;
  pos_ = to;
  kind_ = Busy::Hop;
  uint32_t d = nowMs + kHopMs;
  busyUntil_ = d ? d : 1u;
}

GameOutcome LambGame::finish(bool aborted) {
  done_ = true;
  GameOutcome out;
  out.game = pet::Game::Lamb;
  out.aborted = aborted;
  out.finished = !aborted;
  out.won = !aborted && crossings_ >= kWinCrossings;
  out.score = uint16_t(crossings_);
  return out;
}

GameOutcome LambGame::onButton(pet::Button btn, PressKind kind, uint32_t nowMs) {
  if (done_) return GameOutcome{};
  if (btn == pet::Button::Mid && kind == PressKind::Long) return finish(true);
  if (kind != PressKind::Down || busyUntil_) return GameOutcome{};  // one move at a time
  if (btn == pet::Button::Mid && pos_ < kGoal) hopTo(pos_ + 1, nowMs);
  else if (btn == pet::Button::Left && pos_ > 0) hopTo(pos_ - 1, nowMs);
  return GameOutcome{};
}

GameOutcome LambGame::step(uint32_t nowMs, pet::IRng& rng) {
  if (done_) return GameOutcome{};
  if (busyUntil_ && reached(nowMs, busyUntil_)) {  // a move ends
    Busy was = kind_;
    busyUntil_ = 0;
    kind_ = Busy::None;
    if (was == Busy::Splash) {
      pos_ = 0;
    } else if (was == Busy::Cheer) {
      pos_ = 0;
      layStones(nowMs, rng);
    } else if (pos_ == kGoal) {
      ++crossings_;
      kind_ = Busy::Cheer;
      uint32_t d = nowMs + kCheerMs;
      busyUntil_ = d ? d : 1u;
    }
  }
  if (!busyUntil_ && stone(pos_, nowMs) == Under) {  // landed on, or stood on, a sunk stone
    kind_ = Busy::Splash;
    uint32_t d = nowMs + kSplashMs;
    busyUntil_ = d ? d : 1u;
  }
  // time up: a hop still lands (a crossing made at the buzzer counts) and a cheer plays out first
  if (timeLeftMs(nowMs) == 0 && kind_ != Busy::Cheer && kind_ != Busy::Hop) return finish(false);
  return GameOutcome{};
}

}  // namespace pet::games
