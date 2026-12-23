// Rocking to sleep, and what a shake costs.
#include <unity.h>

#include "motion_suites.h"
#include "motion_test_helpers.h"
#include "pet.h"

static void test_shaken_costs_joy_but_never_below_30() {
  pet::Pet p;
  p.hatch();
  p.s.joy = 50;
  p.shaken();
  TEST_ASSERT_EQUAL_UINT8(45, p.s.joy);
  p.s.joy = 32;
  p.shaken();
  TEST_ASSERT_EQUAL_UINT8(30, p.s.joy);
  p.s.joy = 20;
  p.shaken();
  TEST_ASSERT_EQUAL_UINT8(20, p.s.joy);
}

static void test_rock_gentle_rhythm_reaches_sleep() {
  pet::RockDetector r;
  pet::ImuCal cal;  // default: +x right, +z up
  cal.valid = true;
  uint32_t t = 1000;
  bool done = false;
  // 6 steady half-swings at 600 ms each (~0.83 Hz) should fill drowsiness to 100.
  for (int i = 0; i < 8 && !done; ++i) {
    int16_t tilt = (i % 2 == 0) ? 280 : -280;
    for (int step = 0; step < 30 && !done; ++step) {
      t += 20;
      done = r.update(t, tilt, 0, 960, cal);
    }
  }
  TEST_ASSERT_TRUE(done);
  TEST_ASSERT_EQUAL_UINT8(100, r.drowsy());
  TEST_ASSERT_FALSE(r.tooFast(t));
}

static void test_rock_too_fast_and_jolt_penalize() {
  pet::RockDetector r;
  pet::ImuCal cal;
  cal.valid = true;
  uint32_t t = 1000;
  // First two gentle swings build some drowsiness.
  r.update(t, 280, 0, 960, cal);
  t += 600;
  r.update(t, -280, 0, 960, cal);
  uint8_t mid = r.drowsy();
  TEST_ASSERT_GREATER_THAN_UINT8(0, mid);

  // Rapid 120 ms reversal triggers tooFast and trims drowsiness.
  t += 120;
  r.update(t, 280, 0, 960, cal);
  TEST_ASSERT_TRUE(r.tooFast(t));
  TEST_ASSERT_LESS_THAN_UINT8(mid, r.drowsy());

  // Rough 2.2 g jolt also flags tooFast and drops drowsiness.
  uint8_t beforeJolt = r.drowsy();
  t += 500;
  r.update(t, 2200, 0, 1000, cal);
  TEST_ASSERT_TRUE(r.tooFast(t));
  TEST_ASSERT_LESS_OR_EQUAL_UINT8(beforeJolt, r.drowsy());
}

static void test_rock_idle_decays_drowsiness() {
  pet::RockDetector r;
  pet::ImuCal cal;
  cal.valid = true;
  uint32_t t = 1000;
  r.update(t, 280, 0, 960, cal);
  t += 600;
  r.update(t, -280, 0, 960, cal);
  uint8_t peak = r.drowsy();
  TEST_ASSERT_GREATER_THAN_UINT8(0, peak);
  // Hold still for 4 seconds: drowsiness should decay.
  for (int i = 0; i < 200; ++i) {
    t += 20;
    r.update(t, 0, 0, 1000, cal);
  }
  TEST_ASSERT_LESS_THAN_UINT8(peak, r.drowsy());
}

static void test_rock_button_nudge_fallback_and_wrap() {
  pet::RockDetector r;
  pet::ImuCal cal;
  cal.valid = true;
  uint32_t t = 0xFFFFF800u;  // near 49.7-day uint32_t wraparound
  r.nudge(t);
  TEST_ASSERT_EQUAL_INT8(6, r.sway());
  // Flat desk IMU sample 20 ms later must preserve the button-nudge sway.
  r.update(t + 20, 0, 0, 1000, cal);
  TEST_ASSERT_EQUAL_INT8(6, r.sway());
  bool done = false;
  for (int i = 0; i < 10 && !done; ++i) {
    t += 600;
    done = r.nudge(t);
  }
  TEST_ASSERT_TRUE(done);
  TEST_ASSERT_EQUAL_UINT8(100, r.drowsy());
}

void run_rock_tests() {
  UnitySetTestFile(__FILE__);
  RUN_TEST(test_shaken_costs_joy_but_never_below_30);
  RUN_TEST(test_rock_gentle_rhythm_reaches_sleep);
  RUN_TEST(test_rock_too_fast_and_jolt_penalize);
  RUN_TEST(test_rock_idle_decays_drowsiness);
  RUN_TEST(test_rock_button_nudge_fallback_and_wrap);
}
