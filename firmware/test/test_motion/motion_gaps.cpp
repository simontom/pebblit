// Samples that stop for a while (screen off, sensor not answering): what may survive and what may not.
#include <unity.h>

#include "motion_suites.h"
#include "motion_test_helpers.h"

static void test_reset_after_gap_ignores_resting_tilt_on_wake() {
  MotionGestures g;
  uint32_t t = 1000;
  g.update(t, 0, 0, 1000);
  g.resetAfterGap();
  // Board moved to a resting tilt while screen was off: first sample after wake re-anchors quietly.
  g.update(t += 20, 500, 0, 860);
  TEST_ASSERT_FALSE(g.tiltMoved());
  g.update(t += 20, 515, 0, 860);
  TEST_ASSERT_FALSE(g.tiltMoved());
}

// Laid face down, screen off before the 4 s were up, woken by a button later: not straight back to bed.
static void test_face_down_timer_restarts_on_wake() {
  MotionGestures g;
  uint32_t t = 1000;
  TEST_ASSERT_EQUAL(Motion::None, feed(g, t, 2000, 0, 0, -1000));
  t += 60000;  // screen off: no samples
  g.resetAfterGap();
  TEST_ASSERT_EQUAL(Motion::None, feed(g, t, 3900, 0, 0, -1000));
  TEST_ASSERT_EQUAL(Motion::FaceDown, feed(g, t, 200, 0, 0, -1000));
  t += 60000;  // already in bed: waking it while still face down does not repeat the gesture
  g.resetAfterGap();
  TEST_ASSERT_EQUAL(Motion::None, feed(g, t, 5000, 0, 0, -1000));
}

// Screen off right after a gesture, on again a month later: its cooldown must not look like the future.
static void test_cooldowns_end_after_a_month_without_samples() {
  const uint32_t kMonthMs = 30u * 86400000u;  // more than half the millis range
  MotionGestures g;
  uint32_t t = 1000;
  for (int i = 0; i < 2; ++i) {
    feed(g, t, 200, 0, 0, 1000);
    TEST_ASSERT_EQUAL(Motion::None, feed(g, t, 180, 0, 0, 100));
    TEST_ASSERT_EQUAL(Motion::TossCatch, feed(g, t, 60, 0, 0, 1500));
    t += kMonthMs;
    g.resetAfterGap();
  }
  MotionGestures p;
  t = 1000;
  for (int i = 0; i < 2; ++i) {
    feed(p, t, 1000, 0, 0, 1000);
    TEST_ASSERT_EQUAL(Motion::DoubleTap, feedDoubleTap(p, t, 0, 0, 1000, 0, 0, 500));
    p.buttonEdge(t);  // the press that turned the screen off
    t += kMonthMs;
    p.resetAfterGap();
  }
}

// Three lost samples in the middle of a shake: its low-g half must not start to look like a toss.
static void test_shake_across_a_short_gap_is_not_a_toss() {
  MotionGestures g;
  uint32_t t = 1000;
  feed(g, t, 200, 0, 0, 1000);
  TEST_ASSERT_EQUAL(Motion::None, feed(g, t, 60, 2200, 0, 1000));
  TEST_ASSERT_EQUAL(Motion::None, feed(g, t, 60, 0, 0, 0));
  t += 310;  // three failed reads and the pause after them
  g.resetAfterGap();
  TEST_ASSERT_EQUAL(Motion::None, feed(g, t, 140, 0, 0, 100));
  TEST_ASSERT_EQUAL(Motion::None, feed(g, t, 60, 0, 0, 1500));
}

static void test_half_seen_shake_and_lean_do_not_survive_a_gap() {
  for (int gap = 0; gap < 2; ++gap) {
    MotionGestures g;
    uint32_t t = 1000;
    Motion got = Motion::None;
    for (int i = 0; i < 2; ++i) {  // four peaks, two on each side of the gap
      if (gap && i) {
        t += MotionGestures::kShakeWindowMs;
        g.resetAfterGap();
      }
      TEST_ASSERT_EQUAL(Motion::None, feed(g, t, 60, 2200, 0, 1000));
      got = feed(g, t, 60, 0, 0, 0);
    }
    TEST_ASSERT_EQUAL(gap ? Motion::None : Motion::Shake, got);
  }
  MotionGestures g;
  uint32_t t = 1000;
  feed(g, t, 200, 500, 0, 860);
  t += 60000;
  g.resetAfterGap();
  feed(g, t, 200, 500, 0, 860);
  TEST_ASSERT_EQUAL_INT8(0, g.lean());  // held for a full kTiltHoldMs again first
  feed(g, t, 200, 500, 0, 860);
  TEST_ASSERT_EQUAL_INT8(1, g.lean());
}

void run_motion_gap_tests() {
  UnitySetTestFile(__FILE__);
  RUN_TEST(test_reset_after_gap_ignores_resting_tilt_on_wake);
  RUN_TEST(test_face_down_timer_restarts_on_wake);
  RUN_TEST(test_cooldowns_end_after_a_month_without_samples);
  RUN_TEST(test_shake_across_a_short_gap_is_not_a_toss);
  RUN_TEST(test_half_seen_shake_and_lean_do_not_survive_a_gap);
}
