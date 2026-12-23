#include <unity.h>

#include "core_suites.h"
#include "imu_power.h"

using pet::ImuPower;

static ImuPower awake() {  // booted, settings in, settled
  ImuPower p;
  p.settingsIn();
  p.sent(true, 0u - ImuPower::kSettleMs);
  TEST_ASSERT_TRUE(p.readable(0));
  return p;
}

static void test_imu_boot_wake_counts_only_with_its_settings() {
  ImuPower p;
  TEST_ASSERT_TRUE(p.due(0));
  TEST_ASSERT_TRUE(p.wantsSettings());
  p.sent(true, 0);  // the wake got through, a setting did not
  TEST_ASSERT_FALSE(p.readable(ImuPower::kSettleMs));
  TEST_ASSERT_FALSE(p.due(ImuPower::kRetryMs - 1u));
  TEST_ASSERT_TRUE(p.due(ImuPower::kRetryMs));
  p.settingsIn();
  p.sent(true, 250);
  TEST_ASSERT_TRUE(p.readable(250 + ImuPower::kSettleMs));
  p.want(true);
  p.sent(true, 1000);
  p.want(false);
  TEST_ASSERT_FALSE(p.wantsSettings());  // the IMU keeps them while asleep
}

static void test_imu_sleep_before_the_settings_are_in() {
  ImuPower p;
  p.sent(false, 0);
  p.want(true);
  TEST_ASSERT_FALSE(p.wantsSettings());
  p.sent(true, 100);  // sleep needs no settings
  TEST_ASSERT_FALSE(p.due(100000));
  p.want(false);
  TEST_ASSERT_TRUE(p.wantsSettings());
}

static void test_imu_awake_has_nothing_to_send() {
  ImuPower p = awake();
  TEST_ASSERT_FALSE(p.due(0));
  TEST_ASSERT_TRUE(p.readable(0));
  p.want(false);  // already awake: nothing to send
  TEST_ASSERT_FALSE(p.due(0));
}

static void test_imu_wake_settles_before_reading() {
  ImuPower p = awake();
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
  ImuPower p = awake();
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
  TEST_ASSERT_FALSE(p.due(2000 + ImuPower::kRetryMs));
  TEST_ASSERT_FALSE(p.readable(2000 + ImuPower::kSettleMs - 1u));
  TEST_ASSERT_TRUE(p.readable(2000 + ImuPower::kSettleMs));
}

static void test_imu_sleep_retries_slow_down_to_30_s() {
  ImuPower p = awake();
  p.want(true);
  const uint32_t pauses[] = {250, 500, 1000, 2000, 4000, 8000, 16000, 30000, 30000};
  uint32_t now = 0;
  for (uint32_t pause : pauses) {
    p.sent(false, now);
    TEST_ASSERT_FALSE(p.due(now + pause - 1u));
    TEST_ASSERT_TRUE(p.due(now + pause));
    now += pause;
  }
  p.want(false);  // a button press: no waiting for the slow retry, and the pauses start short again
  TEST_ASSERT_TRUE(p.due(now));
  p.sent(false, now);
  TEST_ASSERT_TRUE(p.due(now + ImuPower::kRetryMs));
}

static void test_imu_same_wish_keeps_the_retry_pause() {
  ImuPower p = awake();
  p.want(true);
  p.sent(false, 100);
  p.want(true);
  TEST_ASSERT_FALSE(p.due(101));
  TEST_ASSERT_TRUE(p.due(100 + ImuPower::kRetryMs));
}

static void test_imu_quick_toggle_sends_the_last_wish() {
  ImuPower p = awake();
  p.want(true);
  p.sent(true, 100);
  p.want(false);
  p.want(true);
  TEST_ASSERT_TRUE(p.due(101));
  TEST_ASSERT_TRUE(p.wantsSleep());
  TEST_ASSERT_FALSE(p.readable(101));
}

static void test_imu_lost_boot_wake_is_retried() {
  ImuPower p;
  p.sent(false, 60);
  TEST_ASSERT_FALSE(p.readable(60 + ImuPower::kSettleMs));
  TEST_ASSERT_TRUE(p.due(60 + ImuPower::kRetryMs));
  TEST_ASSERT_FALSE(p.wantsSleep());
}

static void test_imu_single_failed_reads_do_not_pause() {
  ImuPower p = awake();
  for (uint32_t now = 0; now < 1000; now += 20) {  // two of every three reads fail
    p.readDone(now % 60 == 0, now);
    TEST_ASSERT_TRUE(p.readable(now));
  }
}

static void test_imu_three_failed_reads_pause_until_one_works() {
  ImuPower p = awake();
  p.readDone(false, 960);
  p.readDone(false, 980);
  p.readDone(false, 1000);
  TEST_ASSERT_FALSE(p.readable(1000 + ImuPower::kRetryMs - 1u));
  TEST_ASSERT_TRUE(p.readable(1000 + ImuPower::kRetryMs));
  TEST_ASSERT_FALSE(p.due(1000 + ImuPower::kRetryMs));  // still awake: no command owed
  p.readDone(false, 1250);                              // still dead: one try per pause
  TEST_ASSERT_FALSE(p.readable(1251));
  TEST_ASSERT_TRUE(p.readable(1250 + ImuPower::kRetryMs));
  p.readDone(true, 1500);
  p.readDone(false, 1520);
  TEST_ASSERT_TRUE(p.readable(1521));
}

static void failReads(ImuPower& p, uint32_t now) {
  for (int i = 0; i < ImuPower::kFailedReadsMax; ++i) p.readDone(false, now);
}

static void test_imu_wake_ends_the_read_pause() {
  ImuPower p = awake();
  failReads(p, 1000);
  p.want(true);
  p.sent(true, 1010);
  p.want(false);
  p.sent(true, 1020);
  TEST_ASSERT_FALSE(p.readable(1020 + ImuPower::kSettleMs - 1u));
  TEST_ASSERT_TRUE(p.readable(1020 + ImuPower::kSettleMs));  // the settle time, not the 250 ms pause
  p.readDone(false, 1060);                                   // and the failures count from zero again
  TEST_ASSERT_TRUE(p.readable(1061));
}

static void test_imu_read_pause_across_millis_wrap() {
  const uint32_t start = 0xFFFFFFF0u;
  ImuPower p = awake();
  failReads(p, start);
  TEST_ASSERT_FALSE(p.readable(start + ImuPower::kRetryMs - 1u));
  TEST_ASSERT_TRUE(p.readable(start + ImuPower::kRetryMs));
}

static void test_imu_stays_readable_after_weeks_awake() {
  ImuPower p = awake();
  p.sent(true, 0);
  TEST_ASSERT_TRUE(p.readable(ImuPower::kSettleMs));
  TEST_ASSERT_TRUE(p.readable(ImuPower::kSettleMs + 0x80000000u));  // the old deadline looks like the future again
}

// The sleep write took effect but its answer was lost: the wake must still be sent, and at once.
static void test_imu_wake_after_unanswered_sleep_is_sent() {
  ImuPower p = awake();
  p.want(true);
  p.sent(false, 100);
  p.want(false);
  TEST_ASSERT_TRUE(p.due(101));
  TEST_ASSERT_FALSE(p.wantsSleep());
  TEST_ASSERT_FALSE(p.readable(101));
}

static void test_imu_power_across_millis_wrap() {
  const uint32_t start = 0xFFFFFFF0u;
  ImuPower p = awake();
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
  RUN_TEST(test_imu_boot_wake_counts_only_with_its_settings);
  RUN_TEST(test_imu_sleep_before_the_settings_are_in);
  RUN_TEST(test_imu_awake_has_nothing_to_send);
  RUN_TEST(test_imu_wake_settles_before_reading);
  RUN_TEST(test_imu_failed_wake_retries_with_a_pause);
  RUN_TEST(test_imu_sleep_retries_slow_down_to_30_s);
  RUN_TEST(test_imu_same_wish_keeps_the_retry_pause);
  RUN_TEST(test_imu_quick_toggle_sends_the_last_wish);
  RUN_TEST(test_imu_lost_boot_wake_is_retried);
  RUN_TEST(test_imu_single_failed_reads_do_not_pause);
  RUN_TEST(test_imu_three_failed_reads_pause_until_one_works);
  RUN_TEST(test_imu_wake_ends_the_read_pause);
  RUN_TEST(test_imu_read_pause_across_millis_wrap);
  RUN_TEST(test_imu_stays_readable_after_weeks_awake);
  RUN_TEST(test_imu_wake_after_unanswered_sleep_is_sent);
  RUN_TEST(test_imu_power_across_millis_wrap);
}
