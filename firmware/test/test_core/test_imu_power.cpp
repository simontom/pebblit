#include <unity.h>

#include "core_suites.h"
#include "imu_power.h"

using pet::ImuPower;

static void test_imu_starts_awake_and_readable() {
  ImuPower p;
  TEST_ASSERT_FALSE(p.due(0));
  TEST_ASSERT_TRUE(p.readable(0));
  p.want(false);  // already awake: nothing to send
  TEST_ASSERT_FALSE(p.due(0));
}

static void test_imu_wake_settles_before_reading() {
  ImuPower p;
  p.want(true);
  TEST_ASSERT_TRUE(p.due(1000));
  TEST_ASSERT_FALSE(p.readable(1000));
  p.sent(true, 1000);
  TEST_ASSERT_FALSE(p.due(999999));
  TEST_ASSERT_FALSE(p.readable(999999));
  p.want(false);
  p.sent(true, 1000000);
  TEST_ASSERT_FALSE(p.readable(1000000 + ImuPower::kSettleMs - 1u));
  TEST_ASSERT_TRUE(p.readable(1000000 + ImuPower::kSettleMs));
}

static void test_imu_failed_wake_retries_with_a_pause() {
  ImuPower p;
  p.want(true);
  p.sent(true, 0);
  p.want(false);
  int tries = 0;
  for (uint32_t now = 1000; now < 2000; now += 20) {  // the 50 Hz loop on a dead bus for one second
    TEST_ASSERT_FALSE(p.readable(now));
    if (p.due(now)) {
      p.sent(false, now);
      ++tries;
    }
  }
  TEST_ASSERT_EQUAL_INT(4, tries);
  p.sent(true, 2000);
  TEST_ASSERT_TRUE(p.readable(2000 + ImuPower::kSettleMs));
}

static void test_imu_failed_sleep_is_retried() {
  ImuPower p;
  p.want(true);
  p.sent(false, 5000);
  TEST_ASSERT_FALSE(p.due(5000 + ImuPower::kRetryMs - 1u));
  TEST_ASSERT_TRUE(p.due(5000 + ImuPower::kRetryMs));
  TEST_ASSERT_TRUE(p.wantsSleep());
}

// The sleep write took effect but its answer was lost: the wake must still be sent, and at once.
static void test_imu_wake_after_unanswered_sleep_is_sent() {
  ImuPower p;
  p.want(true);
  p.sent(false, 100);
  p.want(false);
  TEST_ASSERT_TRUE(p.due(101));
  TEST_ASSERT_FALSE(p.wantsSleep());
  TEST_ASSERT_FALSE(p.readable(101));
}

static void test_imu_power_across_millis_wrap() {
  const uint32_t start = 0xFFFFFFF0u;
  ImuPower p;
  p.want(true);
  p.sent(false, start);
  TEST_ASSERT_FALSE(p.due(start + ImuPower::kRetryMs - 1u));
  TEST_ASSERT_TRUE(p.due(start + ImuPower::kRetryMs));
  p.want(false);
  p.sent(true, start);
  TEST_ASSERT_FALSE(p.readable(start + ImuPower::kSettleMs - 1u));
  TEST_ASSERT_TRUE(p.readable(start + ImuPower::kSettleMs));
}

void run_imu_power_tests() {
  RUN_TEST(test_imu_starts_awake_and_readable);
  RUN_TEST(test_imu_wake_settles_before_reading);
  RUN_TEST(test_imu_failed_wake_retries_with_a_pause);
  RUN_TEST(test_imu_failed_sleep_is_retried);
  RUN_TEST(test_imu_wake_after_unanswered_sleep_is_sent);
  RUN_TEST(test_imu_power_across_millis_wrap);
}
