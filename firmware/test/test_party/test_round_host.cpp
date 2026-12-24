// Feature 7: the host is lost in the middle of a round. The next one decides by the time: a start that is still ahead
// is cancelled, and a game that runs goes on.
#include <unity.h>

#include "party_suites.h"
#include "round_bench.h"

namespace {

using namespace bench;

// I said yes at the table of FERN, and I am the next in line. PIP plays too.
struct Heir : RoundBench {
  Heir() {
    sit({kFern, kMe, kPip}, 7);
    accept(7);
    leaf.seats[2].live.round = leaf.round;
    leaf.seats[2].live.setRoundState(RoundState::Ready);
    startsAt = leafEnd;
  }
  void until(uint32_t at) { go(at - now); }
  void fernLeaves() {
    TableFrame t = leaf;
    t.goodbye = true;
    t.left10ms = uint16_t(timeReached(now, leafEnd) ? 0 : (leafEnd - now) / 10);
    hear(kFern, t);
    guest = false;
  }
  // PIP follows me, and says that.
  void pipSays(RoundState state) {
    here[kPip] = true;
    lives[kPip].round = leaf.round;
    lives[kPip].setRoundState(state);
    speak(kPip);
  }
  uint32_t startsAt = 0;
};

void test_a_start_that_is_still_ahead_is_cancelled() {
  for (uint32_t before : {2900u, 1000u}) {
    Heir b;
    b.until(b.startsAt - before);
    b.fernLeaves();
    b.go(kClaimMs + 10);
    TEST_ASSERT_TRUE(b.party.hosting());
    b.expectPhase(PartyPhase::Gather);
    b.pipSays(RoundState::Ready);
    b.go(5000);
    TEST_ASSERT_EQUAL_UINT32(0, b.starts);
    b.expectMine(RoundState::None);
    b.pipSays(RoundState::None);
    TEST_ASSERT_TRUE(b.round.propose(b.now, Game::Lift));
    b.go(20);
    b.expectPhase(PartyPhase::Offer);
    TEST_ASSERT_EQUAL_UINT8(b.leaf.round + 1, b.party.table().round);
  }
}

// She goes home 0.1 s before the start: by the time I know that I am the host everybody has begun.
void test_a_start_that_has_passed_goes_on() {
  Heir b;
  b.until(b.startsAt - 100);
  b.fernLeaves();
  b.go(kClaimMs + 20);
  TEST_ASSERT_TRUE(b.party.hosting());
  b.expectPhase(PartyPhase::Playing);
  TEST_ASSERT_EQUAL_UINT32(1, b.starts);
  TEST_ASSERT_EQUAL_UINT32(b.startsAt, b.start.at);
  uint32_t end = 0;
  TEST_ASSERT_TRUE(b.party.deadline(end));
  TEST_ASSERT_UINT32_WITHIN(20, b.startsAt + kRoundMs, end);
  TEST_ASSERT_TRUE(b.at(0).state == SeatState::Held);
  TEST_ASSERT_TRUE(b.round.of(0).plays);
}

// So close to the start the others would hear too late that it is cancelled, and some would play and some not. The same
// when PIP plays already, because its clock is ahead of mine.
void test_a_start_that_is_too_close_goes_on() {
  const struct {
    uint32_t ahead;
    bool begun, goesOn;
  } kCases[] = {{520, false, false}, {490, false, true}, {900, true, true}};
  for (const auto& c : kCases) {
    Heir b;
    b.until(b.startsAt - c.ahead - kClaimMs);
    if (c.begun) b.leaf.seats[2].live.setRoundState(RoundState::Playing);
    b.tell();
    b.fernLeaves();
    b.go(kClaimMs);
    TEST_ASSERT_TRUE(b.party.hosting());
    b.go(c.ahead + 10);
    TEST_ASSERT_EQUAL_UINT32(c.goesOn ? 1 : 0, b.starts);
    b.expectPhase(c.goesOn ? PartyPhase::Playing : PartyPhase::Gather);
    if (c.goesOn) TEST_ASSERT_EQUAL_UINT32(b.startsAt, b.start.at);
  }
}

// She is unplugged. Everybody starts by the clock, and 8 s later I keep the table.
void test_the_host_is_unplugged_before_the_start() {
  for (uint32_t before : {2900u, 1000u, 100u}) {
    Heir b;
    b.until(b.startsAt - before);
    b.guest = false;
    b.go(kLostMs + 200);
    TEST_ASSERT_TRUE(b.party.hosting());
    TEST_ASSERT_EQUAL_UINT32(1, b.starts);
    TEST_ASSERT_EQUAL_UINT32(b.startsAt, b.start.at);
    b.expectPhase(PartyPhase::Playing);
    b.pipSays(RoundState::Playing);
    uint32_t end = 0;
    TEST_ASSERT_TRUE(b.party.deadline(end));
    TEST_ASSERT_UINT32_WITHIN(20, b.startsAt + kRoundMs, end);
    b.round.report(5, RoundState::Done, false);
    b.go(1000);
    b.expectPhase(PartyPhase::Playing);
    b.pipSays(RoundState::Done);
    b.go(20);
    b.expectPhase(PartyPhase::Results);
  }
}

void test_the_host_is_lost_during_the_game() {
  for (bool saidGoodbye : {true, false}) {
    Heir b;
    b.leaf.proposer = 0;
    b.until(b.startsAt);
    b.leaf.seats[0].live.round = b.leaf.round;
    b.leaf.seats[0].live.setRoundState(RoundState::Playing);
    b.leaf.seats[0].live.score = 8;
    b.leaf.seats[2].live.setRoundState(RoundState::Playing);
    b.tell(PartyPhase::Playing, kRoundMs);
    b.go(20000);
    if (saidGoodbye) b.fernLeaves();
    b.guest = false;
    b.go(saidGoodbye ? 200 : kLostMs + 200);
    TEST_ASSERT_TRUE(b.party.hosting());
    b.pipSays(RoundState::Playing);
    b.expectPhase(PartyPhase::Playing);
    TEST_ASSERT_EQUAL_UINT16(8, b.round.total());
    TEST_ASSERT_EQUAL_UINT16(2 * winLine(Game::Skip), b.round.goal());
    TEST_ASSERT_EQUAL_UINT32(1, b.starts);
    b.go(b.startsAt + kRoundMs - 100 - b.now);
    b.expectPhase(PartyPhase::Playing);
    b.go(200);
    b.expectPhase(PartyPhase::Results);  // the time that was left, not another 90 s
    b.go(1000);                          // every table that I send is checked
  }
}

void test_an_offer_is_cancelled_with_its_host() {
  for (bool saidGoodbye : {true, false}) {
    RoundBench b;
    b.sit({kFern, kMe, kPip}, 7);
    ++b.leaf.round;
    b.tell(PartyPhase::Offer, kOfferMs);
    TEST_ASSERT_TRUE(b.round.answer(true));
    b.leaf.goodbye = saidGoodbye;
    if (saidGoodbye) b.tell();
    b.guest = false;
    b.go(saidGoodbye ? 200 : kLostMs + 100);
    TEST_ASSERT_TRUE(b.party.hosting());
    b.expectPhase(PartyPhase::Gather);
    b.expectMine(RoundState::None);
  }
}

// I missed the last offer. The friends play it, and I keep the table: for me they are busy until they are done.
void test_a_new_host_that_is_one_round_behind() {
  RoundBench b;
  b.sit({kFern, kMe, kPip, kOlga}, 7);
  b.leaf.goodbye = true;
  b.tell();
  b.guest = false;
  b.go(200);
  TEST_ASSERT_TRUE(b.party.hosting());
  for (uint8_t board : {kPip, kOlga}) {
    b.here[board] = true;
    b.lives[board].round = 8;
    b.lives[board].setRoundState(RoundState::Playing);
  }
  b.go(200);
  b.expectPhase(PartyPhase::Gather);
  TEST_ASSERT_TRUE(b.round.busy(2));
  TEST_ASSERT_FALSE(b.round.mayPropose());  // nobody is free
  b.lives[kPip].setRoundState(RoundState::None);
  b.go(200);
  TEST_ASSERT_TRUE(b.round.propose(b.now, Game::Drip));
  b.go(20);
  b.expectPhase(PartyPhase::Offer);
}

// Numbers of rounds wrap, and none is ever 0.
void test_rounds_past_number_255() {
  RoundBench b;
  b.sit({kFern, kMe, kPip}, 253);
  b.leaf.goodbye = true;
  b.tell();
  b.guest = false;
  b.go(200);
  TEST_ASSERT_TRUE(b.party.hosting());
  b.here[kPip] = true;
  for (uint8_t round : {254, 255, 1, 2}) {
    b.says(kPip, RoundState::None);
    TEST_ASSERT_TRUE(b.round.propose(b.now, Game::Drip));
    b.go(20);
    TEST_ASSERT_EQUAL_UINT8(round, b.party.table().round);
    b.says(kPip, RoundState::Ready);
    b.go(20);
    b.expectPhase(PartyPhase::Countdown);
    b.go(kCountdownMs + 20);
    b.expectMine(RoundState::Playing);
    b.says(kPip, RoundState::Done, 3);
    b.round.report(4, RoundState::Done, false);
    b.go(20);
    b.expectPhase(PartyPhase::Results);
    TEST_ASSERT_EQUAL_UINT16(7, b.round.total());
    b.go(kResultsMs);
    b.expectPhase(PartyPhase::Gather);
  }
  TEST_ASSERT_EQUAL_UINT32(4, b.starts);
}

// It went out of range in the middle of the game and comes back with its nonce, or it restarted.
void test_a_player_comes_back() {
  RoundBench b;
  b.play({kFern, kPip}, Game::Lift);
  b.says(kPip, RoundState::Playing, 6);
  b.here[kPip] = false;
  b.go(kLostMs + 200);
  TEST_ASSERT_EQUAL_UINT16(2 * winLine(Game::Lift), b.round.goal());
  SeatFrame restarted = seatOf(kPip, SeatWant::Knock, kMyNonce, b.party.table().head.table);
  restarted.head.from = 0x999;
  restarted.gamesRev = kRev;
  b.hear(kPip, restarted);
  b.go(20);
  TEST_ASSERT_TRUE(b.at(3).state == SeatState::Here);
  TEST_ASSERT_FALSE(b.round.of(3).plays);  // it is no player any more, and its points stay where they are
  TEST_ASSERT_TRUE(b.round.of(2).plays);
  TEST_ASSERT_EQUAL_UINT16(2 * winLine(Game::Lift), b.round.goal());
  TEST_ASSERT_EQUAL_UINT16(6, b.round.total());
}

// --- I sit down again

// Somebody has my seat and the leaf is full. Later there is a place for me again.
void loseMySeatAndComeBack(RoundBench& b) {
  const TableFrame before = b.leaf;
  b.leaf.seats[1] = recordOf(kOlga);
  b.leaf.seats[3] = recordOf(6);
  b.tell();
  TEST_ASSERT_TRUE(b.party.state() == PartyState::Looking);
  b.go(20);
  b.leaf = before;
  b.leaf.seats[1] = {};
  b.tell();
  TEST_ASSERT_TRUE(b.party.join(b.now, 0));
  b.go(500);  // the goodbyes of my old seat go first
  b.leaf.seats[1] = recordOf(kMe);
  b.leaf.seats[1].nonce = b.seat.head.from;  // a new one
  b.leaf.seats[1].card.games = kAllGames;
  b.tell();
  b.step();
  TEST_ASSERT_TRUE(b.party.state() == PartyState::Seated);
}

void test_nothing_follows_me_to_another_leaf() {
  RoundBench b;
  b.sit({kFern, kMe, kPip}, 0);  // like every new leaf
  TEST_ASSERT_TRUE(b.round.propose(b.now, Game::Lamb));
  loseMySeatAndComeBack(b);
  TEST_ASSERT_EQUAL_UINT8(0, b.mine().proposal);

  RoundBench c;
  c.sit({kFern, kMe, kPip}, 7);
  ++c.leaf.round;
  c.tell(PartyPhase::Offer, kOfferMs);
  TEST_ASSERT_TRUE(c.round.answer(true));
  loseMySeatAndComeBack(c);
  c.expectMine(RoundState::None);
  TEST_ASSERT_TRUE(c.round.asked());  // the host knows nothing of my yes
}

}  // namespace

void run_round_host_tests() {
  UnitySetTestFile(__FILE__);
  RUN_TEST(test_a_start_that_is_still_ahead_is_cancelled);
  RUN_TEST(test_a_start_that_has_passed_goes_on);
  RUN_TEST(test_a_start_that_is_too_close_goes_on);
  RUN_TEST(test_the_host_is_unplugged_before_the_start);
  RUN_TEST(test_the_host_is_lost_during_the_game);
  RUN_TEST(test_an_offer_is_cancelled_with_its_host);
  RUN_TEST(test_a_new_host_that_is_one_round_behind);
  RUN_TEST(test_rounds_past_number_255);
  RUN_TEST(test_a_player_comes_back);
  RUN_TEST(test_nothing_follows_me_to_another_leaf);
}
