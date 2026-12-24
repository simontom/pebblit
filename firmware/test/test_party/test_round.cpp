// Feature 7: from a Play! to the players of a round. Who may ask for which game, who is asked, and what an answer is.
#include <unity.h>

#include "party_suites.h"
#include "round_bench.h"

namespace {

using namespace bench;

constexpr uint8_t kNewcomer = 6;

// --- a Play! of my own

void test_a_play_of_mine_becomes_an_offer_and_i_am_in() {
  RoundBench b;
  b.keep({kFern, kPip});
  TEST_ASSERT_TRUE(b.round.mayPropose());
  TEST_ASSERT_EQUAL_UINT8(kAllGames, b.round.commonGames());
  TEST_ASSERT_TRUE(b.round.propose(b.now, Game::Drip));
  b.go(20);
  b.expectPhase(PartyPhase::Offer);
  const TableFrame& t = b.party.table();
  TEST_ASSERT_TRUE(t.game == Game::Drip);
  TEST_ASSERT_EQUAL_UINT8(0, t.proposer);
  TEST_ASSERT_EQUAL_UINT8(1, t.round);
  TEST_ASSERT_TRUE(t.seed != 0);
  TEST_ASSERT_EQUAL_UINT8(15, b.round.secondsLeft(b.now));
  TEST_ASSERT_TRUE(b.round.of(0).state == RoundState::Ready);  // I pressed Play! already
  TEST_ASSERT_TRUE(b.round.of(1).state == RoundState::None);
  TEST_ASSERT_FALSE(b.round.asked());
  TEST_ASSERT_FALSE(b.round.mayPropose());
  TEST_ASSERT_EQUAL_UINT8(0, b.mine().proposal);
}

void test_a_guest_asks_its_host() {
  RoundBench b;
  b.sit({kFern, kMe, kPip}, 7);
  b.round.choosing(true);
  b.go(100);
  TEST_ASSERT_TRUE(b.seat.live.choosing());
  TEST_ASSERT_TRUE(b.round.propose(b.now, Game::Lamb));
  b.go(100);
  TEST_ASSERT_EQUAL_UINT8(int(Game::Lamb) + 1, b.seat.live.proposal);
  TEST_ASSERT_EQUAL_UINT8(7, b.seat.live.round);
  TEST_ASSERT_TRUE(b.seat.live.roundState() == RoundState::None);
  TEST_ASSERT_FALSE(b.seat.live.choosing());
  TEST_ASSERT_FALSE(b.round.propose(b.now, Game::Drip));  // one at a time

  b.leaf.round = 8;
  b.leaf.game = Game::Lamb;
  b.leaf.proposer = 1;
  b.tell(PartyPhase::Offer, kOfferMs);
  b.expectMine(RoundState::Ready);
  TEST_ASSERT_EQUAL_UINT8(8, b.mine().round);
  TEST_ASSERT_EQUAL_UINT8(0, b.mine().proposal);
}

// Somebody else was faster. I pressed Play! for another game, so I am asked like everybody.
void test_an_offer_of_somebody_else_is_no_yes_of_mine() {
  for (bool sameGame : {false, true}) {
    RoundBench b;
    b.sit({kFern, kMe, kPip}, 7);
    TEST_ASSERT_TRUE(b.round.propose(b.now, Game::Lamb));
    b.leaf.round = 8;
    b.leaf.game = sameGame ? Game::Lamb : Game::Lift;
    b.leaf.proposer = sameGame ? 2 : 1;
    b.tell(PartyPhase::Offer, kOfferMs);
    b.expectMine(RoundState::None);
    TEST_ASSERT_EQUAL_UINT8(0, b.mine().proposal);
    TEST_ASSERT_TRUE(b.round.asked());
  }
}

void test_a_play_that_nobody_takes_up_is_forgotten() {
  RoundBench b;
  b.sit({kFern, kMe}, 7);
  TEST_ASSERT_TRUE(b.round.propose(b.now, Game::Lamb));
  b.go(kProposalMs - 10);
  TEST_ASSERT_EQUAL_UINT8(int(Game::Lamb) + 1, b.mine().proposal);
  b.go(10);
  TEST_ASSERT_EQUAL_UINT8(0, b.mine().proposal);

  TEST_ASSERT_TRUE(b.round.propose(b.now, Game::Lamb));  // a supper begins instead
  b.tell(PartyPhase::Supper, 4000);
  TEST_ASSERT_EQUAL_UINT8(0, b.mine().proposal);
  TEST_ASSERT_FALSE(b.round.propose(b.now, Game::Lamb));
  b.tell(PartyPhase::Gather, 0);
  TEST_ASSERT_TRUE(b.round.propose(b.now, Game::Lamb));  // a round has been without me
  ++b.leaf.round;
  b.tell(PartyPhase::Gather, 0);
  TEST_ASSERT_EQUAL_UINT8(0, b.mine().proposal);
}

void test_who_may_ask_for_what() {
  RoundBench b;
  TEST_ASSERT_FALSE(b.round.mayPropose());  // no leaf
  TEST_ASSERT_EQUAL_UINT8(0, b.round.commonGames());
  b.party.setLeaf(b.now);
  TEST_ASSERT_TRUE(b.round.rulesMatch());  // at once, though it has said nothing yet
  b.keep({});
  TEST_ASSERT_FALSE(b.round.mayPropose());  // nobody to play with
  TEST_ASSERT_FALSE(b.round.propose(b.now, Game::Drip));
  b.here[kFern] = b.here[kPip] = true;
  b.cards[kPip].games = uint8_t(kAllGames & ~(1u << int(Game::Echo)));  // a Pebbling
  b.go(200);
  TEST_ASSERT_TRUE(b.round.mayPropose());
  TEST_ASSERT_EQUAL_UINT8(kAllGames & ~(1u << int(Game::Echo)), b.round.commonGames());
  TEST_ASSERT_FALSE(b.round.propose(b.now, Game::Echo));
  for (uint8_t noGame : {int(kGameCount), 33}) TEST_ASSERT_FALSE(b.round.propose(b.now, Game(noGame)));
  TEST_ASSERT_EQUAL_UINT8(0, b.mine().proposal);
  TEST_ASSERT_TRUE(b.round.rulesMatch());
  b.revs[kPip] = kRev + 1;
  b.go(200);
  TEST_ASSERT_FALSE(b.round.rulesMatch());
  TEST_ASSERT_FALSE(b.round.mayPropose());
  TEST_ASSERT_FALSE(b.round.propose(b.now, Game::Drip));
  b.goesHome(kPip);
  b.go(20);
  TEST_ASSERT_TRUE(b.round.rulesMatch());
  TEST_ASSERT_TRUE(b.round.propose(b.now, Game::Echo));
}

void test_a_guest_sees_that_the_games_need_an_update() {
  RoundBench b;
  b.sit({kFern, kMe, kPip}, 7);
  TEST_ASSERT_TRUE(b.round.rulesMatch());
  b.leaf.seats[2].card.games = 0;  // the host heard other rules from PIP
  b.go(100);
  TEST_ASSERT_FALSE(b.round.rulesMatch());
  TEST_ASSERT_FALSE(b.round.mayPropose());
  b.leaf.seats[2].card.games = kAllGames;
  b.leaf.gamesRev = kRev + 1;
  b.go(100);
  TEST_ASSERT_FALSE(b.round.rulesMatch());
  TEST_ASSERT_EQUAL_UINT8(0, b.round.commonGames());
}

// --- a Play! of a guest, as its host sees it

void test_two_friends_ask_at_once_and_one_is_taken() {
  RoundBench b;
  b.keep({kFern, kPip});
  b.proposes(kPip, Game::Lamb);
  b.proposes(kFern, Game::Lift);
  b.go(10);
  b.expectPhase(PartyPhase::Offer);
  TEST_ASSERT_TRUE(b.party.table().game == Game::Lift);
  TEST_ASSERT_EQUAL_UINT8(1, b.party.table().proposer);
  TEST_ASSERT_TRUE(b.round.asked());
  b.says(kFern, RoundState::Watch);
  b.says(kPip, RoundState::Watch);
  TEST_ASSERT_TRUE(b.round.answer(false));
  b.go(20);
  b.expectPhase(PartyPhase::Gather);
  TEST_ASSERT_EQUAL_UINT8(1, b.party.table().round);  // one press, one offer
}

// The frame that takes the Play! back is lost: it goes on saying the old number.
void test_an_old_play_opens_nothing() {
  RoundBench b;
  b.keep({kFern, kPip});
  b.proposes(kPip, Game::Lamb);
  b.go(10);
  b.says(kFern, RoundState::Watch);
  TEST_ASSERT_TRUE(b.round.answer(false));
  b.go(kOfferMs + 1000);
  b.expectPhase(PartyPhase::Gather);
  TEST_ASSERT_EQUAL_UINT8(1, b.party.table().round);
  b.lives[kPip].round = 1;  // a new press
  b.go(200);
  b.expectPhase(PartyPhase::Offer);
  TEST_ASSERT_EQUAL_UINT8(2, b.party.table().round);
}

void test_which_play_a_host_does_not_take_up() {
  RoundBench b;
  b.cards[kPip].games = uint8_t(1u << int(Game::Drip));
  b.keep({kFern, kPip});
  b.proposes(kFern, Game::Lamb);  // PIP cannot play that
  b.go(200);
  b.expectPhase(PartyPhase::Gather);
  b.says(kFern, RoundState::Playing);  // it is in a game already
  b.lives[kFern].proposal = uint8_t(Game::Drip) + 1;
  b.go(200);
  b.expectPhase(PartyPhase::Gather);
  b.says(kFern, RoundState::Done, 3);  // it pressed Again, but the results are over by now
  b.lives[kFern].proposal = uint8_t(Game::Drip) + 1;
  b.go(200);
  b.expectPhase(PartyPhase::Gather);
  TEST_ASSERT_TRUE(b.party.setPhase(b.now, PartyPhase::Supper, 4000));
  b.proposes(kFern, Game::Drip);
  b.go(200);
  b.expectPhase(PartyPhase::Supper);
  b.here[kFern] = false;
  b.go(3000);
  TEST_ASSERT_TRUE(b.at(1).state == SeatState::Away);  // it cannot even see its own game coming
  TEST_ASSERT_TRUE(b.party.setPhase(b.now, PartyPhase::Gather, 0));
  b.go(200);
  b.expectPhase(PartyPhase::Gather);
}

// --- the answers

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

// What I say is on the way at once. It does not wait for the beacon, which comes 200 ms after the last frame.
void test_every_key_is_told_at_once() {
  RoundBench b;
  b.sit({kFern, kMe, kPip}, 7);
  for (int i = 0; i < 6; ++i) {
    b.go(30);
    b.round.choosing(true);
    b.go(kSendGapMs + 10);
    TEST_ASSERT_TRUE(b.seat.live.choosing());
    b.go(30);
    TEST_ASSERT_TRUE(b.round.propose(b.now, Game::Lamb));
    b.go(kSendGapMs + 10);
    TEST_ASSERT_EQUAL_UINT8(int(Game::Lamb) + 1, b.seat.live.proposal);
    b.go(30);
    ++b.leaf.round;
    b.tell(PartyPhase::Offer, kOfferMs);  // of another game
    b.go(kSendGapMs + 10);
    TEST_ASSERT_EQUAL_UINT8(0, b.seat.live.proposal);
    b.go(30);
    TEST_ASSERT_TRUE(b.round.answer(false));
    b.go(kSendGapMs + 10);
    TEST_ASSERT_TRUE(b.seat.live.roundState() == RoundState::Watch);
    b.tell(PartyPhase::Gather, 0);
  }
  const uint32_t sent = b.sent;
  for (int i = 0; i < 100; ++i) {  // a screen may say it in each loop
    b.go(10);
    b.round.choosing(false);
  }
  TEST_ASSERT_LESS_OR_EQUAL_UINT32(1000 / kSendMs + 1, b.sent - sent);
}

}  // namespace

void run_round_offer_tests() {
  UnitySetTestFile(__FILE__);
  RUN_TEST(test_a_play_of_mine_becomes_an_offer_and_i_am_in);
  RUN_TEST(test_a_guest_asks_its_host);
  RUN_TEST(test_an_offer_of_somebody_else_is_no_yes_of_mine);
  RUN_TEST(test_a_play_that_nobody_takes_up_is_forgotten);
  RUN_TEST(test_every_key_is_told_at_once);
  RUN_TEST(test_who_may_ask_for_what);
  RUN_TEST(test_a_guest_sees_that_the_games_need_an_update);
  RUN_TEST(test_two_friends_ask_at_once_and_one_is_taken);
  RUN_TEST(test_an_old_play_opens_nothing);
  RUN_TEST(test_which_play_a_host_does_not_take_up);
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
