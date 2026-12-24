// What a player sees of a round, written down while it is played. Two players of one seed must see the same until
// the first of them is done: after that one of them simply has no more to write.
#pragma once
#include <cstdint>
#include <vector>

#include "game_dance.h"
#include "game_drip.h"
#include "game_echo.h"
#include "game_lamb.h"
#include "game_leaves.h"
#include "game_lift.h"
#include "game_skip.h"
#include "pcg32.h"

namespace tape {

using namespace pet::games;

constexpr uint32_t kNeverEndsMs = 600000;  // no round lasts 10 minutes: a test fails then instead of hanging

// The frame times of one board. Stalls: about every 13 s it stands still for up to 4 s.
enum class Pace : uint8_t { Steady, Uneven, Stalls };
class Frames {
 public:
  Frames(uint32_t start, Pace pace, uint32_t seed) : now_(start), pace_(pace), rng_(seed, 5u) {}
  uint32_t next() {
    now_ += pace_ == Pace::Steady ? 40u : 25u + rng_.below(40);
    if (pace_ == Pace::Stalls && rng_.below(300) == 0) now_ += 300u + rng_.below(3700);
    return now_;
  }

 private:
  uint32_t now_;
  Pace pace_;
  pet::Pcg32 rng_;
};

class Tape {
 public:
  explicit Tape(uint32_t start) : start_(start) {}
  const std::vector<uint32_t>& seen() const { return seen_; }

  // Call once after start() and after every step. A bot may have pressed already in the frame a turn began.
  void look(const LeavesGame& g, uint32_t) {  // where the leaves lie when it is time to pick
    if (g.phase() != 2 || !newTurn(g.round())) return;
    seen_.push_back(uint32_t(g.hiddenLeaf() * 1000 + g.slotOfLeaf(0) * 100 + g.slotOfLeaf(1) * 10 + g.slotOfLeaf(2)));
  }
  void look(const EchoGame& g, uint32_t) {
    for (int i = 0; i < 9 && turn_ != 0; ++i) seen_.push_back(g.stoneAt(i));
    turn_ = 0;
  }
  void look(const LiftGame& g, uint32_t) {  // how fast the marker is and how wide the zone, for each lift
    if (g.phase() == 0 && newTurn(g.lifted())) seen_.push_back(g.periodMs() * 100u + uint32_t(g.zoneHalf()));
  }
  void look(const DanceGame& g, uint32_t) {
    for (int i = 0; i < DanceGame::kNotes && turn_ != 0; ++i) {
      seen_.push_back((g.noteTime(i) - start_) * 10u + g.lane(i));
    }
    turn_ = 0;
  }
  void look(const DripGame& g, uint32_t) {  // the drops in the order they fall
    for (int i = 0; i < DripGame::kMaxDrops; ++i) {
      const DripGame::Drop& d = g.drop(i);
      if (d.active && (!fell_[i].active || d.y < fell_[i].y)) {
        seen_.push_back(uint32_t(d.x) * 100u + uint32_t(d.vy) * 10u + (d.grit ? 1u : 0u));
      }
      fell_[i] = d;
    }
  }
  void look(const SkipGame& g, uint32_t) {
    if (g.phase() != 2 && newTurn(g.round())) seen_.push_back(g.periodMs() * 100u + uint32_t(g.target()));
  }
  void look(const LambGame& g, uint32_t now) {  // a new river after each cheer: its stones over the next 2.6 s
    if (g.cheering(now) || !newTurn(g.crossings())) return;
    uint32_t river = 0;
    for (uint32_t at = 0; at < 2600; at += 50) {
      for (int i = 1; i <= LambGame::kStones; ++i) river = river * 31u + uint32_t(g.stone(i, now + at));
    }
    seen_.push_back(river);
  }

 private:
  bool newTurn(int turn) {
    const bool changed = turn != turn_;
    turn_ = turn;
    return changed;
  }

  uint32_t start_;
  int turn_ = -1;
  DripGame::Drop fell_[DripGame::kMaxDrops] = {};
  std::vector<uint32_t> seen_;
};

}  // namespace tape
