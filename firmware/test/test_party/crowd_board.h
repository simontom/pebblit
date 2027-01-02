// One board with the virtual friends of `party sim`, as the Friends scene drives them.
#pragma once
#include <unity.h>

#include <cstring>
#include <optional>

#include "party_bench.h"
#include "party_crowd.h"
#include "party_round.h"
#include "supper.h"

namespace crowd {

using namespace pet;

constexpr uint32_t kLoopMs = 20;
constexpr uint8_t kMyGames = 0x7F;  // all seven

struct Board {
  explicit Board(uint8_t friends, uint8_t lossPercent = 0, uint32_t seed = 1) : crowd(friends, lossPercent, seed) {
    visit();
  }
  void visit() {
    ++visits;
    crowd.open(now, bench::Mac(bench::kMe).bytes);
    PartyCard card = bench::cardOf(bench::kMe);
    card.games = kMyGames;
    player.open(now, bench::Bench::identity(bench::kMyNonce + visits), card);
  }
  void tick() {
    now += kLoopMs;
    crowd.step(now);
    AirFrame f = {};
    while (crowd.receive(now, f)) {
      last = f;
      ++heard;
      player.onFrame(now, f.rxMs, f.mac, f.rssi, f.data, f.len);
    }
    player.step(now);
    round.step(now);
    supper.step(now);
  }
  void run(uint32_t ms) {
    for (const uint32_t since = now; now - since < ms;) tick();
  }
  // Milliseconds until `done()`.
  template <class Done>
  uint32_t until(uint32_t limitMs, Done done) {
    const uint32_t since = now;
    while (!done()) {
      TEST_ASSERT_TRUE_MESSAGE(now - since < limitMs, "it never happens");
      tick();
    }
    return now - since;
  }
  uint32_t untilHere(uint8_t pets) {
    return until(20000, [this, pets] { return player.hereCount() == pets; });
  }
  // Until the player sits at the leaf that MOSS has set, as the last one to come.
  void sitWithMoss() {
    until(20000, [this] { return player.leaves().size() > 0 && leaf(0).seating.here() == crowd.size(); });
    TEST_ASSERT_TRUE(player.join(now, 0));
    untilHere(uint8_t(crowd.size() + 1));
  }
  const char* nameAt(uint8_t seat) const { return player.seat(seat) ? player.seat(seat)->card.name : "-"; }
  const Leaf& leaf(uint8_t index) const {
    TEST_ASSERT_TRUE_MESSAGE(index < player.leaves().size(), "no such leaf");
    return *player.leaves().at(index);
  }
  bool hears(PartyEventKind kind) {
    PartyEvent event = {};
    while (player.pollEvent(event)) {
      if (event.kind == kind) return true;
    }
    return false;
  }

  uint32_t now = 0xFFFFE000u;  // wraps after 8 s
  uint32_t visits = 0, heard = 0;
  AirFrame last = {};
  PartyCrowd crowd;
  Party player{crowd.air()};
  PartyRound round{player};
  Supper supper{player};
};

// Static: the loop stack of the board is small.
inline Board& fresh(uint8_t friends, uint8_t lossPercent = 0, uint32_t seed = 1) {
  static std::optional<Board> board;
  return board.emplace(friends, lossPercent, seed);
}

}  // namespace crowd
