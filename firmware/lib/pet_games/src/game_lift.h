#pragma once
#include <cstdint>

#include "pet_games.h"

namespace pet::games {

// Pebble Lift: a 30-second round of as many lifts as you can. Press MIDDLE while the swinging marker is in the
// green zone. The weight grows with the lift count (acorn, pebble, river stone), and each step makes the marker
// faster and the zone smaller. Mashing does not pay: the marker restarts at the bottom after every pose and the
// zone starts about half way up. MIDDLE long quits only before the first lift (holding a lift never throws a round
// away); RIGHT ("Back") quits while aiming.
class LiftGame {
 public:
  static constexpr uint32_t kDurationMs = 30000u;
  static constexpr uint32_t kLiftHoldMs = 600u;   // "hup!" pose after a good lift
  static constexpr uint32_t kMissHoldMs = 1000u;  // "oof..." wobble after a miss
  static constexpr int kPebbleAt = 5;             // lifts before the pebble
  static constexpr int kStoneAt = 12;             // lifts before the river stone
  static constexpr int kWinLifts = winLine(pet::Game::Lift);  // reach the river stone
  static constexpr int kTiers = 3;
  static constexpr int kZoneCentre = 65;

  void start(uint32_t nowMs);
  GameOutcome step(uint32_t nowMs);
  void onButton(pet::Button btn, PressKind kind, uint32_t nowMs);

  int lifted() const { return lifted_; }
  // 0 acorn, 1 pebble, 2 river stone; follows the lift count once the pose ends (the weight being lifted stays put)
  int tier() const { return tierLifts_ >= kStoneAt ? 2 : tierLifts_ >= kPebbleAt ? 1 : 0; }
  int phase() const { return phase_; }  // 0 aim, 1 result hold, 2 done
  bool lastOk() const { return ok_; }
  int meter() const { return meter_; }
  uint32_t periodMs() const { return 1700u - uint32_t(tier()) * 250u; }
  int zoneHalf() const { return 14 - tier() * 3; }
  uint32_t remainingSec(uint32_t nowMs) const;

 private:
  int computeMeter(uint32_t nowMs) const;
  bool timeUp(uint32_t nowMs) const;

  int lifted_ = 0;
  int tierLifts_ = 0;
  int phase_ = 0;
  uint32_t startMs_ = 0;
  uint32_t t0_ = 0;
  uint32_t until_ = 0;
  bool ok_ = false;
  bool aborted_ = false;
  int meter_ = 0;
};

}  // namespace pet::games
