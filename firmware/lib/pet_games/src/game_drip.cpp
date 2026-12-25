#include "game_drip.h"

#include <cmath>
#include <cstdlib>

#include "time_math.h"

namespace pet::games {

void DripGame::start(uint32_t nowMs) {
  *this = DripGame();
  px_ = 40.0f;
  startMs_ = nowMs;
  simMs_ = nowMs;
  nextSpawnMs_ = nowMs + 400u;
}

bool DripGame::stunned(uint32_t nowMs) const {
  return hasStun_ && !pet::timeReached(nowMs, stunUntil_);
}

bool DripGame::celebratingCatch(uint32_t nowMs) const {
  return hasCatch_ && !pet::timeReached(nowMs, catchUntil_);
}

uint32_t DripGame::remainingSec(uint32_t nowMs) const {
  uint32_t elapsed = pet::timeReached(nowMs, startMs_) ? (nowMs - startMs_) : 0u;
  return elapsed >= kDurationMs ? 0u : (kDurationMs - elapsed) / 1000u;
}

void DripGame::onButton(pet::Button btn, PressKind kind, uint32_t /*nowMs*/) {
  if (btn == pet::Button::Mid && kind == PressKind::Long) aborted_ = true;
}

void DripGame::stepPlayer(uint32_t tickMs, const ContinuousInput& in) {
  constexpr float kDt = 0.04f;
  const bool isStunned = stunned(tickMs);
  int dir = (in.rightHeld ? 1 : 0) - (in.leftHeld ? 1 : 0);
  if (dir != 0) {
    float speed = isStunned ? 25.0f : 50.0f;
    px_ += float(dir) * speed * kDt;
    vx_ = 0.0f;
  } else if (in.hasTilt) {
    float rawTilt = in.tiltNorm;
    if (rawTilt > 1.0f) rawTilt = 1.0f;
    if (rawTilt < -1.0f) rawTilt = -1.0f;
    tiltFilt_ += (rawTilt - tiltFilt_) * 0.5f;
    float scale = isStunned ? 0.5f : 1.0f;
    constexpr float kAccel = 1050.0f;
    constexpr float kDrag = 6.5f;
    constexpr float kMaxSpeed = 85.0f;
    vx_ += tiltFilt_ * kAccel * scale * kDt;
    vx_ *= std::exp(-kDrag * kDt);
    float maxV = kMaxSpeed * scale;
    if (vx_ > maxV) vx_ = maxV;
    if (vx_ < -maxV) vx_ = -maxV;
    px_ += vx_ * kDt;
  } else {
    vx_ *= std::exp(-6.5f * kDt);
    px_ += vx_ * kDt;
  }

  if (px_ < 12.0f) {
    px_ = 12.0f;
    if (vx_ < 0.0f) vx_ = -vx_ * 0.25f;
  } else if (px_ > 68.0f) {
    px_ = 68.0f;
    if (vx_ > 0.0f) vx_ = -vx_ * 0.25f;
  }
}

void DripGame::stepDrops(uint32_t tickMs, pet::IRng& rng) {
  uint32_t elapsed = tickMs - startMs_;
  if (pet::timeReached(tickMs, nextSpawnMs_)) {
    for (auto& d : drops_) {
      if (!d.active) {
        d.active = true;
        d.x = int16_t(8u + rng.below(65));
        d.y = 0;
        d.grit = rng.below(4) == 0;
        d.vy = int8_t(1 + (rng.below(3) == 0 ? 1 : 0));
        break;
      }
    }
    uint32_t gap = elapsed > 18000u ? 480u : 650u;
    nextSpawnMs_ = tickMs + gap;
  }

  int px = playerLogicalX();
  for (auto& d : drops_) {
    if (!d.active) continue;
    d.y = int16_t(d.y + d.vy);
    if (d.y >= 26 && d.y <= 38 && std::abs(int(d.x) - px) <= 10) {
      d.active = false;
      if (d.grit) {
        ++gritHits_;
        hasStun_ = true;
        stunUntil_ = tickMs + 450u;
      } else {
        ++caught_;
        hasCatch_ = true;
        catchUntil_ = tickMs + 260u;
      }
    } else if (d.y > 44) {
      d.active = false;
    }
  }
}

void DripGame::stepTick(uint32_t tickMs, const ContinuousInput& in, pet::IRng& rng) {
  stepPlayer(tickMs, in);
  stepDrops(tickMs, rng);
}

GameOutcome DripGame::step(uint32_t nowMs, const ContinuousInput& in, pet::IRng& rng) {
  GameOutcome out;
  out.game = pet::Game::Drip;
  if (done_) return out;
  if (aborted_) {
    done_ = true;
    out.aborted = true;
    out.score = uint16_t(caught_);
    return out;
  }
  // Cap catch-up to at most 5 ticks (200 ms) per frame if paused
  if (pet::timeReached(nowMs, simMs_ + 240u)) simMs_ = nowMs - 200u;
  while (pet::timeReached(nowMs, simMs_ + kStepMs) && !pet::timeReached(simMs_ + kStepMs, startMs_ + kDurationMs + 1u)) {
    simMs_ += kStepMs;
    stepTick(simMs_, in, rng);
  }
  if (pet::timeReached(nowMs, startMs_ + kDurationMs)) {
    done_ = true;
    out.finished = true;
    out.won = caught_ >= int(winLine(out.game));
    out.score = uint16_t(caught_);
  }
  return out;
}

}  // namespace pet::games
