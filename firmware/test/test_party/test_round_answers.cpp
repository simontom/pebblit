// Feature 7: who is asked for a round, what an answer is, and who plays in the end.
#include <unity.h>

#include "party_suites.h"
#include "round_bench.h"

namespace {

using namespace bench;

constexpr uint8_t kNewcomer = 6;

void test_everybody_says_yes() {
  RoundBench b;
  b.keep({kFern, kPip});
  b.proposes(kFern, Game::Dance);
  b.go(10);
  b.says(kFern, RoundState::Ready);
  b.says(kPip, RoundState::Ready);
  b.go(1000);
  b.expectPhase(PartyPhase::Offer);  // it is my turn
  TEST_ASSERT_TRUE(b.round.answer(true));
  TEST_ASSERT_FALSE(b.round.answer(false));  // said is said
  b.go(20);
  b.expectPhase(PartyPhase::Countdown);
  TEST_ASSERT_EQUAL_UINT8(7, b.party.table().players);
  TEST_ASSERT_FALSE(b.party.table().slowDance);
  TEST_ASSERT_EQUAL_UINT8(3, b.round.secondsLeft(b.now));
  TEST_ASSERT_TRUE(b.round.of(2).plays);
  TEST_ASSERT_FALSE(b.round.of(3).plays);
}

void test_no_answer_means_watch() {
  RoundBench b;
  b.keep({kFern, kPip});
  TEST_ASSERT_TRUE(b.round.propose(b.now, Game::Dance));
  b.go(20);
  const uint32_t asked = b.now - 10;
  b.says(kFern, RoundState::Ready);
  b.go(kOfferMs - 20);
  b.expectPhase(PartyPhase::Offer);
  b.go(20);
  b.expectPhase(PartyPhase::Countdown);
  TEST_ASSERT_UINT32_WITHIN(20, asked + kOfferMs, b.now);
  TEST_ASSERT_EQUAL_UINT8(3, b.party.table().players);
}

void test_fewer_than_two_players_do_not_start() {
  for (uint32_t wait = 10; wait <= 100; wait += 10) {  // since the last frame: when is the next one allowed?
    RoundBench b;
    b.keep({kFern, kPip});
    TEST_ASSERT_TRUE(b.round.propose(b.now, Game::Dance));
    b.go(100);
    b.says(kFern, RoundState::Watch);
    b.go(wait);
    b.says(kPip, RoundState::Watch);
    for (int i = 0; i < 20; ++i) {
      b.go(10);
      TEST_ASSERT_TRUE(b.table.phase != PartyPhase::Countdown);  // nobody sees a countdown that is none
    }
    b.expectPhase(PartyPhase::Gather);
    b.expectMine(RoundState::None);
    b.go(kCountdownMs * 2);
    TEST_ASSERT_EQUAL_UINT32(0, b.starts);
    TEST_ASSERT_TRUE(b.round.propose(b.now, Game::Dance));
  }
  RoundBench b;  // only I want to, and the offer runs out
  b.keep({kFern, kPip});
  TEST_ASSERT_TRUE(b.round.propose(b.now, Game::Dance));
  for (uint32_t ms = 0; ms < kOfferMs + 500; ms += 10) {
    b.go(10);
    TEST_ASSERT_TRUE(b.table.phase != PartyPhase::Countdown);
  }
  b.expectPhase(PartyPhase::Gather);
}

// One young player, wherever it sits, and the river is slow for all.
void test_a_pebbling_slows_the_dance_down_for_all() {
  for (uint8_t young : {kMe, kFern, kPip}) {
    RoundBench b;
    b.cards[young].stage = Stage::Pebbling;
    b.party.setCard(b.cards[kMe]);
    b.keep({kFern, kPip});
    TEST_ASSERT_TRUE(b.round.propose(b.now, Game::Dance));
    b.go(20);
    for (uint8_t board : {kFern, kPip}) b.says(board, RoundState::Ready);
    b.go(20);
    b.expectPhase(PartyPhase::Countdown);
    TEST_ASSERT_TRUE(b.party.table().slowDance);
  }
  for (bool plays : {true, false}) {
    RoundBench b;
    b.cards[kPip].stage = Stage::Pebbling;
    b.keep({kFern, kPip});
    TEST_ASSERT_TRUE(b.round.propose(b.now, Game::Dance));
    b.go(20);
    b.says(kFern, RoundState::Ready);
    b.says(kPip, plays ? RoundState::Ready : RoundState::Watch);
    b.go(20);
    b.expectPhase(PartyPhase::Countdown);
    TEST_ASSERT_TRUE(b.party.table().slowDance == plays);
    b.go(kCountdownMs + 20);
    TEST_ASSERT_TRUE(b.start.slowDance == plays);
  }
}

// Nobody in the mist is waited for, and a yes from there does not count.
void test_the_mist_does_not_answer() {
  RoundBench b;
  b.keep({kFern, kPip});
  b.here[kPip] = false;
  TEST_ASSERT_TRUE(b.round.propose(b.now, Game::Dance));
  b.go(100);
  b.says(kPip, RoundState::Ready);
  b.go(kAwayMs + 10);
  TEST_ASSERT_TRUE(b.at(2).state == SeatState::Away);
  b.expectPhase(PartyPhase::Offer);
  b.says(kFern, RoundState::Ready);
  b.go(10);
  b.expectPhase(PartyPhase::Countdown);
  TEST_ASSERT_EQUAL_UINT8(3, b.party.table().players);
}

// It came when the offer was already out, and cannot play that game, or has one with other rules.
void test_whoever_cannot_play_it_is_not_asked() {
  for (bool otherRules : {false, true}) {
    RoundBench b;
    b.keep({kFern});
    TEST_ASSERT_TRUE(b.round.propose(b.now, Game::Echo));
    b.go(20);
    if (otherRules) b.revs[kPip] = kRev + 1;
    else b.cards[kPip].games = uint8_t(kAllGames & ~(1u << int(Game::Echo)));
    b.here[kPip] = true;
    b.speak(kPip, SeatWant::Knock);
    b.says(kPip, RoundState::Ready);  // whatever it says
    b.says(kFern, RoundState::Ready);
    b.go(20);
    b.expectPhase(PartyPhase::Countdown);
    TEST_ASSERT_EQUAL_UINT8(3, b.party.table().players);

    RoundBench c;
    c.sit({kFern, kMe, kPip}, 7);
    c.leaf.seats[1].card.games = uint8_t(otherRules ? 0 : 1u << int(Game::Lamb));  // the host knows it from me
    c.tell(PartyPhase::Offer, kOfferMs);
    TEST_ASSERT_FALSE(c.round.asked());
    TEST_ASSERT_FALSE(c.round.answer(true));
  }
}

void test_the_one_who_asked_goes_home_during_its_offer() {
  RoundBench b;
  b.keep({kFern, kPip});
  b.proposes(kFern, Game::Dance);
  b.go(10);
  b.says(kFern, RoundState::Ready);
  b.goesHome(kFern);
  b.go(20);
  b.expectPhase(PartyPhase::Offer);
  TEST_ASSERT_EQUAL_UINT8(1, b.party.table().proposer);
  TEST_ASSERT_TRUE(b.at(1).state == SeatState::Empty);
  b.says(kPip, RoundState::Ready);
  TEST_ASSERT_TRUE(b.round.answer(true));
  b.go(200);  // every table that I send is checked
  b.expectPhase(PartyPhase::Countdown);
  TEST_ASSERT_EQUAL_UINT8(5, b.party.table().players);
}

// Every screen says who asked, by its seat.
void test_a_newcomer_is_not_taken_for_the_one_who_asked() {
  RoundBench b;
  b.keep({kFern});
  b.here[kPip] = true;
  b.speak(kPip, SeatWant::Knock);
  b.proposes(kFern, Game::Dance);
  b.go(10);
  b.goesHome(kFern);
  b.go(20);
  b.expectPhase(PartyPhase::Offer);
  b.speak(kOlga, SeatWant::Knock);
  TEST_ASSERT_TRUE(b.at(1).state == SeatState::Empty);
  TEST_ASSERT_EQUAL_UINT32(nonceOf(kOlga), b.at(3).nonce);
  b.speak(kNewcomer, SeatWant::Knock);  // there is no other seat for it
  TEST_ASSERT_EQUAL_UINT32(nonceOf(kNewcomer), b.at(1).nonce);
}

void test_an_answer_needs_an_offer() {
  RoundBench b;
  b.sit({kFern, kMe, kPip}, 7);
  TEST_ASSERT_FALSE(b.round.asked());
  TEST_ASSERT_FALSE(b.round.answer(true));
  b.leaf.round = 8;
  b.tell(PartyPhase::Offer, kOfferMs);
  TEST_ASSERT_TRUE(b.round.asked());
  TEST_ASSERT_TRUE(b.round.answer(false));
  b.expectMine(RoundState::Watch);
  TEST_ASSERT_EQUAL_UINT8(8, b.mine().round);
  TEST_ASSERT_FALSE(b.round.asked());
}

// A new host may be behind and use a number again. The seed says that it is another round.
void test_a_used_number_with_another_seed_is_a_new_offer() {
  RoundBench b;
  b.sit({kFern, kMe, kPip}, 7);
  b.leaf.round = 8;
  b.tell(PartyPhase::Offer, kOfferMs);
  TEST_ASSERT_TRUE(b.round.answer(false));
  ++b.leaf.seed;
  b.tell(PartyPhase::Offer, kOfferMs);
  TEST_ASSERT_TRUE(b.round.asked());
  b.expectMine(RoundState::None);
}

// The numbers of the spec. All the other tests count with the constants.
void test_the_times_of_a_round() {
  TEST_ASSERT_EQUAL_UINT32(5000, kProposalMs);
  TEST_ASSERT_EQUAL_UINT32(15000, kOfferMs);
  TEST_ASSERT_EQUAL_UINT32(3000, kCountdownMs);
  TEST_ASSERT_EQUAL_UINT32(500, kCancelMs);
  TEST_ASSERT_EQUAL_UINT32(90000, kRoundMs);
  TEST_ASSERT_EQUAL_UINT32(8000, kResultsMs);
  TEST_ASSERT_EQUAL_UINT32(5000, kLateMs);
  TEST_ASSERT_EQUAL_UINT32(30000, kRestMs);
}

}  // namespace

void run_round_answer_tests() {
  UnitySetTestFile(__FILE__);
  RUN_TEST(test_everybody_says_yes);
  RUN_TEST(test_no_answer_means_watch);
  RUN_TEST(test_fewer_than_two_players_do_not_start);
  RUN_TEST(test_a_pebbling_slows_the_dance_down_for_all);
  RUN_TEST(test_the_mist_does_not_answer);
  RUN_TEST(test_whoever_cannot_play_it_is_not_asked);
  RUN_TEST(test_the_one_who_asked_goes_home_during_its_offer);
  RUN_TEST(test_a_newcomer_is_not_taken_for_the_one_who_asked);
  RUN_TEST(test_an_answer_needs_an_offer);
  RUN_TEST(test_a_used_number_with_another_seed_is_a_new_offer);
  RUN_TEST(test_the_times_of_a_round);
}
