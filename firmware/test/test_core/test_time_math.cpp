#include <unity.h>

#include "core_suites.h"
#include "time_math.h"

namespace {

void test_time_reached_handles_uint32_wraparound() {
  constexpr uint32_t deadline = 0xFFFFFFF0u;
  TEST_ASSERT_FALSE(pet::timeReached(0xFFFFFFE0u, deadline));
  TEST_ASSERT_TRUE(pet::timeReached(0xFFFFFFF0u, deadline));
  TEST_ASSERT_TRUE(pet::timeReached(0x00000010u, deadline));  // wrapped past UINT32_MAX

  constexpr uint32_t postWrapDeadline = 0x00000020u;
  TEST_ASSERT_FALSE(pet::timeReached(0xFFFFFFF0u, postWrapDeadline));
  TEST_ASSERT_TRUE(pet::timeReached(0x00000020u, postWrapDeadline));
  TEST_ASSERT_TRUE(pet::timeReached(0x00000025u, postWrapDeadline));
}

void test_in_time_window_handles_uint32_wraparound() {
  constexpr uint32_t start = 0xFFFFFFE0u;
  constexpr uint32_t end = 0x00000020u;
  TEST_ASSERT_FALSE(pet::inTimeWindow(0xFFFFFFDFu, start, end));
  TEST_ASSERT_TRUE(pet::inTimeWindow(0xFFFFFFE0u, start, end));
  TEST_ASSERT_TRUE(pet::inTimeWindow(0xFFFFFFFFu, start, end));
  TEST_ASSERT_TRUE(pet::inTimeWindow(0x00000000u, start, end));
  TEST_ASSERT_TRUE(pet::inTimeWindow(0x0000001Fu, start, end));
  TEST_ASSERT_FALSE(pet::inTimeWindow(0x00000020u, start, end));
}

void test_civil_calendar_roundtrip_and_leap_years() {
  TEST_ASSERT_EQUAL_INT32(0, pet::daysFromCivil(1970, 1, 1));
  TEST_ASSERT_EQUAL_INT32(19782, pet::daysFromCivil(2024, 2, 29));  // leap day

  int y = 0;
  unsigned m = 0, d = 0;
  pet::civilFromDays(0, y, m, d);
  TEST_ASSERT_EQUAL_INT(1970, y);
  TEST_ASSERT_EQUAL_UINT32(1u, m);
  TEST_ASSERT_EQUAL_UINT32(1u, d);

  const int32_t z = pet::daysFromCivil(2026, 12, 14);
  pet::civilFromDays(z, y, m, d);
  TEST_ASSERT_EQUAL_INT(2026, y);
  TEST_ASSERT_EQUAL_UINT32(12u, m);
  TEST_ASSERT_EQUAL_UINT32(14u, d);
}

void test_deadline_over_also_weeks_later() {
  const uint32_t starts[] = {1000u, 0xFFFFFFF0u};  // the second one crosses the wrap
  for (uint32_t start : starts) {
    const uint32_t deadline = start + 250u;
    TEST_ASSERT_FALSE(pet::deadlineOver(start, deadline, 250));
    TEST_ASSERT_FALSE(pet::deadlineOver(deadline - 1u, deadline, 250));
    TEST_ASSERT_TRUE(pet::deadlineOver(deadline, deadline, 250));
    TEST_ASSERT_TRUE(pet::deadlineOver(deadline + 0x80000001u, deadline, 250));  // timeReached() says no here
  }
  TEST_ASSERT_FALSE(pet::deadlineOver(0u - 250u, 1, 250));  // 0 is stored as 1 ("no deadline" is 0)
}

void test_elapsed_is_never_negative() {
  TEST_ASSERT_EQUAL_UINT32(0u, pet::elapsed(5000u, 5000u));
  TEST_ASSERT_EQUAL_UINT32(2500u, pet::elapsed(7500u, 5000u));
  TEST_ASSERT_EQUAL_UINT32(0u, pet::elapsed(5000u, 5100u));  // stamped 100 ms ahead of the loop: not 49 days
  TEST_ASSERT_EQUAL_UINT32(0x30u, pet::elapsed(0x20u, 0xFFFFFFF0u));  // across the wrap
  TEST_ASSERT_EQUAL_UINT32(0u, pet::elapsed(0xFFFFFFF0u, 0x20u));     // ahead, across the wrap
  TEST_ASSERT_EQUAL_UINT32(0x7FFFFFFFu, pet::elapsed(5000u + 0x7FFFFFFFu, 5000u));  // the longest it can tell
  TEST_ASSERT_EQUAL_UINT32(0u, pet::elapsed(5000u + 0x80000001u, 5000u));           // over 24.8 days
}

void test_stamps_move_up_but_not_past_now() {
  TEST_ASSERT_EQUAL_UINT32(5u, pet::laterOf(0xFFFFFFF0u, 5u));  // across the wrap
  TEST_ASSERT_EQUAL_UINT32(5u, pet::laterOf(5u, 0xFFFFFFF0u));
  TEST_ASSERT_EQUAL_UINT32(9000u, pet::movedUp(10000u, 5000u, 4000u));
  TEST_ASSERT_EQUAL_UINT32(10000u, pet::movedUp(10000u, 7000u, 4000u));
  TEST_ASSERT_EQUAL_UINT32(10000u, pet::movedUp(10000u, 10100u, 4000u));  // stamped ahead of the loop
  TEST_ASSERT_EQUAL_UINT32(0xF10u, pet::movedUp(0x1000u, 0xFFFFFF10u, 0x1000u));
}

void test_a_stamp_is_never_0() {
  TEST_ASSERT_EQUAL_UINT32(1u, pet::stamp(0u));
  TEST_ASSERT_EQUAL_UINT32(1u, pet::stamp(1u));
  TEST_ASSERT_EQUAL_UINT32(0xFFFFFFFFu, pet::stamp(0xFFFFFFFFu));
}

}  // namespace

void run_time_math_tests() {
  UnitySetTestFile(__FILE__);
  RUN_TEST(test_time_reached_handles_uint32_wraparound);
  RUN_TEST(test_in_time_window_handles_uint32_wraparound);
  RUN_TEST(test_civil_calendar_roundtrip_and_leap_years);
  RUN_TEST(test_deadline_over_also_weeks_later);
  RUN_TEST(test_elapsed_is_never_negative);
  RUN_TEST(test_stamps_move_up_but_not_past_now);
  RUN_TEST(test_a_stamp_is_never_0);
}
