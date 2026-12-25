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
  expectSeat(b, 0, false, RoundState::Done, 6);  // it is over for all, but see the next test
}

// I finished out of range, and my own copy of the table came to its end without my friends. They still play: when they
// hear me again, I say what I have reached.
void test_a_result_of_mine_stays_until_another_round() {
  for (bool sameNumber : {false, true}) {
    RoundBench b;
    b.sit({kFern, kMe, kPip}, 7);
    b.accept(7);
    b.go(kCountdownMs);
    b.tell(PartyPhase::Playing, kRoundMs);
    b.round.report(4, RoundState::Done, true);
    b.guest = false;  // I hear nobody any more
    b.go(30000);
    TEST_ASSERT_TRUE(b.party.hosting());
    b.expectPhase(PartyPhase::Gather);
    b.expectMine(RoundState::Done);
    TEST_ASSERT_EQUAL_UINT8(8, b.mine().round);
    TEST_ASSERT_EQUAL_UINT8(4, b.mine().score);
    TEST_ASSERT_TRUE(b.mine().best());

    b.guest = true;
    b.leaf.epoch = uint8_t(b.party.table().epoch + 1);
    b.leaf.round = sameNumber ? 8 : 9;  // a host that was behind may use a number again
    ++b.leaf.seed;
    b.tell(PartyPhase::Offer, kOfferMs);
    TEST_ASSERT_EQUAL_UINT8(1, b.party.mySeat());
    expectSeat(b, 1, true, RoundState::None, 0);
    TEST_ASSERT_TRUE(b.round.asked());
  }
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

// My loop stood still for the whole game, and FERN only waits. Then no time is left, which is not "for ever".
void test_a_host_that_sleeps_through_the_game() {
  for (uint32_t late : {kRoundMs, kRoundMs + 5000}) {
    RoundBench b;
    b.countdown({kFern});
    uint32_t start = 0;
    TEST_ASSERT_TRUE(b.party.deadline(start));
    b.now = start + late;
    b.says(kFern, RoundState::Ready);
    b.step();
    b.go(50);
    b.expectPhase(PartyPhase::Results);
    TEST_ASSERT_EQUAL_UINT32(0, b.starts);
  }
}

// PIP still plays an older round. It stays busy, whatever the others do meanwhile.
void test_a_busy_friend_during_the_next_round() {
  RoundBench b;
  b.keep({kFern, kPip});
  b.lives[kPip].round = 200;
  b.lives[kPip].setRoundState(RoundState::Playing);
  b.speak(kPip);
  TEST_ASSERT_TRUE(b.round.propose(b.now, Game::Skip));
  b.go(30);
  b.says(kFern, RoundState::Ready);
  b.go(30);
  for (PartyPhase phase : {PartyPhase::Countdown, PartyPhase::Playing}) {
    b.expectPhase(phase);
    TEST_ASSERT_EQUAL_UINT8(3, b.party.table().players);
    TEST_ASSERT_TRUE(b.round.busy(2));
    TEST_ASSERT_FALSE(b.round.busy(0));
    b.go(kCountdownMs);
  }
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
  b.tell(PartyPhase::Gather, 0);
  b.round.report(9, RoundState::Done, false);
  TEST_ASSERT_TRUE(b.round.propose(b.now, Game::Lamb));  // in the same loop
  b.go(100);
  TEST_ASSERT_EQUAL_UINT8(int(Game::Lamb) + 1, b.seat.live.proposal);
  TEST_ASSERT_EQUAL_UINT8(0, b.seat.live.score);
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

// Who only said yes has not started: its share would be missing at the end.
void test_the_goal_counts_whoever_has_started() {
  RoundBench b;
  b.countdown({kFern, kPip});
  TEST_ASSERT_EQUAL_UINT16(0, b.round.goal());
  b.go(kCountdownMs);
  b.says(kFern, RoundState::Playing);
  b.go(10);
  TEST_ASSERT_TRUE(b.round.of(2).state == RoundState::Ready);
  TEST_ASSERT_EQUAL_UINT16(2 * winLine(Game::Skip), b.round.goal());
}

// --- once more

void test_once_more_needs_a_second_pet_that_is_free() {
  RoundBench b;
  b.play({kFern});
  b.round.report(6, RoundState::Done, false);
  b.go(kRoundMs);
  b.expectPhase(PartyPhase::Results);
  TEST_ASSERT_FALSE(b.round.somebodyFree());  // FERN still plays
  TEST_ASSERT_FALSE(b.round.again(b.now));
  b.says(kFern, RoundState::Done, 3);
  TEST_ASSERT_TRUE(b.round.somebodyFree());
  b.goesHome(kFern);
  b.go(20);
  TEST_ASSERT_FALSE(b.round.somebodyFree());
  TEST_ASSERT_FALSE(b.round.again(b.now));
  b.go(20);
  b.expectPhase(PartyPhase::Results);
}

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

// I heard nothing of the last round: what I still say is about the one before.
void test_again_after_a_round_without_me() {
  RoundBench b;
  b.sit({kFern, kMe, kPip}, 7);
  b.accept(7);
  b.go(kCountdownMs);
  b.round.report(4, RoundState::Done, false);
  ++b.leaf.round;
  ++b.leaf.seed;
  b.tell(PartyPhase::Results, kResultsMs);
  b.leaf.seats[2].card.games = uint8_t(kAllGames & ~(1u << int(Game::Skip)));
  b.tell();
  TEST_ASSERT_FALSE(b.round.again(b.now));  // PIP cannot play it any more
  b.leaf.seats[2].card.games = kAllGames;
  b.tell();
  TEST_ASSERT_TRUE(b.round.again(b.now));
  b.go(100);
  TEST_ASSERT_EQUAL_UINT8(int(Game::Skip) + 1, b.seat.live.proposal);
  expectSeat(b, 1, true, RoundState::None, 0);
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

  RoundBench d;  // now it has played, and its result stays on the card
  d.sit({kFern, kMe, kPip}, 7);
  d.accept(7);
  d.go(kCountdownMs);
  d.round.report(4, RoundState::Done, false);
  d.tell(PartyPhase::Results, kResultsMs);
  d.go(100);
  TEST_ASSERT_TRUE(d.round.again(d.now));
  d.go(kSendGapMs + 10);  // it does not wait for the beacon
  TEST_ASSERT_EQUAL_UINT8(int(Game::Skip) + 1, d.seat.live.proposal);
  expectSeat(d, 1, true, RoundState::Done, 4);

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

// Until its results are gone a late player sees the points of its own round, and then no longer.
void test_how_long_my_round_is_on_the_table() {
  RoundBench b;
  TEST_ASSERT_FALSE(b.round.mineOnTable());
  b.play({kFern, kPip});
  TEST_ASSERT_TRUE(b.round.mineOnTable());
  b.round.report(3, RoundState::Playing, false);
  b.go(kRoundMs + 100);
  b.expectPhase(PartyPhase::Results);
  TEST_ASSERT_TRUE(b.round.mineOnTable());
  b.go(kResultsMs);
  b.expectPhase(PartyPhase::Gather);
  TEST_ASSERT_FALSE(b.round.mineOnTable());
}

// Two halves of a table have each played a round with the same number, and they are together again.
void test_the_round_of_the_other_half_is_not_mine() {
  RoundBench b;
  b.sit({kFern, kMe, kPip}, 7);
  b.accept(7);
  b.go(kCountdownMs);
  b.tell(PartyPhase::Playing, kRoundMs);
  TEST_ASSERT_TRUE(b.round.mineOnTable());
  ++b.leaf.seed;
  b.tell();
  b.step();
  TEST_ASSERT_EQUAL_UINT8(b.party.table().round, b.mine().round);
  TEST_ASSERT_FALSE(b.round.mineOnTable());
}

// The card is up for 8 s at the most. Whoever ends its game during them reads its points in the strip as well.
void test_who_misses_the_card() {
  RoundBench b;
  b.play({kFern, kPip});
  b.round.report(3, RoundState::Playing, false);
  TEST_ASSERT_FALSE(b.round.missesCard());
  b.go(kRoundMs + 100);
  b.expectPhase(PartyPhase::Results);
  TEST_ASSERT_TRUE(b.round.missesCard());
  b.go(kResultsMs);
  TEST_ASSERT_TRUE(b.round.missesCard());
}

// No honest host says that its results stay for minutes, or for ever. A new host must not keep such an end.
void test_results_end_under_a_new_host() {
  for (const uint16_t left : {kNoLimit, uint16_t(kNoLimit - 1)}) {
    RoundBench b;
    b.sit({kFern, kMe, kPip}, 7);
    b.leaf.phase = PartyPhase::Results;
    b.leaf.left10ms = left;
    b.hear(kFern, b.leaf);
    b.step();
    b.guest = false;
    b.hear(kFern, goodbye(b.leaf));
    b.go(200);
    TEST_ASSERT_TRUE(b.party.hosting());
    b.expectPhase(PartyPhase::Results);
    b.go(kResultsMs);
    b.expectPhase(PartyPhase::Gather);
  }
}

}  // namespace

void run_round_results_tests() {
  UnitySetTestFile(__FILE__);
  RUN_TEST(test_the_results_come_when_everybody_is_done);
  RUN_TEST(test_a_result_of_mine_stays_until_another_round);
  RUN_TEST(test_nobody_waits_for_a_player_that_is_gone_or_never_began);
  RUN_TEST(test_after_ninety_seconds_the_others_go_on);
  RUN_TEST(test_two_friends_and_one_is_busy_is_too_few);
  RUN_TEST(test_a_host_that_sleeps_through_the_game);
  RUN_TEST(test_a_busy_friend_during_the_next_round);
  RUN_TEST(test_i_am_busy_myself);
  RUN_TEST(test_a_countdown_ends_when_too_few_are_left);
  RUN_TEST(test_the_goal_counts_whoever_has_started);
  RUN_TEST(test_once_more_needs_a_second_pet_that_is_free);
  RUN_TEST(test_again_is_a_new_round_of_the_same_game);
  RUN_TEST(test_again_after_a_round_without_me);
  RUN_TEST(test_a_guest_asks_for_the_same_game_again);
  RUN_TEST(test_how_long_my_round_is_on_the_table);
  RUN_TEST(test_the_round_of_the_other_half_is_not_mine);
  RUN_TEST(test_who_misses_the_card);
  RUN_TEST(test_results_end_under_a_new_host);
}
