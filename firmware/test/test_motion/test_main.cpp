#include <unity.h>

#include "../test_entry.h"

#include "motion_suites.h"
#include "motion_test_helpers.h"

void setUp() {}
void tearDown() {}

static void test_flat_is_quiet() {
  MotionGestures g;
  uint32_t t = 1000;
  TEST_ASSERT_EQUAL(Motion::None, feed(g, t, 5000, 10, -20, 1000));
  TEST_ASSERT_EQUAL_INT8(0, g.lean());
}

static void test_tilt_right_then_left_with_hold() {
  MotionGestures g;
  uint32_t t = 1000;
  feed(g, t, 200, 500, 0, 860);
  TEST_ASSERT_EQUAL_INT8(0, g.lean());  // not held long enough yet
  feed(g, t, 200, 500, 0, 860);
  TEST_ASSERT_EQUAL_INT8(1, g.lean());
  feed(g, t, 400, -500, 0, 860);
  TEST_ASSERT_EQUAL_INT8(-1, g.lean());
  feed(g, t, 400, 100, 0, 990);
  TEST_ASSERT_EQUAL_INT8(0, g.lean());
}

static void test_shake_detected_once() {
  MotionGestures g;
  uint32_t t = 1000;
  Motion got = Motion::None;
  for (int i = 0; i < 6; ++i) {  // vigorous: +2.2 g / -1 g swings at ~4 Hz
    Motion m = feed(g, t, 60, 2200, 0, 1000);
    if (m != Motion::None) got = m;
    m = feed(g, t, 60, 0, 0, 0);
    if (m != Motion::None) got = m;
  }
  TEST_ASSERT_EQUAL(Motion::Shake, got);
}

static void test_walking_is_not_a_shake() {
  MotionGestures g;
  uint32_t t = 1000;
  for (int i = 0; i < 40; ++i) {  // steps: +-0.4 g bumps at 2 Hz
    TEST_ASSERT_EQUAL(Motion::None, feed(g, t, 250, 100, 0, 1400));
    TEST_ASSERT_EQUAL(Motion::None, feed(g, t, 250, -100, 0, 650));
  }
}

static void test_button_lockout_suppresses_shake_peaks() {
  MotionGestures g;
  uint32_t t = 1000;
  for (int i = 0; i < 6; ++i) {
    g.buttonEdge(t);
    TEST_ASSERT_EQUAL(Motion::None, feed(g, t, 60, 2200, 0, 1000));
    g.buttonEdge(t);
    TEST_ASSERT_EQUAL(Motion::None, feed(g, t, 60, 0, 0, 0));
  }
}

static void test_face_down_after_4s_and_back_up() {
  MotionGestures g;
  uint32_t t = 1000;
  TEST_ASSERT_EQUAL(Motion::None, feed(g, t, 3900, 0, 0, -1000));
  TEST_ASSERT_EQUAL(Motion::FaceDown, feed(g, t, 200, 0, 0, -1000));
  TEST_ASSERT_TRUE(g.faceDown());
  TEST_ASSERT_EQUAL(Motion::FaceUp, feed(g, t, 100, 0, 0, 1000));
}

static void test_calibrated_axes() {
  MotionGestures g;
  pet::ImuCal c;
  c.tiltAxis = 1;
  c.tiltSign = -1;
  c.upAxis = 0;
  c.upSign = -1;
  c.valid = true;
  g.setCal(c);
  uint32_t t = 1000;
  feed(g, t, 400, -900, -500, 0);  // up = -x, right = -y
  TEST_ASSERT_EQUAL_INT8(1, g.lean());
}

static void test_steady_tilt_does_not_report_tilt_moved() {
  MotionGestures g;
  uint32_t t = 1000;
  // Resting at a steady ~30 deg tilt with +-20 mg noise never triggers tiltMoved after initial anchor.
  g.update(t, 500, 0, 860);
  TEST_ASSERT_FALSE(g.tiltMoved());
  for (int i = 0; i < 100; ++i) {
    t += 20;
    int16_t noise = (i % 2 == 0) ? 20 : -20;
    g.update(t, int16_t(500 + noise), 0, 860);
    TEST_ASSERT_FALSE(g.tiltMoved());
  }
}

static void test_active_tilting_reports_tilt_moved() {
  MotionGestures g;
  uint32_t t = 1000;
  g.update(t, 0, 0, 1000);
  TEST_ASSERT_FALSE(g.tiltMoved());
  // Tilting past kTiltMoveMg (80 mg) reports activity once, then stays quiet while held steady.
  g.update(t += 20, 300, 0, 950);
  TEST_ASSERT_TRUE(g.tiltMoved());
  g.update(t += 20, 310, 0, 950);
  TEST_ASSERT_FALSE(g.tiltMoved());
  // Tilting the other way reports activity again.
  g.update(t += 20, -200, 0, 980);
  TEST_ASSERT_TRUE(g.tiltMoved());
}

static void test_vigorous_shake_only_triggers_shake() {
  MotionGestures g;
  g.setCal(defaultValidCal());
  uint32_t t = 1000;
  feed(g, t, 300, 0, 0, 1000);
  bool sawShake = false;
  for (int i = 0; i < 6; ++i) {
    for (int k = 0; k < 3; ++k, t += 20) {
      Motion m = g.update(t, 2200, 0, 1000);
      TEST_ASSERT_NOT_EQUAL(Motion::DoubleTap, m);
      TEST_ASSERT_NOT_EQUAL(Motion::TossCatch, m);
      if (m == Motion::Shake) sawShake = true;
    }
    for (int k = 0; k < 3; ++k, t += 20) {
      Motion m = g.update(t, 0, 0, 0);
      TEST_ASSERT_NOT_EQUAL(Motion::DoubleTap, m);
      TEST_ASSERT_NOT_EQUAL(Motion::TossCatch, m);
      if (m == Motion::Shake) sawShake = true;
    }
  }
  TEST_ASSERT_TRUE(sawShake);
}

static void test_toss_catch_positive_no_shake_and_cooldown() {
  MotionGestures g;  // works even before cal.valid
  uint32_t t = 1000;
  feed(g, t, 200, 0, 0, 1000);
  // Upward toss impulse + 180 ms free-fall + 1500 mg catch + post-catch wobble
  TEST_ASSERT_EQUAL(Motion::None, feed(g, t, 40, 0, 0, 2100));
  TEST_ASSERT_EQUAL(Motion::None, feed(g, t, 180, 0, 0, 100));
  Motion got = Motion::None;
  for (int i = 0; i < 15; ++i, t += 20) {  // catch spike + 300 ms wobble must NEVER fire Shake
    int16_t z = (i < 3) ? 1500 : (i % 2 == 0 ? 2200 : 100);
    Motion m = g.update(t, 0, 0, z);
    TEST_ASSERT_NOT_EQUAL(Motion::Shake, m);
    if (m != Motion::None) got = m;
  }
  TEST_ASSERT_EQUAL(Motion::TossCatch, got);

  // Within 10 s cooldown: rejected
  feed(g, t, 1000, 0, 0, 1000);
  TEST_ASSERT_EQUAL(Motion::None, feed(g, t, 180, 0, 0, 100));
  TEST_ASSERT_EQUAL(Motion::None, feed(g, t, 100, 0, 0, 1600));

  // After 10 s cooldown: works again (via WaitCatch window)
  feed(g, t, 9500, 0, 0, 1000);
  TEST_ASSERT_EQUAL(Motion::None, feed(g, t, 180, 0, 0, 100));
  TEST_ASSERT_EQUAL(Motion::None, feed(g, t, 60, 0, 0, 950));
  TEST_ASSERT_EQUAL(Motion::TossCatch, feed(g, t, 60, 0, 0, 1500));
}

static void test_toss_catch_negatives() {
  MotionGestures g;
  uint32_t t = 1000;
  feed(g, t, 200, 0, 0, 1000);
  // Brief low-g dip (< 120 ms): rejected
  TEST_ASSERT_EQUAL(Motion::None, feed(g, t, 80, 0, 0, 100));
  TEST_ASSERT_EQUAL(Motion::None, feed(g, t, 100, 0, 0, 1600));
  // Long free-fall (> 700 ms): rejected
  feed(g, t, 300, 0, 0, 1000);
  TEST_ASSERT_EQUAL(Motion::None, feed(g, t, 760, 0, 0, 100));
  TEST_ASSERT_EQUAL(Motion::None, feed(g, t, 100, 0, 0, 1600));
  // Low catch (< 1350 mg, e.g. 1100 mg): rejected
  feed(g, t, 300, 0, 0, 1000);
  TEST_ASSERT_EQUAL(Motion::None, feed(g, t, 180, 0, 0, 100));
  TEST_ASSERT_EQUAL(Motion::None, feed(g, t, 300, 0, 0, 1100));
}

static void test_double_tap_and_toss_wraparound() {
  MotionGestures g;
  g.setCal(defaultValidCal());
  uint32_t t = 0xFFFFFE00u;  // 512 ms before 32-bit wraparound
  feed(g, t, 300, 0, 0, 1000);
  // DoubleTap straddling 0xFFFFFFFF -> 0
  TEST_ASSERT_EQUAL(Motion::DoubleTap, feedDoubleTap(g, t, 0, 0, 1000, 0, 0, 500));
  // TossCatch straddling wraparound
  MotionGestures g2;
  uint32_t t2 = 0xFFFFFF00u;  // 256 ms before wraparound
  feed(g2, t2, 100, 0, 0, 1000);
  TEST_ASSERT_EQUAL(Motion::None, feed(g2, t2, 200, 0, 0, 100));  // crosses 0
  TEST_ASSERT_EQUAL(Motion::TossCatch, feed(g2, t2, 60, 0, 0, 1500));
}

PET_TEST_MAIN {
  UNITY_BEGIN();
  RUN_TEST(test_flat_is_quiet);
  RUN_TEST(test_tilt_right_then_left_with_hold);
  RUN_TEST(test_shake_detected_once);
  RUN_TEST(test_walking_is_not_a_shake);
  RUN_TEST(test_button_lockout_suppresses_shake_peaks);
  RUN_TEST(test_face_down_after_4s_and_back_up);
  RUN_TEST(test_calibrated_axes);
  RUN_TEST(test_steady_tilt_does_not_report_tilt_moved);
  RUN_TEST(test_active_tilting_reports_tilt_moved);
  RUN_TEST(test_vigorous_shake_only_triggers_shake);
  RUN_TEST(test_toss_catch_positive_no_shake_and_cooldown);
  RUN_TEST(test_toss_catch_negatives);
  RUN_TEST(test_double_tap_and_toss_wraparound);
  run_motion_gap_tests();
  run_motion_tap_tests();
  run_rock_tests();
  return UNITY_END();
}
