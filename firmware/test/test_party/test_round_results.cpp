// Feature 7: how a round ends. How long the others wait for a player, who is busy after that, and once more.
#include <unity.h>

#include "party_suites.h"
#include "round_bench.h"

namespace {

using namespace bench;

void expectSeat(const RoundBench& b, uint8_t seat, bool plays, RoundState state, uint8_t score) {
  const RoundSeat s = b.round.of(seat);
  TEST_ASSERT_TRUE(s.plays == plays);
  TEST_ASSERT_EQUAL_INT(int(state), int(s.state));
  TEST_ASSERT_EQUAL_UINT8(score, s.score);
}

// --- the end of a game

void test_the_results_come_when_everybody_is_done() {
  RoundBench b;
  b.play({kFern, kPip});
  b.says(kFern, RoundState::Done, 3);
  b.says(kPip, RoundState::Left, 1);
  b.go(1000);
  b.expectPhase(PartyPhase::Playing);
  b.round.report(6, RoundState::Done, true);
  b.go(10);
  b.expectPhase(PartyPhase::Results);
  TEST_ASSERT_EQUAL_UINT8(8, b.round.secondsLeft(b.now));
  TEST_ASSERT_TRUE(b.round.of(0).best);
  TEST_ASSERT_EQUAL_UINT16(10, b.round.total());
  b.go(kResultsMs - 10);
  b.expectPhase(PartyPhase::Results);
  b.go(20);
  b.expectPhase(PartyPhase::Gather);
  b.expectMine(RoundState::None);
  TEST_ASSERT_EQUAL_UINT8(0, b.mine().score);
}

// A player that gave no sign of life since its yes, one that is lost, and one that only watches: they hold nobody up.
void test_nobody_waits_for_a_player_that_is_gone_or_never_began() {
  RoundBench b;
  b.countdown({kFern, kPip, kOlga});
  b.here[kFern] = false;
  b.says(kPip, RoundState::Watch);  // too sleepy after all
  b.says(kOlga, RoundState::None);
  b.go(kCountdownMs + 100);
  b.expectPhase(PartyPhase::Playing);
  b.round.report(6, RoundState::Done, false);
  b.go(4000);
  b.expectPhase(PartyPhase::Playing);  // FERN can still come back
  b.go(2000);
  TEST_ASSERT_TRUE(b.at(1).state == SeatState::Held);
  b.expectPhase(PartyPhase::Results);
}

void test_after_ninety_seconds_the_others_go_on() {
  RoundBench b;
  b.play({kFern, kPip});
  b.says(kPip, RoundState::Done, 2);
  b.round.report(6, RoundState::Done, false);
  b.go(kRoundMs - 100);
  b.expectPhase(PartyPhase::Playing);
  TEST_ASSERT_FALSE(b.round.busy(1));
  b.go(100);
  b.expectPhase(PartyPhase::Results);
  TEST_ASSERT_TRUE(b.round.busy(1));
  b.go(kResultsMs);
  b.expectPhase(PartyPhase::Gather);

  // FERN is busy: nobody asks it, and nobody waits for its answer.
  TEST_ASSERT_TRUE(b.round.busy(1));
  TEST_ASSERT_TRUE(b.round.mayPropose());
  TEST_ASSERT_TRUE(b.round.propose(b.now, Game::Lamb));
  b.go(20);
  b.says(kPip, RoundState::Ready);  // says() gives PIP the new number; FERN goes on saying the old one
  b.go(20);
  b.expectPhase(PartyPhase::Countdown);
  TEST_ASSERT_EQUAL_UINT8(5, b.party.table().players);
  TEST_ASSERT_TRUE(b.round.busy(1));
}

void test_two_friends_and_one_is_busy_is_too_few() {
  RoundBench b;
  b.play({kFern});
  b.round.report(6, RoundState::Done, false);
  b.go(kRoundMs + kResultsMs + 100);
  b.expectPhase(PartyPhase::Gather);
  TEST_ASSERT_FALSE(b.round.mayPropose());
  b.lives[kFern].setRoundState(RoundState::None);
  b.go(200);
  TEST_ASSERT_TRUE(b.round.mayPropose());
}

// The others have waited long enough: my game goes on, and until it is over I am asked nothing.
void test_i_am_busy_myself() {
  RoundBench b;
  b.sit({kFern, kMe, kPip}, 7);
  b.accept(7);
  b.go(kCountdownMs);
  b.tell(PartyPhase::Results, kResultsMs);
  TEST_ASSERT_TRUE(b.round.busy(1));
  TEST_ASSERT_FALSE(b.round.again(b.now));
  b.tell(PartyPhase::Gather, 0);
  b.expectMine(RoundState::Playing);
  TEST_ASSERT_FALSE(b.round.mayPropose());
  ++b.leaf.round;
  ++b.leaf.seed;
  b.tell(PartyPhase::Offer, kOfferMs);
  TEST_ASSERT_FALSE(b.round.asked());
  TEST_ASSERT_FALSE(b.round.answer(true));
  b.round.report(9, RoundState::Done, false);
  TEST_ASSERT_TRUE(b.round.asked());
}

void test_a_countdown_ends_when_too_few_are_left() {
  RoundBench b;
  b.countdown({kFern, kPip});
  b.goesHome(kFern);
  b.go(20);
  b.expectPhase(PartyPhase::Countdown);
  b.goesHome(kPip);
  b.go(20);
  b.expectPhase(PartyPhase::Gather);
  TEST_ASSERT_TRUE(b.at(1).state == SeatState::Empty);
  b.go(kCountdownMs * 2);
  TEST_ASSERT_EQUAL_UINT32(0, b.starts);
}

// --- once more

void test_again_is_a_new_round_of_the_same_game() {
  RoundBench b;
  b.play({kFern, kPip}, Game::Lift);
  TEST_ASSERT_FALSE(b.round.again(b.now));
  for (uint8_t board : {kFern, kPip}) b.says(board, RoundState::Done, 3);
  b.round.report(6, RoundState::Done, false);
  b.go(20);
  const uint32_t seed = b.party.table().seed;
  b.lives[kFern].proposal = uint8_t(Game::Skip) + 1;  // only the same game
  b.go(200);
  b.expectPhase(PartyPhase::Results);
  TEST_ASSERT_TRUE(b.round.again(b.now));
  TEST_ASSERT_EQUAL_UINT8(6, b.round.of(0).score);  // still on the card
  b.go(20);
  b.expectPhase(PartyPhase::Offer);
  TEST_ASSERT_TRUE(b.party.table().game == Game::Lift);
  TEST_ASSERT_TRUE(b.party.table().seed != seed);
  TEST_ASSERT_EQUAL_UINT8(2, b.party.table().round);
  expectSeat(b, 0, false, RoundState::Ready, 0);
  expectSeat(b, 1, false, RoundState::None, 0);  // its result is of the last round
}

void test_a_guest_asks_for_the_same_game_again() {
  RoundBench b;
  b.sit({kFern, kMe, kPip}, 7);  // it came too late for the round, and answered nothing
  b.tell(PartyPhase::Results, kResultsMs);
  TEST_ASSERT_TRUE(b.round.again(b.now));
  b.go(100);
  TEST_ASSERT_EQUAL_UINT8(int(Game::Skip) + 1, b.seat.live.proposal);
  TEST_ASSERT_EQUAL_UINT8(7, b.seat.live.round);
  ++b.leaf.round;
  ++b.leaf.seed;
  b.leaf.proposer = 1;
  b.tell(PartyPhase::Offer, kOfferMs);
  b.expectMine(RoundState::Ready);

  RoundBench c;  // and as its host sees it
  c.play({kFern, kPip}, Game::Lift);
  for (uint8_t board : {kFern, kPip}) c.says(board, RoundState::Done, 3);
  c.round.report(6, RoundState::Done, false);
  c.go(20);
  c.lives[kPip].proposal = uint8_t(Game::Lift) + 1;
  c.go(200);
  c.expectPhase(PartyPhase::Offer);
  TEST_ASSERT_EQUAL_UINT8(2, c.party.table().proposer);
}

}  // namespace

void run_round_results_tests() {
  UnitySetTestFile(__FILE__);
  RUN_TEST(test_the_results_come_when_everybody_is_done);
  RUN_TEST(test_nobody_waits_for_a_player_that_is_gone_or_never_began);
  RUN_TEST(test_after_ninety_seconds_the_others_go_on);
  RUN_TEST(test_two_friends_and_one_is_busy_is_too_few);
  RUN_TEST(test_i_am_busy_myself);
  RUN_TEST(test_a_countdown_ends_when_too_few_are_left);
  RUN_TEST(test_again_is_a_new_round_of_the_same_game);
  RUN_TEST(test_a_guest_asks_for_the_same_game_again);
}
