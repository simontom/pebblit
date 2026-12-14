#include <unity.h>

#include "motion.h"
#include "pet.h"

using pet::Motion;
using pet::MotionGestures;

void setUp() {}
void tearDown() {}

// Default cal: tilt = +x is right, up = +z.
static Motion feed(MotionGestures& g, uint32_t& t, uint32_t ms, int16_t x, int16_t y, int16_t z) {
  Motion last = Motion::None;
  for (uint32_t e = 0; e < ms; e += 20, t += 20) {
    Motion m = g.update(t, x, y, z);
    if (m != Motion::None) last = m;
  }
  return last;
}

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

static void test_reset_tilt_anchor_ignores_resting_tilt_on_wake() {
  MotionGestures g;
  uint32_t t = 1000;
  g.update(t, 0, 0, 1000);
  g.resetTiltAnchor();
  // Board moved to a resting tilt while screen was off: first sample after wake re-anchors quietly.
  g.update(t += 20, 500, 0, 860);
  TEST_ASSERT_FALSE(g.tiltMoved());
  g.update(t += 20, 515, 0, 860);
  TEST_ASSERT_FALSE(g.tiltMoved());
}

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

int main(int, char**) {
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
  RUN_TEST(test_reset_tilt_anchor_ignores_resting_tilt_on_wake);
  RUN_TEST(test_shaken_costs_joy_but_never_below_30);
  return UNITY_END();
}
