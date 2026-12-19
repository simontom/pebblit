#include <unity.h>

#include "../test_entry.h"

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

static pet::ImuCal defaultValidCal() {
  pet::ImuCal c;
  c.valid = true;
  return c;
}

static Motion feedDoubleTap(MotionGestures& g, uint32_t& t, int16_t bx, int16_t by, int16_t bz,
                            int16_t dx, int16_t dy, int16_t dz, uint32_t gapMs = 200) {
  Motion got = Motion::None;
  auto step = [&](uint32_t ms, int16_t x, int16_t y, int16_t z) {
    Motion m = feed(g, t, ms, x, y, z);
    if (m != Motion::None) got = m;
  };
  step(40, int16_t(bx + dx), int16_t(by + dy), int16_t(bz + dz));
  step(gapMs, bx, by, bz);
  step(40, int16_t(bx + dx), int16_t(by + dy), int16_t(bz + dz));
  step(560, bx, by, bz);  // the pat is confirmed once no third jolt follows (500 ms)
  return got;
}

static void test_double_tap_flat_tilted_and_cooldown() {
  MotionGestures g;
  g.setCal(defaultValidCal());
  uint32_t t = 1000;
  feed(g, t, 300, 0, 0, 1000);  // settle flat baseline
  TEST_ASSERT_EQUAL(Motion::DoubleTap, feedDoubleTap(g, t, 0, 0, 1000, 0, 0, 500));
  // Within 2 s cooldown: suppressed
  TEST_ASSERT_EQUAL(Motion::None, feedDoubleTap(g, t, 0, 0, 1000, 0, 0, 500));
  // After 2 s cooldown, tilted ~30 deg (x=500, z=866): still detected
  feed(g, t, 2200, 500, 0, 866);
  TEST_ASSERT_EQUAL(Motion::DoubleTap, feedDoubleTap(g, t, 500, 0, 866, 0, 0, 450));
}

static void test_double_tap_calibrated_axes() {
  MotionGestures g;
  pet::ImuCal c;
  c.tiltAxis = 1;
  c.tiltSign = -1;
  c.upAxis = 0;
  c.upSign = -1;
  c.valid = true;
  g.setCal(c);
  uint32_t t = 1000;
  feed(g, t, 300, -1000, 0, 0);  // up = -x
  TEST_ASSERT_EQUAL(Motion::DoubleTap, feedDoubleTap(g, t, -1000, 0, 0, -500, 0, 0));
}

static void test_double_tap_negatives_and_lockout() {
  MotionGestures g;
  g.setCal(defaultValidCal());
  uint32_t t = 1000;
  feed(g, t, 300, 0, 0, 1000);
  // Single tap only
  TEST_ASSERT_EQUAL(Motion::None, feed(g, t, 40, 0, 0, 1500));
  TEST_ASSERT_EQUAL(Motion::None, feed(g, t, 600, 0, 0, 1000));
  // Ringing (< 100 ms gap): rejected
  TEST_ASSERT_EQUAL(Motion::None, feedDoubleTap(g, t, 0, 0, 1000, 0, 0, 500, 60));
  feed(g, t, 300, 0, 0, 1000);
  // Button lockout suppresses DoubleTap
  g.buttonEdge(t);
  TEST_ASSERT_EQUAL(Motion::None, feed(g, t, 40, 0, 0, 1500));
  TEST_ASSERT_EQUAL(Motion::None, feed(g, t, 200, 0, 0, 1000));
  g.buttonEdge(t);
  TEST_ASSERT_EQUAL(Motion::None, feed(g, t, 40, 0, 0, 1500));
  TEST_ASSERT_EQUAL(Motion::None, feed(g, t, 60, 0, 0, 1000));
  // Walking (+-400 mg @ 2 Hz) with valid cal triggers neither DoubleTap nor TossCatch
  for (int i = 0; i < 16; ++i) {
    TEST_ASSERT_EQUAL(Motion::None, feed(g, t, 250, 100, 0, 1400));
    TEST_ASSERT_EQUAL(Motion::None, feed(g, t, 250, -100, 0, 650));
  }
  // Fast tilt / lateral knock does not trigger DoubleTap
  feed(g, t, 300, 0, 0, 1000);
  TEST_ASSERT_EQUAL(Motion::None, feed(g, t, 200, 600, 0, 800));
  TEST_ASSERT_EQUAL(Motion::None, feed(g, t, 200, -600, 0, 800));
  TEST_ASSERT_EQUAL(Motion::None, feed(g, t, 200, 0, 0, 1000));
}

// "Pat pat": any direction, any angle, no Motion setup; a slow tilt or one long push is not a pat.
static void test_pat_pat_any_side_without_setup() {
  MotionGestures g;  // no cal
  uint32_t t = 1000;
  feed(g, t, 300, 0, -1000, 0);  // standing upright: gravity along y
  TEST_ASSERT_EQUAL(Motion::DoubleTap, feedDoubleTap(g, t, 0, -1000, 0, 0, 0, 450));   // through the screen
  feed(g, t, 2200, 0, -1000, 0);
  TEST_ASSERT_EQUAL(Motion::DoubleTap, feedDoubleTap(g, t, 0, -1000, 0, 0, 400, 0));   // on the top edge
  feed(g, t, 2200, 0, -1000, 0);
  TEST_ASSERT_EQUAL(Motion::DoubleTap, feedDoubleTap(g, t, 0, -1000, 0, -400, 0, 0));  // on the side
  feed(g, t, 2200, 0, -1000, 0);
  for (int i = 0; i <= 20; ++i) {  // slow tilt to 45 deg over 2 s
    TEST_ASSERT_EQUAL(Motion::None, feed(g, t, 100, int16_t(i * 35), int16_t(-1000 + i * 15), int16_t(i * 35)));
  }
  TEST_ASSERT_EQUAL(Motion::None, feed(g, t, 600, 700, -700, 0));    // settles at the new angle
  TEST_ASSERT_EQUAL(Motion::DoubleTap, feedDoubleTap(g, t, 700, -700, 0, 0, 0, 400));  // pats still work there
  feed(g, t, 2200, 700, -700, 0);
  TEST_ASSERT_EQUAL(Motion::None, feed(g, t, 300, 700, -700, 450));  // one long push
  TEST_ASSERT_EQUAL(Motion::None, feed(g, t, 300, 700, -700, 0));
}

// Carrying the board: short heel-strike jolts at 2 Hz are a rhythm, not a pat, in any orientation.
static void test_pat_pat_not_from_walking_or_settling() {
  MotionGestures g;
  uint32_t t = 1000;
  feed(g, t, 300, 0, -1000, 0);
  for (int i = 0; i < 20; ++i) {
    TEST_ASSERT_NOT_EQUAL(Motion::DoubleTap, feed(g, t, 40, 0, -1450, 0));
    TEST_ASSERT_NOT_EQUAL(Motion::DoubleTap, feed(g, t, 460, 0, -1000, 0));
  }
  // A continuous fast tilt (90 deg in ~0.4 s) is not a pat either.
  feed(g, t, 2200, 0, -1000, 0);
  for (int i = 1; i <= 20; ++i) {
    TEST_ASSERT_NOT_EQUAL(Motion::DoubleTap, feed(g, t, 20, int16_t(i * 50), int16_t(-1000 + i * 50), 0));
  }
  TEST_ASSERT_NOT_EQUAL(Motion::DoubleTap, feed(g, t, 1000, 1000, 0, 0));
  // Right after a shake the board bobs as it settles: no pat.
  for (int i = 0; i < 6; ++i) {
    feed(g, t, 60, 2200, 0, 0);
    feed(g, t, 60, 0, 0, 0);
  }
  TEST_ASSERT_EQUAL(Motion::None, feedDoubleTap(g, t, 1000, 0, 0, 0, 0, 400, 150));
  // A bang harder than any pat (|a| ~3.3 g) is ignored and leaves no phantom tap behind.
  feed(g, t, 2500, 1000, 0, 0);
  feed(g, t, 20, 1000, 0, 3100);
  TEST_ASSERT_EQUAL(Motion::None, feed(g, t, 600, 1000, 0, 0));
  TEST_ASSERT_EQUAL(Motion::DoubleTap, feedDoubleTap(g, t, 1000, 0, 0, 0, 0, 400));
}

// Firm knocks (up to 2.5 g, one or two samples long) are pats, not a shake.
static void test_pat_pat_firm_knocks() {
  MotionGestures g;
  uint32_t t = 1000;
  feed(g, t, 300, 0, 0, 1000);
  bool shook = false;
  auto knock = [&](uint32_t ms, int16_t dz) {
    Motion m = feed(g, t, ms, 0, 0, int16_t(1000 + dz));
    shook |= m == Motion::Shake;
    return m;
  };
  Motion got = Motion::None;
  const uint32_t kLen[2] = {20u, 40u};  // a one-sample blip, then a knock that lasts two samples
  const int16_t kDz[2] = {1500, 2300};
  for (uint32_t ms : kLen) {
    for (int16_t dz : kDz) {
      got = Motion::None;
      knock(ms, dz);
      knock(200, 0);
      knock(ms, dz);
      if (knock(560, 0) == Motion::DoubleTap) got = Motion::DoubleTap;
      TEST_ASSERT_EQUAL(Motion::DoubleTap, got);
      feed(g, t, 2200, 0, 0, 1000);  // past the pat cooldown
    }
  }
  TEST_ASSERT_FALSE(shook);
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
  RUN_TEST(test_reset_tilt_anchor_ignores_resting_tilt_on_wake);
  RUN_TEST(test_shaken_costs_joy_but_never_below_30);
  RUN_TEST(test_rock_gentle_rhythm_reaches_sleep);
  RUN_TEST(test_rock_too_fast_and_jolt_penalize);
  RUN_TEST(test_rock_idle_decays_drowsiness);
  RUN_TEST(test_rock_button_nudge_fallback_and_wrap);
  RUN_TEST(test_double_tap_flat_tilted_and_cooldown);
  RUN_TEST(test_double_tap_calibrated_axes);
  RUN_TEST(test_double_tap_negatives_and_lockout);
  RUN_TEST(test_pat_pat_firm_knocks);
  RUN_TEST(test_pat_pat_any_side_without_setup);
  RUN_TEST(test_pat_pat_not_from_walking_or_settling);
  RUN_TEST(test_vigorous_shake_only_triggers_shake);
  RUN_TEST(test_toss_catch_positive_no_shake_and_cooldown);
  RUN_TEST(test_toss_catch_negatives);
  RUN_TEST(test_double_tap_and_toss_wraparound);
  return UNITY_END();
}
