#include <unity.h>

#include "core_suites.h"
#include "save_timer.h"

using pet::SaveNeed;
using pet::SaveTimer;

static void test_nothing_marked_never_saves() {
  SaveTimer t;
  TEST_ASSERT_FALSE(t.due(0, false));
  TEST_ASSERT_FALSE(t.due(SaveTimer::kRoutineMs * 5u, false));
}

static void test_minute_ticks_save_every_ten_minutes() {
  SaveTimer t;
  int saves = 0;
  uint32_t last = 0;
  for (uint32_t now = 0; now <= 3600000u; now += 1000u) {
    if (now % 60000u == 30000u) t.mark(SaveNeed::Routine, now);
    if (t.due(now, false)) {
      TEST_ASSERT_EQUAL_UINT32(SaveTimer::kRoutineMs, now - last);
      t.saved(now);
      last = now;
      ++saves;
    }
  }
  TEST_ASSERT_EQUAL_INT(6, saves);  // one hour
}

static void test_soon_is_coalesced_ten_seconds_and_beats_routine() {
  SaveTimer t;
  t.saved(1000);
  t.mark(SaveNeed::Routine, 2000);
  t.mark(SaveNeed::Soon, 5000);
  t.mark(SaveNeed::Soon, 12000);     // more petting does not push the save back
  t.mark(SaveNeed::Routine, 13000);  // nor does a tick
  TEST_ASSERT_FALSE(t.due(14999, false));
  TEST_ASSERT_TRUE(t.due(15000, false));
  t.saved(15000);
  TEST_ASSERT_FALSE(t.due(15001, false));
}

static void test_game_holds_all_but_now() {
  SaveTimer t;
  t.mark(SaveNeed::Soon, 1000);
  TEST_ASSERT_FALSE(t.due(60000, true));
  TEST_ASSERT_TRUE(t.due(60000, false));  // round over
  t.mark(SaveNeed::Now, 60000);
  TEST_ASSERT_TRUE(t.due(60000, true));
}

static void test_soon_in_a_game_waits_at_most_two_minutes() {
  SaveTimer t;
  const uint32_t start = 0xFFFFFF00u;  // the hold also crosses the millis wrap
  const uint32_t limit = start + SaveTimer::kSoonMs + SaveTimer::kHoldMaxMs;
  t.mark(SaveNeed::Soon, start);
  TEST_ASSERT_FALSE(t.due(limit - 1u, true));
  TEST_ASSERT_TRUE(t.due(limit, true));
}

static void test_stays_due_until_saved_then_urgency_is_gone() {
  SaveTimer t;
  t.mark(SaveNeed::Now, 1000);
  TEST_ASSERT_TRUE(t.due(1000, true));
  TEST_ASSERT_TRUE(t.due(5000, true));
  t.saved(5000);
  t.mark(SaveNeed::Routine, 6000);
  TEST_ASSERT_FALSE(t.due(6000, false));
}

static void test_failed_write_waits_before_retrying() {
  SaveTimer t;
  const uint32_t start = 0xFFFFFF00u;  // the wait crosses the millis wrap
  const uint32_t retry = start + SaveTimer::kRetryMs;
  t.mark(SaveNeed::Now, start);
  t.failed(start);
  t.mark(SaveNeed::Now, start + 5000u);  // new events do not hammer the flash either
  TEST_ASSERT_FALSE(t.due(retry - 1u, false));
  TEST_ASSERT_TRUE(t.due(retry, true));  // still urgent
  t.saved(retry);
  t.mark(SaveNeed::Now, retry + 1u);
  TEST_ASSERT_TRUE(t.due(retry + 1u, false));  // a success ends the waiting
}

static void test_idle_game_cannot_hold_forever() {
  SaveTimer t;
  t.mark(SaveNeed::Routine, 1000);
  const uint32_t limit = SaveTimer::kRoutineMs + SaveTimer::kHoldMaxMs;
  TEST_ASSERT_FALSE(t.due(limit - 1u, true));
  TEST_ASSERT_TRUE(t.due(limit, true));
}

static void test_routine_after_a_long_quiet_time_saves_at_once() {
  SaveTimer t;
  t.saved(1000);
  const uint32_t later = 1000u + 0x90000000u;  // paused for ~28 days: past the signed half of the wrap
  t.mark(SaveNeed::Routine, later);
  TEST_ASSERT_TRUE(t.due(later, false));
}

static void test_save_timer_across_millis_wrap() {
  SaveTimer t;
  t.saved(0xFFFFFF00u);
  t.mark(SaveNeed::Routine, 0xFFFFFFF0u);
  TEST_ASSERT_FALSE(t.due(0xFFFFFFF1u, false));
  TEST_ASSERT_FALSE(t.due(SaveTimer::kRoutineMs - 0x101u, false));
  TEST_ASSERT_TRUE(t.due(SaveTimer::kRoutineMs - 0x100u, false));
}

void run_save_timer_tests() {
  RUN_TEST(test_nothing_marked_never_saves);
  RUN_TEST(test_minute_ticks_save_every_ten_minutes);
  RUN_TEST(test_soon_is_coalesced_ten_seconds_and_beats_routine);
  RUN_TEST(test_game_holds_all_but_now);
  RUN_TEST(test_soon_in_a_game_waits_at_most_two_minutes);
  RUN_TEST(test_stays_due_until_saved_then_urgency_is_gone);
  RUN_TEST(test_failed_write_waits_before_retrying);
  RUN_TEST(test_idle_game_cannot_hold_forever);
  RUN_TEST(test_routine_after_a_long_quiet_time_saves_at_once);
  RUN_TEST(test_save_timer_across_millis_wrap);
}
