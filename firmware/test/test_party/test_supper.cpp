// Feature 7: the courses of the leaf supper, on the board of the host. How long each takes, and who starts it.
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

void test_only_a_host_with_a_friend_starts_a_supper() {
  Dinner alone;
  TEST_ASSERT_FALSE(alone.supper.start(alone.now));
  alone.host();
  TEST_ASSERT_FALSE(alone.supper.start(alone.now));

  Dinner guest;
  guest.visit(tableOf({kFern, kMe}));
  TEST_ASSERT_FALSE(guest.supper.start(guest.now));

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

}  // namespace

void run_supper_tests() {
  UnitySetTestFile(__FILE__);
  RUN_TEST(test_the_time_of_each_course);
  RUN_TEST(test_only_a_host_with_a_friend_starts_a_supper);
  RUN_TEST(test_a_table_that_does_nothing_gets_the_longest_time);
  RUN_TEST(test_when_everybody_has_acted_a_course_is_over);
  RUN_TEST(test_my_pet_acts_by_itself);
}
