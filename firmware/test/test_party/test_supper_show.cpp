// Feature 7: what a supper looks like to the player: words, keys, who is served next, the bar and the card.
#include "../pet_test_helpers.h"
#include "party_suites.h"
#include "theatre.h"

namespace {

using namespace pet;
using namespace bench;
using T = PartyText;

// Mostly I host on seat 0; FERN sits on 1, PIP on 2, OLGA on 3.
void test_every_course_has_its_words_and_keys() {
  Theatre t;
  t.begin({kFern, kPip});
  TEST_ASSERT_TRUE(t.show.on());
  t.expectPage(T::Hello, T::KeyWave, kNoText, T::KeyGlow);
  TEST_ASSERT_EQUAL_UINT8(3, t.show.page(t.party, t.supper).n);
  t.reach(Course::Bring);
  t.expectPage(T::Bring, T::KeyCracker, T::KeyDrop, T::KeyBerry);
  t.liveOf(kFern).setBrought(Dish::Cracker);
  t.liveOf(kPip).setBrought(Dish::Raindrop);
  TEST_ASSERT_TRUE(t.supper.bring(t.now, Dish::Berry));
  t.expectPage(T::Bring, T::KeyWave, kNoText, T::KeyGlow);  // it has picked
  t.reach(Course::Look);
  t.expectPage(T::LookThree, T::KeyWave, kNoText, T::KeyGlow);
  t.reach(Course::Serve);
  t.expectPage(T::Serve, T::KeyLeft, T::KeyServe, T::KeyRight);
  t.reach(Course::Thanks);
  t.expectPage(T::Thanks, T::KeySplash, T::KeyGlow, T::KeyHop);
  TEST_ASSERT_TRUE(t.supper.thank(t.now, ThankYou::Hop));
  t.expectPage(T::Thanks, T::KeyWave, kNoText, T::KeyGlow);
  t.reach(Course::Finale);
  t.expectPage(T::Finale, kNoText, kNoText, kNoText);
  t.reach(Course::Card);
  t.expectPage(T::CardTitle, kNoText, T::KeyOk, kNoText);
  TEST_ASSERT_TRUE(t.cardShown());
  t.show.closeCard();
  t.go(10);
  TEST_ASSERT_FALSE(t.show.on());
}

void test_the_leaf_shows_how_many_kinds_were_brought() {
  for (int kinds = 1; kinds <= 2; ++kinds) {
    Theatre t;
    t.begin({kFern});
    t.reach(Course::Bring);
    t.liveOf(kFern).setBrought(Dish::Berry);
    t.supper.bring(t.now, kinds == 1 ? Dish::Berry : Dish::Cracker);
    t.reach(Course::Look);
    t.expectPage(kinds == 1 ? T::LookAlike : T::LookTwo, T::KeyWave, kNoText, T::KeyGlow);
  }
}

void test_with_one_friend_there_is_nobody_to_choose() {
  Theatre t;
  t.begin({kFern});
  t.reach(Course::Serve);
  t.expectPage(T::Serve, kNoText, T::KeyServe, kNoText);
  TEST_ASSERT_EQUAL_UINT8(1, t.show.picked());
}

void test_whoever_came_too_late_watches() {
  Theatre t;
  TableFrame fern = tableOf({kFern, kMe});
  fern.phase = PartyPhase::Supper;
  fern.supper = 1;
  fern.course = Course::Serve;
  fern.left10ms = 500;
  t.visit(fern);
  t.go(10);
  t.expectPage(T::Serve, T::KeyWave, kNoText, T::KeyGlow);
  TEST_ASSERT_EQUAL_UINT8(kNoSeat, t.show.picked());
  t.fernSays(Course::Thanks, 5000);
  t.go(10);
  t.expectPage(T::Thanks, T::KeyWave, kNoText, T::KeyGlow);
}

// FERN and I eat, and PIP only watches. The host gives Serve the time of two pets, and I can serve one.
void test_whoever_watches_is_nobody_to_serve_and_takes_no_time() {
  Theatre t;
  t.watches[kPip] = true;
  t.begin({kFern, kPip});
  t.reach(Course::Serve);
  TEST_ASSERT_EQUAL_UINT8(3, t.show.page(t.party, t.supper).n);
  TEST_ASSERT_UINT16_WITHIN(5, 1000, t.show.timeLeft(t.now, t.party));
  t.expectPage(T::Serve, kNoText, T::KeyServe, kNoText);
  TEST_ASSERT_EQUAL_UINT8(1, t.show.picked());
}

void test_the_choice_goes_round_the_table() {
  Theatre t;
  t.begin({kFern, kPip, kOlga});
  t.reach(Course::Serve);
  TEST_ASSERT_EQUAL_UINT8(1, t.show.picked());
  t.show.pick(t.party, t.supper, 1);
  TEST_ASSERT_EQUAL_UINT8(2, t.show.picked());
  t.show.pick(t.party, t.supper, 1);
  t.show.pick(t.party, t.supper, 1);  // past my own seat
  TEST_ASSERT_EQUAL_UINT8(1, t.show.picked());
  t.show.pick(t.party, t.supper, -1);
  TEST_ASSERT_EQUAL_UINT8(3, t.show.picked());
}

void test_after_a_serve_the_choice_jumps_to_a_hungry_friend() {
  Theatre t;
  t.begin({kFern, kPip, kOlga});
  t.reach(Course::Serve);
  t.serves(kFern, 2, Dish::Cracker);
  TEST_ASSERT_TRUE(t.supper.serve(t.now, t.show.picked()));
  t.go(10);
  TEST_ASSERT_EQUAL_UINT8(3, t.show.picked());  // 1 has just been served by me, 2 by FERN
}

void test_the_choice_leaves_a_friend_that_goes() {
  Theatre t;
  t.begin({kFern, kPip});
  t.reach(Course::Serve);
  t.friends[kFern].want = SeatWant::Leave;
  t.guest(kFern, SeatWant::Leave);
  t.go(10);
  TEST_ASSERT_EQUAL_UINT8(2, t.show.picked());
}

void test_the_bar_runs_down_with_the_course() {
  Theatre t;
  t.begin({kFern});
  TEST_ASSERT_UINT16_WITHIN(5, 1000, t.show.timeLeft(t.now, t.party));
  t.go(2000);
  TEST_ASSERT_UINT16_WITHIN(10, 500, t.show.timeLeft(t.now, t.party));
  Theatre quiet;
  quiet.invite({kFern});
  TEST_ASSERT_EQUAL_UINT16(0xFFFF, quiet.show.timeLeft(quiet.now, quiet.party));
}

// The card shows a portrait of everybody at the table, also of a friend in the mist, and its title counts them.
void test_the_title_of_the_card_counts_its_portraits() {
  Theatre t;
  TableFrame fern = supperOf(tableOf({kFern, kMe, kPip}), Course::Card);
  fern.seats[2].state = SeatState::Away;
  t.visit(fern);
  t.go(10);
  TEST_ASSERT_EQUAL_UINT8(2, t.party.hereCount());
  t.expectPage(T::CardTitle, kNoText, T::KeyOk, kNoText);
  TEST_ASSERT_EQUAL_UINT8(3, t.show.page(t.party, t.supper).n);
  t.fern.seats[2] = {};
  t.fernSays(Course::Card, 5000);
  t.go(10);
  TEST_ASSERT_EQUAL_UINT8(2, t.show.page(t.party, t.supper).n);
}

// FERN is lost after her 24th second. The supper ends early, and it counts.
void test_the_card_of_a_pet_that_is_left_alone() {
  Theatre t;
  t.begin({kFern});
  t.go(24000);
  t.friends[kFern].want = SeatWant::Knock;
  t.reach(PartyPhase::Gather);
  TEST_ASSERT_TRUE(t.cardShown());
  t.expectPage(T::CardAlone, kNoText, T::KeyOk, kNoText);
}

void test_the_leaf_is_back_after_the_card() {
  Theatre t;
  t.begin({kFern});
  t.reach(Course::Card);
  t.go(kCardMs + 100);
  TEST_ASSERT_FALSE(t.show.on() || t.cardShown());
  TEST_ASSERT_EQUAL_UINT16(0xFFFF, t.show.timeLeft(t.now, t.party));
}

}  // namespace

void run_supper_show_tests() {
  UnitySetTestFile(__FILE__);
  RUN_TEST(test_every_course_has_its_words_and_keys);
  RUN_TEST(test_the_leaf_shows_how_many_kinds_were_brought);
  RUN_TEST(test_with_one_friend_there_is_nobody_to_choose);
  RUN_TEST(test_whoever_came_too_late_watches);
  RUN_TEST(test_whoever_watches_is_nobody_to_serve_and_takes_no_time);
  RUN_TEST(test_the_choice_goes_round_the_table);
  RUN_TEST(test_after_a_serve_the_choice_jumps_to_a_hungry_friend);
  RUN_TEST(test_the_choice_leaves_a_friend_that_goes);
  RUN_TEST(test_the_bar_runs_down_with_the_course);
  RUN_TEST(test_the_title_of_the_card_counts_its_portraits);
  RUN_TEST(test_the_card_of_a_pet_that_is_left_alone);
  RUN_TEST(test_the_leaf_is_back_after_the_card);
}
