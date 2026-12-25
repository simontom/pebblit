// Feature 7: the courses of the leaf supper on the board of the host: how long each takes, who starts it, who eats.
#include <unity.h>

#include "party_suites.h"
#include "supper_bench.h"

namespace {

using namespace bench;

void expectTime(Course course, uint8_t pets, uint32_t minMs, uint32_t maxMs) {
  const CourseTime time = courseTime(course, pets);
  TEST_ASSERT_EQUAL_UINT32(minMs, time.minMs);
  TEST_ASSERT_EQUAL_UINT32(maxMs, time.maxMs);
}

void test_the_time_of_each_course() {
  for (uint8_t pets = 2; pets <= 4; ++pets) {
    expectTime(Course::Hello, pets, 4000, 4000);
    expectTime(Course::Bring, pets, 6000, 12000);
    expectTime(Course::Look, pets, 2500, 2500);
    expectTime(Course::Thanks, pets, 4000, 10000);
    expectTime(Course::Finale, pets, 8000, 8000);
    expectTime(Course::Card, pets, 6000, 6000);
  }
  expectTime(Course::Serve, 1, 6000, 12000);  // one has just left
  expectTime(Course::Serve, 2, 6000, 12000);
  expectTime(Course::Serve, 3, 10000, 18000);
  expectTime(Course::Serve, 4, 14000, 24000);
}

void test_nobody_starts_a_supper_alone() {
  Dinner d;
  TEST_ASSERT_FALSE(d.supper.start(d.now));
  d.host();
  TEST_ASSERT_FALSE(d.supper.start(d.now));
}

void test_a_guest_starts_no_supper() {
  Dinner d;
  d.visit(tableOf({kFern, kMe}));
  TEST_ASSERT_FALSE(d.supper.start(d.now));
}

void test_a_host_with_a_friend_starts_a_supper() {
  Dinner d;
  d.invite({kFern});
  TEST_ASSERT_TRUE(d.supper.start(d.now));
  TEST_ASSERT_TRUE(d.in(Course::Hello));
  TEST_ASSERT_EQUAL_UINT8(1, d.party.table().supper);
  d.go(1000);
  TEST_ASSERT_FALSE(d.supper.start(d.now));  // it runs
  TEST_ASSERT_EQUAL_UINT8(1, d.party.table().supper);
  d.party.setPhase(d.now, PartyPhase::Playing, 90000);
  TEST_ASSERT_FALSE(d.supper.start(d.now));  // never during a game
}

// One supper of `pets` pets from Hello to Gather, course by course.
struct Lengths {
  uint32_t bring, serve, thanks;
};
template <class Act>
void expectSupper(uint8_t pets, const Lengths& expected, Act act) {
  Dinner d;
  if (pets == 2) d.invite({kFern});
  else if (pets == 3) d.invite({kFern, kPip});
  else d.invite({kFern, kPip, kOlga});
  TEST_ASSERT_TRUE(d.supper.start(d.now));
  TEST_ASSERT_EQUAL_UINT32(4000, d.lasts(Course::Hello));
  act(d);
  TEST_ASSERT_EQUAL_UINT32(expected.bring, d.lasts(Course::Bring));
  TEST_ASSERT_EQUAL_UINT32(2500, d.lasts(Course::Look));
  act(d);
  TEST_ASSERT_EQUAL_UINT32(expected.serve, d.lasts(Course::Serve));
  act(d);
  TEST_ASSERT_EQUAL_UINT32(expected.thanks, d.lasts(Course::Thanks));
  TEST_ASSERT_EQUAL_UINT32(8000, d.lasts(Course::Finale));
  TEST_ASSERT_EQUAL_UINT32(6000, d.lasts(Course::Card));
  TEST_ASSERT_TRUE(d.party.table().phase == PartyPhase::Gather);
  TEST_ASSERT_EQUAL_UINT8(1, d.party.table().supper);
}

void iAct(Dinner& d) {
  d.supper.bring(d.now, Dish::Cracker);
  d.supper.serve(d.now, 1);
  d.supper.thank(d.now, ThankYou::Hop);
}

// The friends never do anything, not even by themselves: the longest time is the limit.
void test_a_table_that_does_nothing_gets_the_longest_time() {
  for (uint8_t pets = 2; pets <= 4; ++pets) {
    expectSupper(pets, {12000, 12000u + 6000u * (pets - 2u), 10000}, iAct);
  }
}

void test_when_everybody_has_acted_a_course_is_over() {
  for (uint8_t pets = 2; pets <= 4; ++pets) {
    expectSupper(pets, {6000, 6000u + 4000u * (pets - 2u), 4000}, [](Dinner& d) {
      iAct(d);
      d.allAct();
    });
  }
}

// All friends have acted, and I press nothing: after 7 s my pet does it by itself.
void test_my_pet_acts_by_itself() {
  for (uint8_t pets = 2; pets <= 4; ++pets) {
    const uint32_t serve = std::max(7000u, 6000u + 4000u * (pets - 2u));
    expectSupper(pets, {7000, serve, 7000}, [](Dinner& d) { d.allAct(); });
  }
}

// --- who eats

void test_who_sits_down_before_serve_eats_along() {
  for (Course course : {Course::Hello, Course::Bring, Course::Look, Course::Serve, Course::Thanks, Course::Finale,
                        Course::Card}) {
    const bool inTime = course < Course::Serve;
    Dinner d;
    d.visit(supperOf(tableOf({kFern, kMe, kPip}), course));
    TEST_ASSERT_EQUAL(inTime, d.supper.eating());
    TEST_ASSERT_EQUAL(inTime, d.supper.eats(1));
    TEST_ASSERT_TRUE(d.supper.eats(0));
    TEST_ASSERT_FALSE(d.supper.eats(3));
    TEST_ASSERT_FALSE(d.supper.eats(kNoSeat));
    TEST_ASSERT_EQUAL_UINT8(inTime ? 1 : 0, d.party.live().supper);
    if (course == Course::Look) TEST_ASSERT_TRUE(d.party.live().brought() == Dish::Cracker);  // comes with something
    d.fernSays(Course::Serve, 18000);
    TEST_ASSERT_EQUAL(inTime, d.supper.serve(d.now, 0));

    d.fern.supper = 2;  // the next one is for everybody
    d.fernSays(Course::Hello, 4000);
    TEST_ASSERT_TRUE(d.supper.eating());
    TEST_ASSERT_EQUAL_UINT8(2, d.party.live().supper);
    TEST_ASSERT_EQUAL_HEX8(0, d.party.live().servedMask);
    TEST_ASSERT_TRUE(d.party.live().brought() == Dish::None);
    TEST_ASSERT_TRUE(d.party.live().thanks() == ThankYou::None);
    TEST_ASSERT_FALSE(d.supper.eats(0));  // she says it with her next frame
  }
}

// PIP brought a berry to supper 1. He is in the mist when supper 2 begins, and his seat still says so.
void test_the_dish_of_the_last_supper_is_no_dish_of_this_one() {
  Dinner d;
  TableFrame t = supperOf(tableOf({kFern, kMe, kPip}), Course::Bring);
  t.supper = t.seats[0].live.supper = 2;
  t.seats[2].live.setBrought(Dish::Berry);
  t.seats[2].state = SeatState::Away;
  d.visit(t);
  TEST_ASSERT_TRUE(d.supper.broughtBy(0) == Dish::Cracker);
  TEST_ASSERT_TRUE(d.supper.broughtBy(1) == Dish::None);
  TEST_ASSERT_TRUE(d.supper.bring(d.now, Dish::Raindrop));
  TEST_ASSERT_TRUE(d.supper.broughtBy(1) == Dish::Raindrop);  // at once, before the host has said it
  for (uint8_t seat : {uint8_t(2), uint8_t(3), kNoSeat}) TEST_ASSERT_TRUE(d.supper.broughtBy(seat) == Dish::None);
}

// Numbers belong to a table: my plate of one leaf is nothing at another.
void test_what_i_ate_elsewhere_does_not_count_here() {
  Dinner d;
  d.visit(supperOf(tableOf({kFern, kMe}), Course::Look));
  TEST_ASSERT_TRUE(d.supper.eating());
  d.fern = supperOf(tableOf({kFern, kPip, 6, 7}), Course::Look);  // full without me
  d.fernSays(Course::Look, 1000);
  TEST_ASSERT_TRUE(d.party.state() == PartyState::Looking);
  TEST_ASSERT_FALSE(d.supper.eating());
  TEST_ASSERT_EQUAL_UINT8(0, d.party.live().supper);
  d.visiting = false;
  d.go(3100);
  TableFrame t = supperOf(tableOf({kOlga}), Course::Serve);
  t.head.table = kTable + 1;
  d.hear(kOlga, t);
  TEST_ASSERT_TRUE(d.party.join(d.now, 0));
  d.go(100);
  t.seats[1] = recordOf(kMe);
  t.seats[1].nonce = d.seat.head.from;
  d.hear(kOlga, t);
  d.go(10);
  TEST_ASSERT_TRUE(d.party.state() == PartyState::Seated);
  TEST_ASSERT_FALSE(d.supper.eating());
}

// My seat is gone, and a supper begins while I ask for another one.
void test_without_a_seat_nobody_eats() {
  Dinner d;
  d.visit(tableOf({kFern, kMe, kPip}));
  d.fern.seats[1] = {};
  d.fern.supper = 1;
  d.fernSays(Course::Hello, 4000);
  d.go(1000);
  TEST_ASSERT_TRUE(d.party.state() == PartyState::Rejoining);
  TEST_ASSERT_FALSE(d.supper.eating());
  d.fern.seats[1] = recordOf(kMe);
  d.fern.seats[1].nonce = d.seat.head.from;
  d.fernSays(Course::Serve, 12000);
  TEST_ASSERT_TRUE(d.party.state() == PartyState::Seated);
  TEST_ASSERT_FALSE(d.supper.eating());
}

// A new host that is behind may count its suppers from an older number.
void test_nobody_eats_an_older_supper_again() {
  Dinner d;
  d.visit(supperOf(tableOf({kFern, kMe, kPip}), Course::Hello));
  d.fern.supper = 2;
  d.fernSays(Course::Hello, 4000);
  TEST_ASSERT_TRUE(d.supper.eating());
  d.fern.supper = 1;
  d.fernSays(Course::Bring, 12000);
  TEST_ASSERT_FALSE(d.supper.eating());
  TEST_ASSERT_EQUAL_UINT8(2, d.party.live().supper);
  d.fern.supper = 3;
  d.fernSays(Course::Bring, 12000);
  TEST_ASSERT_TRUE(d.supper.eating());
}

// Suppers count from 1. A host that serves number 0 is broken, and nobody eats there.
void test_there_is_no_supper_number_0() {
  Dinner d;
  TableFrame t = tableOf({kFern, kMe, kPip});
  t.phase = PartyPhase::Supper;
  t.course = Course::Bring;
  d.visit(t);
  TEST_ASSERT_FALSE(d.supper.eating());
  TEST_ASSERT_FALSE(d.supper.eats(0));
  TEST_ASSERT_FALSE(d.supper.bring(d.now, Dish::Raindrop));
  const uint32_t before = d.sent;
  d.go(2000);
  TEST_ASSERT_TRUE_MESSAGE(d.sent - before <= 11, "it sends without a pause");
}

// A broken number in one frame, and still everybody eats the next supper.
void test_one_wrong_number_spoils_no_supper() {
  Dinner d;
  d.invite({kFern});
  d.supper.start(d.now);
  while (d.party.table().phase == PartyPhase::Supper) d.supper.skip(d.now);
  d.liveOf(kFern).supper = 128;
  d.go(300);
  TEST_ASSERT_TRUE(d.supper.start(d.now));
  d.go(300);
  TEST_ASSERT_EQUAL_UINT8(2, d.party.table().supper);
  TEST_ASSERT_TRUE(d.supper.eating() && d.supper.eats(1));
}

void expectLine(const Supper& supper, CardLine line, bool fedBefore) {
  TEST_ASSERT_EQUAL_INT(int(line), int(supper.cardLine(fedBefore, {})));
}

// I sat down just before Serve, and everybody acts at once: the card comes before my 20 s are full.
void test_the_card_says_nothing_before_the_supper_counts() {
  Dinner d;
  d.visit(supperOf(tableOf({kFern, kMe, kPip}), Course::Look));
  d.go(19000);
  d.fernSays(Course::Card, 6000);
  TEST_ASSERT_TRUE(d.supper.cardUp());
  expectLine(d.supper, CardLine::NotYet, false);
  expectLine(d.supper, CardLine::HappyAgain, true);  // that is certain already
  d.go(1000);
  TEST_ASSERT_TRUE(d.supper.takeSettlement());
  expectLine(d.supper, CardLine::LovelyEvening, false);
}

// What the card said about the reward counts until then, also when the table was out of sight for a moment.
void test_a_supper_is_settled_until_the_next_one_begins() {
  Dinner d;
  d.invite({kFern, kPip});
  TEST_ASSERT_FALSE(d.supper.settled());
  d.supper.start(d.now);
  d.reach(Course::Finale);
  TEST_ASSERT_FALSE(d.supper.settled());
  d.reach(Course::Card);
  TEST_ASSERT_TRUE(d.supper.settled());
  d.go(kCardMs + 1000);
  TEST_ASSERT_TRUE(d.party.table().phase == PartyPhase::Gather);
  TEST_ASSERT_TRUE(d.supper.settled());
  d.supper.start(d.now);
  d.go(20);
  TEST_ASSERT_FALSE(d.supper.settled());
}

// The host has to know it when the next supper is due, so it is told at once and not only with the next beacon.
void test_that_my_pet_has_eaten_today_is_told_at_once() {
  Dinner d;
  d.visit(tableOf({kFern, kMe}));
  for (int i = 0; d.sentAt != d.now; ++i) {
    TEST_ASSERT_TRUE(i < 100);
    d.go(10);
  }
  d.supper.setFedToday(true);
  d.go(70);
  TEST_ASSERT_TRUE(d.seat.live.fedToday());
}

}  // namespace

void run_supper_tests() {
  UnitySetTestFile(__FILE__);
  RUN_TEST(test_the_time_of_each_course);
  RUN_TEST(test_nobody_starts_a_supper_alone);
  RUN_TEST(test_a_guest_starts_no_supper);
  RUN_TEST(test_a_host_with_a_friend_starts_a_supper);
  RUN_TEST(test_a_table_that_does_nothing_gets_the_longest_time);
  RUN_TEST(test_when_everybody_has_acted_a_course_is_over);
  RUN_TEST(test_my_pet_acts_by_itself);
  RUN_TEST(test_who_sits_down_before_serve_eats_along);
  RUN_TEST(test_the_dish_of_the_last_supper_is_no_dish_of_this_one);
  RUN_TEST(test_what_i_ate_elsewhere_does_not_count_here);
  RUN_TEST(test_without_a_seat_nobody_eats);
  RUN_TEST(test_nobody_eats_an_older_supper_again);
  RUN_TEST(test_there_is_no_supper_number_0);
  RUN_TEST(test_one_wrong_number_spoils_no_supper);
  RUN_TEST(test_the_card_says_nothing_before_the_supper_counts);
  RUN_TEST(test_a_supper_is_settled_until_the_next_one_begins);
  RUN_TEST(test_that_my_pet_has_eaten_today_is_told_at_once);
}
