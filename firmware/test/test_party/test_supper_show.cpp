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
  t.visit(supperOf(tableOf({kFern, kMe, kPip}), Course::Serve));
  t.go(10);
  t.expectPage(T::NextIsYours, T::KeyWave, kNoText, T::KeyGlow);  // nothing that it cannot do
  TEST_ASSERT_EQUAL_UINT8(kNoSeat, t.show.picked());
  t.show.pick(t.party, t.supper, 1);
  TEST_ASSERT_EQUAL_UINT8(kNoSeat, t.show.picked());
  t.fernSays(Course::Thanks, 5000);
  t.go(10);
  t.expectPage(T::NextIsYours, T::KeyWave, kNoText, T::KeyGlow);
}

// I ate supper 2, and a new host that is behind begins with number 1 again.
void test_whoever_does_not_eat_brings_nothing() {
  Theatre t;
  TableFrame fern = supperOf(tableOf({kFern, kMe, kPip}), Course::Hello);
  fern.supper = 2;
  t.visit(fern);
  t.fern.supper = 1;
  t.fernSays(Course::Bring, 9000);
  t.go(10);
  TEST_ASSERT_FALSE(t.supper.eating());
  t.expectPage(T::Bring, T::KeyWave, kNoText, T::KeyGlow);
}

// FERN lost my seat, and I knock again.
void test_without_a_seat_no_supper_is_shown() {
  Theatre t;
  t.visit(supperOf(tableOf({kFern, kMe, kPip}), Course::Look));
  t.fernSays(Course::Serve, 12000);
  t.go(10);
  TEST_ASSERT_TRUE(t.show.on() && t.show.picked() != kNoSeat);
  t.fern.seats[1] = {};
  t.fernSays(Course::Serve, 11000);
  t.go(10);
  TEST_ASSERT_TRUE(t.party.state() == PartyState::Rejoining);
  TEST_ASSERT_FALSE(t.show.on());
  TEST_ASSERT_EQUAL_UINT8(kNoSeat, t.show.picked());
  t.expectPage(kNoText, kNoText, kNoText, kNoText);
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

// PIP on seat 1 and OLGA on 3 are both hungry, and I sit between them.
void test_the_first_choice_is_the_friend_after_me() {
  Theatre t;
  t.visit(supperOf(tableOf({kFern, kPip, kMe, kOlga}), Course::Look));
  t.fernSays(Course::Serve, 12000);
  t.go(10);
  TEST_ASSERT_EQUAL_UINT8(3, t.show.picked());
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

// I serve PIP, then nobody, then all the others.
void test_the_choice_stays_until_i_serve() {
  Theatre t;
  t.begin({kFern, kPip, kOlga});
  t.reach(Course::Serve);
  t.show.pick(t.party, t.supper, 1);
  const auto serveNow = [&t](uint8_t seat, uint8_t next) {
    TEST_ASSERT_EQUAL_UINT8(seat, t.show.picked());
    TEST_ASSERT_TRUE(t.supper.serve(t.now, seat));
    t.go(10);
    TEST_ASSERT_EQUAL_UINT8(next, t.show.picked());
    t.go(kServeGapMs);
  };
  serveNow(2, 3);  // the next one from there
  t.show.pick(t.party, t.supper, -1);
  t.go(10);
  TEST_ASSERT_EQUAL_UINT8(2, t.show.picked());  // PIP can have more
  serveNow(2, 3);
  serveNow(3, 1);
  serveNow(1, 1);  // now everybody has something
  serveNow(1, 1);
  t.reach(Course::Thanks);
  TEST_ASSERT_EQUAL_UINT8(kNoSeat, t.show.picked());
}

void test_nobody_can_choose_a_friend_in_the_mist() {
  Theatre t;
  t.begin({kFern, kPip});
  t.reach(Course::Serve);
  t.serves(kPip, 1, Dish::Berry);
  t.serves(kFern, 2, Dish::Berry);
  t.friends[kFern].want = SeatWant::Knock;  // says nothing
  t.go(2600);
  TEST_ASSERT_TRUE(t.at(1).state == SeatState::Away);
  t.expectPage(T::Serve, kNoText, T::KeyServe, kNoText);
  TEST_ASSERT_EQUAL_UINT8(2, t.show.picked());
  t.friends[kPip].want = SeatWant::Knock;
  t.go(2600);
  t.expectPage(T::Serve, T::KeyWave, kNoText, T::KeyGlow);
  TEST_ASSERT_EQUAL_UINT8(kNoSeat, t.show.picked());
  t.friends[kPip].want = SeatWant::Sit;
  t.go(200);
  TEST_ASSERT_EQUAL_UINT8(2, t.show.picked());  // also when he has got something already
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

// Serve would feed somebody else now, and no press of mine has done that.
void test_a_choice_that_jumps_is_something_new() {
  Theatre t;
  t.begin({kFern, kPip, kOlga});
  t.reach(Course::Serve);
  const uint32_t before = t.show.page(t.party, t.supper).about;
  t.show.pick(t.party, t.supper, 1);
  t.go(10);
  TEST_ASSERT_EQUAL_UINT8(2, t.show.picked());
  TEST_ASSERT_EQUAL_UINT32(before, t.show.page(t.party, t.supper).about);
  TEST_ASSERT_TRUE(t.supper.serve(t.now, 2));  // then it goes on to the next hungry one
  t.go(10);
  TEST_ASSERT_EQUAL_UINT32(before, t.show.page(t.party, t.supper).about);
  const uint8_t next = t.show.picked();
  t.friends[next == 1 ? kFern : kOlga].want = SeatWant::Leave;
  t.guest(next == 1 ? kFern : kOlga, SeatWant::Leave);
  t.go(10);
  TEST_ASSERT_TRUE(t.show.picked() != next);
  TEST_ASSERT_TRUE(before != t.show.page(t.party, t.supper).about);
}

void test_the_choice_leaves_a_friend_that_goes_when_all_are_served() {
  Theatre t;
  t.begin({kFern, kPip, kOlga});
  t.reach(Course::Serve);
  t.serves(kPip, 1, Dish::Berry);
  t.serves(kFern, 2, Dish::Berry);
  t.serves(kFern, 3, Dish::Berry);
  TEST_ASSERT_EQUAL_UINT8(1, t.show.picked());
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

void test_who_comes_in_the_middle_of_a_course_sees_that() {
  Theatre t;
  TableFrame fern = supperOf(tableOf({kFern, kMe}), Course::Thanks);
  fern.left10ms = 500;  // of 10 s
  t.visit(fern);
  t.go(10);
  TEST_ASSERT_UINT16_WITHIN(5, 500, t.show.timeLeft(t.now, t.party));
  Theatre serve;
  TableFrame three = supperOf(tableOf({kFern, kMe, kPip, kOlga}), Course::Serve);
  three.left10ms = 1200;  // of 18 s, the time of the three that eat
  serve.visit(three);
  serve.go(10);
  TEST_ASSERT_UINT16_WITHIN(5, 667, serve.show.timeLeft(serve.now, serve.party));
}

// The host says when a course ends, and it may give more time than I know of. So may PIP, who takes the table over.
void test_the_bar_goes_by_the_word_of_the_host() {
  Theatre t;
  t.visit(supperOf(tableOf({kFern, kMe, kPip}), Course::Look));
  t.fernSays(Course::Thanks, 20000);
  t.go(10);
  TEST_ASSERT_UINT16_WITHIN(5, 1000, t.show.timeLeft(t.now, t.party));
  t.fernSays(Course::Thanks, 10000);
  t.go(10);
  TEST_ASSERT_UINT16_WITHIN(5, 500, t.show.timeLeft(t.now, t.party));
  t.visiting = false;
  t.hear(kFern, goodbye(t.fern));
  TableFrame pip = t.fern;
  pip.seats[0] = {};
  pip.head.from = nonceOf(kPip);
  pip.hostSeat = 2;
  ++pip.epoch;
  pip.left10ms = left10(30000);
  t.hear(kPip, pip);
  t.go(10);
  TEST_ASSERT_EQUAL_UINT16(1000, t.show.timeLeft(t.now, t.party));  // never more than full
  pip.left10ms = left10(kNoEndMs);
  t.hear(kPip, pip);
  t.go(10);
  TEST_ASSERT_EQUAL_UINT16(0xFFFF, t.show.timeLeft(t.now, t.party));
}

// The card shows a portrait of everybody at the table, also of a friend in the mist, and its title counts them. The
// supper is for those who are here.
void test_the_title_of_the_card_counts_its_portraits() {
  Theatre t;
  TableFrame fern = supperOf(tableOf({kFern, kMe, kPip}), Course::Hello);
  fern.seats[2].state = SeatState::Away;
  t.visit(fern);
  t.go(10);
  t.expectPage(T::Hello, T::KeyWave, kNoText, T::KeyGlow);
  TEST_ASSERT_EQUAL_UINT8(2, t.show.page(t.party, t.supper).n);
  t.fernSays(Course::Card, 6000);
  t.go(10);
  t.expectPage(T::CardTitle, kNoText, T::KeyOk, kNoText);
  TEST_ASSERT_EQUAL_UINT8(3, t.show.page(t.party, t.supper).n);
  t.fern.seats[2] = {};
  t.fernSays(Course::Card, 5000);
  t.go(10);
  TEST_ASSERT_EQUAL_UINT8(2, t.show.page(t.party, t.supper).n);
}

// FERN has lost my seat, and I knock again. My own portrait is on the card all the same.
void test_the_title_of_the_card_counts_my_pet_without_a_seat() {
  for (const bool pip : {false, true}) {
    Theatre t;
    t.visit(supperOf(pip ? tableOf({kFern, kMe, kPip}) : tableOf({kFern, kMe}), Course::Finale));
    t.fern.seats[1] = {};
    t.fernSays(Course::Card, 6000);
    t.go(10);
    TEST_ASSERT_TRUE(t.party.state() == PartyState::Rejoining);
    t.expectPage(T::CardTitle, kNoText, T::KeyOk, kNoText);
    TEST_ASSERT_EQUAL_UINT8(pip ? 3 : 2, t.show.page(t.party, t.supper).n);
  }
}

void expectCardLine(const Theatre& t, CardLine line, const SupperPay& pay, bool hungry) {
  TEST_ASSERT_EQUAL_INT(int(line), int(t.show.cardLine(t.now, t.supper, pay, hungry)));
}

void test_a_hungry_pet_first_reads_what_it_got() {
  Theatre t;
  const SupperPay paid = {true, false, {8, 3}};
  t.begin({kFern});
  expectCardLine(t, CardLine::NotYet, paid, true);  // no card is up
  t.reach(Course::Card);
  t.go(2990);
  expectCardLine(t, CardLine::Gain, paid, true);
  t.go(10);
  expectCardLine(t, CardLine::StillHungry, paid, true);
  expectCardLine(t, CardLine::Gain, paid, false);
  t.show.closeCard();
  t.go(10);
  TEST_ASSERT_TRUE(t.supper.cardUp());
  expectCardLine(t, CardLine::NotYet, paid, true);
}

// I ate supper 2. A host that heard nothing meanwhile shows the card of supper 1, just when mine counts.
void test_the_card_of_another_supper_does_not_name_my_gain() {
  Theatre t;
  TableFrame fern = supperOf(tableOf({kFern, kMe, kPip}), Course::Look);
  fern.supper = 2;
  t.visit(fern);
  t.go(21000);
  t.fern.supper = 1;
  t.fernSays(Course::Card, 6000);
  t.go(10);
  TEST_ASSERT_TRUE(t.supper.takeSettlement());
  TEST_ASSERT_TRUE(t.cardShown());
  expectCardLine(t, CardLine::NextIsYours, {true, false, {8, 3}}, false);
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

void test_ok_closes_the_card_of_one_supper() {
  Theatre t;
  t.begin({kFern});
  t.reach(Course::Card);
  t.show.closeCard();
  t.go(10);
  TEST_ASSERT_TRUE(t.in(Course::Card));
  TEST_ASSERT_FALSE(t.show.on());
  t.expectPage(kNoText, kNoText, kNoText, kNoText);
  TEST_ASSERT_EQUAL_UINT16(0xFFFF, t.show.timeLeft(t.now, t.party));
  t.reach(PartyPhase::Gather);
  TEST_ASSERT_TRUE(t.supper.start(t.now));
  t.go(10);
  t.reach(Course::Card);
  TEST_ASSERT_TRUE(t.cardShown());
}

// While the scene is closed nobody steps the supper. After 30 days its time stamps look like the future.
void test_the_next_visit_does_not_begin_with_the_last_card() {
  for (uint32_t days : {0, 30}) {
    Theatre t;
    t.begin({kFern});
    t.go(24000);
    t.party.leave(t.now);
    t.go(10);
    TEST_ASSERT_TRUE(t.supper.takeSettlement());
    t.friends[kFern].want = SeatWant::Leave;
    t.run(2000);
    TEST_ASSERT_TRUE(t.party.state() == PartyState::Off);
    t.now += days * 86400000u;
    t.show = SupperShow();
    PartyIdentity again = Bench::identity();
    ++again.seed;  // each visit draws its own numbers, also that of its leaf
    t.party.open(t.now, again, cardOf(kMe));
    t.go(10);
    t.party.setLeaf(t.now);
    t.go(10);
    TEST_ASSERT_TRUE(t.party.hosting());
    TEST_ASSERT_FALSE(t.show.on());
  }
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
  RUN_TEST(test_whoever_does_not_eat_brings_nothing);
  RUN_TEST(test_without_a_seat_no_supper_is_shown);
  RUN_TEST(test_whoever_watches_is_nobody_to_serve_and_takes_no_time);
  RUN_TEST(test_the_first_choice_is_the_friend_after_me);
  RUN_TEST(test_the_choice_goes_round_the_table);
  RUN_TEST(test_after_a_serve_the_choice_jumps_to_a_hungry_friend);
  RUN_TEST(test_the_choice_stays_until_i_serve);
  RUN_TEST(test_nobody_can_choose_a_friend_in_the_mist);
  RUN_TEST(test_the_choice_leaves_a_friend_that_goes);
  RUN_TEST(test_a_choice_that_jumps_is_something_new);
  RUN_TEST(test_the_choice_leaves_a_friend_that_goes_when_all_are_served);
  RUN_TEST(test_the_bar_runs_down_with_the_course);
  RUN_TEST(test_who_comes_in_the_middle_of_a_course_sees_that);
  RUN_TEST(test_the_bar_goes_by_the_word_of_the_host);
  RUN_TEST(test_the_title_of_the_card_counts_its_portraits);
  RUN_TEST(test_the_title_of_the_card_counts_my_pet_without_a_seat);
  RUN_TEST(test_a_hungry_pet_first_reads_what_it_got);
  RUN_TEST(test_the_card_of_another_supper_does_not_name_my_gain);
  RUN_TEST(test_the_card_of_a_pet_that_is_left_alone);
  RUN_TEST(test_ok_closes_the_card_of_one_supper);
  RUN_TEST(test_the_next_visit_does_not_begin_with_the_last_card);
  RUN_TEST(test_the_leaf_is_back_after_the_card);
}
