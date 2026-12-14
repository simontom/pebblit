#pragma once
#include <cstdint>

#include "pet_games.h"

namespace pet::games {

class DripGame {
 public:
  static constexpr int kMaxDrops = 6;
  static constexpr uint32_t kDurationMs = 30000u;
  static constexpr uint32_t kStepMs = 40u;

  struct Drop {
    int16_t x = 0;
    int16_t y = 0;
    int8_t vy = 0;
    bool grit = false;
    bool active = false;
  };

  void start(uint32_t nowMs);
  GameOutcome step(uint32_t nowMs, const ContinuousInput& in, pet::IRng& rng);
  void onButton(pet::Button btn, PressKind kind, uint32_t nowMs);

  float playerX() const { return px_; }
  int playerLogicalX() const { return int(px_ + 0.5f); }
  int caught() const { return caught_; }
  int gritHits() const { return gritHits_; }
  bool stunned(uint32_t nowMs) const;
  bool celebratingCatch(uint32_t nowMs) const;
  uint32_t remainingSec(uint32_t nowMs) const;
  const Drop& drop(int i) const { return drops_[i < 0 ? 0 : (i >= kMaxDrops ? kMaxDrops - 1 : i)]; }

 private:
  void stepPlayer(uint32_t tickMs, const ContinuousInput& in);
  void stepDrops(uint32_t tickMs, pet::IRng& rng);
  void stepTick(uint32_t tickMs, const ContinuousInput& in, pet::IRng& rng);

  Drop drops_[kMaxDrops] = {};
  float px_ = 40.0f;
  float vx_ = 0.0f;
  float tiltFilt_ = 0.0f;
  uint32_t startMs_ = 0;
  uint32_t simMs_ = 0;
  uint32_t nextSpawnMs_ = 0;
  uint32_t stunUntil_ = 0;
  uint32_t catchUntil_ = 0;
  bool hasStun_ = false;
  bool hasCatch_ = false;
  bool aborted_ = false;
  bool done_ = false;
  int caught_ = 0;
  int gritHits_ = 0;
};

}  // namespace pet::games
