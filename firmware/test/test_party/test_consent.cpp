// Feature 7: no frame decides for the player. Whatever valid frames arrive, a board that looks for a leaf stays where
// it is, one that sits stays at the table its player chose, and nobody plays a game without having pressed Play.
#include <unity.h>

#include <cstdio>
#include <cstring>

#include "party_bench.h"
#include "party_suites.h"
#include "pcg32.h"

namespace {

using namespace bench;

#ifdef PET_NATIVE
constexpr uint32_t kGames = 100, kFramesEach = 200;
#else
constexpr uint32_t kGames = 5, kFramesEach = 100;  // on the board
#endif

// Keeps note of the tables that the player chose. The board may speak of no other.
struct Watched : Bench {
  void send(const uint8_t* data, size_t len) override {
    Bench::send(data, len);
    const uint32_t spoken = data[8] | data[9] << 8 | data[10] << 16 | uint32_t(data[11]) << 24;
    TEST_ASSERT_TRUE_MESSAGE(spoken == chosen || (own != 0 && spoken == own), "speaks of a table nobody chose");
  }
  uint32_t chosen = 0, own = 0;
};

// Strangers and friends that say anything: that I sit with them, that they keep my table, that a game runs with me.
class Crowd {
 public:
  explicit Crowd(uint32_t seed) : rng_(seed, 3), seed_(seed) {}

  void speak(Watched& b) {
    const uint8_t board = uint8_t(2 + rng_.below(6));
    if (rng_.below(10) == 0) nonce_[board] += 0x1000;  // it restarted
    if (rng_.below(3) == 0) b.hear(board, seatFrame(b, board));
    else b.hear(board, tableFrame(b, board));
    b.run(rng_.below(20) == 0 ? rng_.below(12000) : rng_.below(300), 20);
    if (rng_.below(50) == 0) b.now += 600 + rng_.below(9000);  // my loop stood still
  }
  const char* label() const {
    static char line[24];
    std::snprintf(line, sizeof(line), "seed %lu", (unsigned long)seed_);
    return line;
  }

 private:
  uint32_t someTable(const Watched& b) {
    const uint32_t ids[] = {b.chosen, b.chosen, b.own, b.party.table().head.table, kTable, rng_.next()};
    const uint32_t id = ids[rng_.below(6)];
    return id == 0 ? kTable : id;
  }
  SeatFrame seatFrame(const Watched& b, uint8_t board) {
    SeatFrame s = seatOf(board, SeatWant(1 + rng_.below(3)), rng_.below(4) != 0 ? myNonce(b) : 0x900, someTable(b));
    s.head.from = nonce_[board];
    s.newestRound = uint8_t(rng_.next());
    s.live = randomLive(b);
    return s;
  }
  TableFrame tableFrame(const Watched& b, uint8_t board) {
    TableFrame t;
    t.head.table = someTable(b);
    t.head.from = nonce_[board];
    t.goodbye = rng_.below(12) == 0;
    t.epoch = uint8_t(b.party.table().epoch + rng_.below(4) - 1);
    t.hostSeat = uint8_t(rng_.below(kPartyMax));
    t.guestsHeard = uint8_t(rng_.below(kPartyMax));
    t.phase = PartyPhase(rng_.below(6));
    t.course = Course(rng_.below(7));
    t.left10ms = uint16_t(rng_.next());
    t.round = uint8_t(rng_.next());
    t.supper = uint8_t(rng_.next());
    t.players = uint8_t(rng_.below(16));
    t.seats[t.hostSeat] = recordOf(board);
    t.seats[t.hostSeat].nonce = nonce_[board];
    for (uint8_t i = 0; i < kPartyMax; ++i) {
      if (i == t.hostSeat || rng_.below(2) == 0) continue;
      t.seats[i] = recordOf(uint8_t(20 + i), SeatState(1 + rng_.below(3)));
    }
    const uint8_t mine = uint8_t(rng_.below(kPartyMax));
    if (mine != t.hostSeat && rng_.below(3) != 0) {
      t.seats[mine] = recordOf(kMe, rng_.below(4) == 0 ? SeatState::Away : SeatState::Here);
      t.seats[mine].nonce = myNonce(b);
      t.seats[mine].live = randomLive(b);
      t.seats[mine].live.servedMask = 0;
    }
    return t;
  }
  PartyLive randomLive(const Watched&) {
    PartyLive live;
    live.supper = uint8_t(rng_.next());
    live.round = uint8_t(rng_.next());
    live.setRoundState(RoundState(rng_.below(6)));
    live.proposal = uint8_t(rng_.below(8));
    live.servedMask = uint8_t(rng_.below(16));
    return live;
  }
  // The one that it used last on the air.
  static uint32_t myNonce(const Watched& b) {
    if (b.party.hosting()) return b.table.head.from;
    return b.seat.head.from != 0 ? b.seat.head.from : kMyNonce;
  }

  Pcg32 rng_;
  uint32_t seed_;
  uint32_t nonce_[8] = {0, 0, 0x200, 0x300, 0x400, 0x501, 0x600, 0x700};
};

void expectNothingPressed(Watched& b, const char* label) {
  const PartyLive nothing;
  TEST_ASSERT_EQUAL_MEMORY_MESSAGE(&nothing, &b.party.live(), sizeof(nothing), label);
}

void test_no_frame_moves_a_board_that_only_looks() {
  for (uint32_t game = 0; game < kGames; ++game) {
    Watched b;
    Crowd crowd(game);
    for (uint32_t i = 0; i < kFramesEach; ++i) {
      crowd.speak(b);
      TEST_ASSERT_TRUE_MESSAGE(b.party.state() == PartyState::Looking, crowd.label());
      TEST_ASSERT_NULL_MESSAGE(b.party.seat(0), crowd.label());
    }
    TEST_ASSERT_EQUAL_UINT32_MESSAGE(0, b.sent, crowd.label());
    expectNothingPressed(b, crowd.label());
  }
}

void test_no_frame_opens_a_party() {
  Watched b;
  b.party.leave(b.now);
  b.run(300);
  Crowd crowd(1);
  for (uint32_t i = 0; i < kFramesEach; ++i) crowd.speak(b);
  TEST_ASSERT_TRUE(b.party.state() == PartyState::Off);
  TEST_ASSERT_EQUAL_UINT32(0, b.sent);
}

// The player set a leaf, joined one, or joined one from an own leaf. Frames may take the seat away, but every
// automatic step keeps to those tables (see Watched), and back on the list the board waits for the player.
void test_no_frame_takes_me_to_a_table_i_did_not_choose() {
  uint32_t moves = 0;
  for (uint32_t game = 0; game < kGames; ++game) {
    Watched b;
    Crowd crowd(game);
    if (game % 3 != 1) {
      b.party.setLeaf(b.now);
      b.own = b.party.table().head.table;
    }
    if (game % 3 != 0) {
      b.chosen = kTable;
      b.joinFern(tableOf({kFern}));
    }
    PartyState before = b.party.state();
    for (uint32_t i = 0; i < kFramesEach; ++i) {
      const TableFrame mine = b.party.table();
      crowd.speak(b);
      const PartyState now = b.party.state();
      if (before == PartyState::Looking) TEST_ASSERT_TRUE_MESSAGE(now == PartyState::Looking, crowd.label());
      if (before == PartyState::Hosting && now == before && b.party.table().epoch == mine.epoch) {
        TEST_ASSERT_TRUE_MESSAGE(b.party.table().phase == mine.phase, crowd.label());  // a host decides that itself
        TEST_ASSERT_TRUE_MESSAGE(b.party.table().round == mine.round, crowd.label());
      }
      moves += now != before;
      before = now;
      expectNothingPressed(b, crowd.label());
    }
  }
  TEST_ASSERT_GREATER_THAN_UINT32(kGames, moves);  // or the crowd says nothing that matters
}

}  // namespace

void run_consent_tests() {
  UnitySetTestFile(__FILE__);
  RUN_TEST(test_no_frame_moves_a_board_that_only_looks);
  RUN_TEST(test_no_frame_opens_a_party);
  RUN_TEST(test_no_frame_takes_me_to_a_table_i_did_not_choose);
}
