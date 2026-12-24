// Feature 7: whatever frames arrive and whatever goes wrong, a game starts only after a Play! of this board's player,
// and once. Also a supper and a game at the same time: one of them runs.
#include <unity.h>

#include <cstdio>
#include <cstring>

#include "party_suites.h"
#include "round_bench.h"
#include "round_world.h"
#include "supper.h"

namespace {

using namespace bench;
using world::Habit;

#ifdef PET_NATIVE
constexpr uint32_t kGames = 100, kFramesEach = 400, kStorms = 12;
#else
constexpr uint32_t kGames = 3, kFramesEach = 100, kStorms = 1;  // on the board
#endif

// Hosts and guests that say anything, but with few different numbers, so that they often fit what I have said.
class Noise {
 public:
  explicit Noise(uint32_t seed, bool presses) : rng_(seed, 9), seed_(seed), presses_(presses) {}

  void turn(RoundBench& b) {
    if (b.party.state() == PartyState::Looking) b.party.setLeaf(b.now);
    if (table_ == 0) table_ = b.party.table().head.table;
    if (rng_.below(3) == 0) b.hear(kPip, seatFrame(b, kPip));
    else b.hear(kFern, tableFrame(b));
    if (rng_.below(100) == 0) b.now += 600 + rng_.below(5000);  // my loop stood still
    for (uint32_t ms = rng_.below(rng_.below(10) == 0 ? 4000 : 200); ms > 9; ms -= 10) {
      b.now += 10;
      step(b);
    }
  }
  const char* label() const {
    static char line[24];
    std::snprintf(line, sizeof(line), "seed %lu", (unsigned long)seed_);
    return line;
  }
  uint32_t starts = 0;

 private:
  struct Accepted {
    uint8_t round = 0;
    uint32_t seed = 0;
    Game game = Game::Leaves;
    bool operator==(const Accepted& o) const { return round == o.round && seed == o.seed && game == o.game; }
  };

  void step(RoundBench& b) {
    const RoundState before = b.mine().roundState();
    const bool asks = b.mine().proposal != 0;
    b.party.step(b.now);
    b.round.step(b.now);
    if (b.mine().roundState() == RoundState::Ready && before != RoundState::Ready) {
      TEST_ASSERT_TRUE_MESSAGE(asks, label());  // the offer is my own
      accept(b);
    }
    Start s;
    if (b.round.takeStart(s.game, s.seed, s.at, s.slowDance)) {
      TEST_ASSERT_TRUE_MESSAGE(accepted_ == Accepted({b.mine().round, s.seed, s.game}), label());
      TEST_ASSERT_FALSE_MESSAGE(started_, label());
      TEST_ASSERT_TRUE_MESSAGE(timeReached(b.now, s.at), label());
      started_ = true;
      ++starts;
    }
    if (presses_) press(b);
  }
  void press(RoundBench& b) {
    const bool answered = rng_.below(10) == 0 && b.round.answer(rng_.below(4) != 0);
    if (answered && b.mine().roundState() == RoundState::Ready) accept(b);
    if (rng_.below(20) == 0) b.round.propose(b.now, Game(rng_.below(2)));
    if (rng_.below(20) == 0) b.round.again(b.now);
    if (rng_.below(100) == 0) b.round.report(3, rng_.below(2) == 0 ? RoundState::Done : RoundState::Left, false);
  }
  // The player said yes, and to a round that it has not just played.
  void accept(const RoundBench& b) {
    const TableFrame& t = b.party.table();
    const Accepted now = {t.round, t.seed, t.game};
    TEST_ASSERT_FALSE_MESSAGE(started_ && now == accepted_, label());
    accepted_ = now;
    started_ = false;
  }

  static uint32_t myNonce(const RoundBench& b) {
    if (b.party.hosting()) return b.table.head.from;
    return b.seat.head.from != 0 ? b.seat.head.from : kMyNonce;
  }
  PartyLive randomLive() {
    PartyLive live;
    live.round = uint8_t(1 + rng_.below(3));
    live.setRoundState(RoundState(rng_.below(6)));
    live.score = uint8_t(rng_.next());
    live.proposal = uint8_t(rng_.below(3));
    return live;
  }
  SeatFrame seatFrame(const RoundBench& b, uint8_t board) {
    SeatFrame s = seatOf(board, rng_.below(30) == 0 ? SeatWant::Leave : SeatWant::Sit, myNonce(b), table_);
    s.head.from = pip_;
    if (s.want == SeatWant::Leave) pip_ += 0x1000;
    s.card.games = kAllGames;
    s.gamesRev = kRev;
    s.live = randomLive();
    return s;
  }
  TableFrame tableFrame(const RoundBench& b) {
    TableFrame t = tableOf({kFern}, 0, uint8_t(b.party.table().epoch + rng_.below(3) - 1));
    t.head.table = table_;
    t.head.from = t.seats[0].nonce = fern_;
    t.goodbye = rng_.below(200) == 0;
    if (t.goodbye) fern_ += 0x1000;
    t.guestsHeard = uint8_t(rng_.below(4));
    if (rng_.below(4) == 0) phase_ = PartyPhase(rng_.below(6));  // else it often goes on as a good host does
    else if (rng_.below(4) == 0) phase_ = PartyPhase((uint8_t(phase_) + 1) % 6);
    t.phase = phase_;
    t.left10ms = t.phase == PartyPhase::Playing ? uint16_t(8400 + rng_.below(600)) : uint16_t(rng_.below(40));
    if (rng_.below(phase_ == PartyPhase::Offer ? 2 : 20) == 0) {
      round_ = uint8_t(1 + rng_.below(3));
      seedOfRound_ = 1 + rng_.below(4);
      game_ = Game(rng_.below(2));
    }
    t.round = round_;
    t.seed = seedOfRound_;
    t.game = game_;
    t.proposer = uint8_t(rng_.below(kPartyMax));
    t.players = uint8_t(rng_.below(16));
    t.gamesRev = kRev;
    t.seats[1] = recordOf(kMe, rng_.below(8) == 0 ? SeatState::Held : SeatState::Here);
    t.seats[1].nonce = myNonce(b);
    t.seats[1].live = randomLive();
    t.seats[2] = recordOf(kPip);
    t.seats[2].nonce = pip_;
    t.seats[2].live = randomLive();
    for (SeatRecord& seat : t.seats) seat.card.games = seat.state == SeatState::Empty ? uint8_t(0) : kAllGames;
    return t;
  }

  Pcg32 rng_;
  uint32_t seed_;
  bool presses_;
  uint32_t table_ = 0, fern_ = 0x200, pip_ = 0x300;
  PartyPhase phase_ = PartyPhase::Gather;
  uint8_t round_ = 1;
  uint32_t seedOfRound_ = 1;
  Game game_ = Game::Leaves;
  Accepted accepted_;
  bool started_ = false;
};

void test_no_frame_starts_a_game_without_my_play() {
  for (uint32_t game = 0; game < kGames; ++game) {
    RoundBench b;
    Noise noise(game, false);
    for (uint32_t i = 0; i < kFramesEach; ++i) noise.turn(b);
    TEST_ASSERT_EQUAL_UINT32_MESSAGE(0, noise.starts, noise.label());
    const PartyLive nothing;
    TEST_ASSERT_EQUAL_MEMORY_MESSAGE(&nothing, &b.mine(), sizeof(nothing), noise.label());
  }
}

void test_a_play_starts_that_round_and_only_once() {
  uint32_t starts = 0;
  for (uint32_t game = 0; game < kGames; ++game) {
    RoundBench b;
    Noise noise(game, true);
    for (uint32_t i = 0; i < kFramesEach; ++i) noise.turn(b);
    starts += noise.starts;
  }
  TEST_ASSERT_GREATER_THAN_UINT32(kGames, starts);  // or it says nothing that matters
}

// --- supper and Play! at the same time

void test_a_supper_and_a_play_at_once() {
  for (bool supperFirst : {true, false}) {
    RoundBench b;
    Supper supper(b.party);
    b.keep({kFern, kPip});
    if (supperFirst) TEST_ASSERT_TRUE(supper.start(b.now));
    b.proposes(kFern, Game::Lamb);
    b.go(10);
    TEST_ASSERT_FALSE(supper.start(b.now));  // it runs already, or a game does
    b.expectPhase(supperFirst ? PartyPhase::Supper : PartyPhase::Offer);
    TEST_ASSERT_FALSE(b.round.propose(b.now, Game::Lamb));
    b.go(1000);
    TEST_ASSERT_EQUAL_UINT8(supperFirst ? 0 : 1, b.party.table().round);
    TEST_ASSERT_EQUAL_UINT8(supperFirst ? 1 : 0, b.party.table().supper);
  }
}

// --- everything at once

// For three minutes boards stand still, restart, go home and get out of range while they play.
void test_a_stormy_evening() {
  using namespace world;
  uint32_t starts = 0;
  for (uint32_t run = 0; run < kStorms; ++run) {
    World& w = atTheLeaf(5, 9000 + run, run % 2 == 0 ? 0 : 30, 4);
    Rounds r(w);
    uint32_t backAt[kAirBoards] = {};
    for (const uint32_t end = w.time + 180000; w.time < end; r.tick()) {
      const uint8_t i = uint8_t(w.rng.below(kAirBoards));
      if (r.awake(i) && w.rng.below(100) == 0) r.round(i).propose(w.now(i), Game(w.rng.below(kGameCount)));
      if (r.awake(i) && w.rng.below(200) == 0) r.round(i).again(w.now(i));
      if (r.awake(i) && r.party(i).state() == PartyState::Looking && w.wish[i] == kNobody) {
        for (uint8_t k = 0; k < r.party(i).leaves().size(); ++k) r.party(i).join(w.now(i), k);
      }
      if (backAt[i] != 0 && w.time > backAt[i]) {
        backAt[i] = 0;
        w.takeAway(i, false);
        if (!r.awake(i)) r.plugIn(i);
      }
      if (backAt[i] != 0 || w.rng.below(1500) != 0) continue;
      const uint32_t trouble = w.rng.below(4), ms = 500 + w.rng.below(12000);
      if (trouble == 0) r.stall(i, ms);
      if (trouble == 1) r.unplug(i);
      if (trouble == 2) w.takeAway(i, true);
      if (trouble == 3) r.party(i).leave(w.now(i));
      if (trouble == 1 || trouble == 2) backAt[i] = w.time + ms;
      if (trouble == 3) w.open(i);
    }
    for (const Rounds::Player& p : r.player) starts += p.starts;
  }
  TEST_ASSERT_GREATER_THAN_UINT32(kStorms * 8, starts);
}

}  // namespace

void run_round_crowd_tests() {
  UnitySetTestFile(__FILE__);
  RUN_TEST(test_no_frame_starts_a_game_without_my_play);
  RUN_TEST(test_a_play_starts_that_round_and_only_once);
  RUN_TEST(test_a_supper_and_a_play_at_once);
  RUN_TEST(test_a_stormy_evening);
}
