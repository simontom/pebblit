// Double-taps ("pat pat"): synthetic knocks, traced real ones, and what must not count.
#include <unity.h>

#include "motion_suites.h"
#include "motion_test_helpers.h"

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
  // A bang harder than any pat (|a| ~6.6 g) is ignored and leaves no phantom tap behind.
  feed(g, t, 2500, 1000, 0, 0);
  feed(g, t, 20, 1000, 0, 6500);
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

// Knocks as traced on the board: the case trembles 150-500 mg for ~120 ms after each knock (more in a
// hand), echoes ~40-80 ms later, the second knock comes 120-280 ms after the first, firm ones reach 4 g.
static Motion feedRealPat(MotionGestures& g, uint32_t& t, int16_t peak, uint32_t gapMs) {
  Motion got = Motion::None;
  auto knock = [&](uint32_t len) {  // a knock, its echo, then a trembling tail that dies down
    const int16_t z[] = {int16_t(1000 + peak), 1250, int16_t(1000 + peak / 2), 1350, 1200, 1300, 1150};
    uint32_t n = len / 20;
    for (uint32_t i = 0; i < n; ++i, t += 20) {
      Motion m = g.update(t, 0, 0, i < 7 ? z[i] : 1000);
      if (m != Motion::None) got = m;
    }
  };
  knock(gapMs);
  knock(140);
  Motion m = feed(g, t, 500, 0, 0, 1000);
  return m != Motion::None ? m : got;
}

// Two clean knocks of the given sizes (mg above rest) gapMs apart, then quiet.
static Motion feed2(MotionGestures& g, uint32_t& t, int16_t first, int16_t second, uint32_t gapMs) {
  Motion got = Motion::None;
  auto take = [&](Motion m) { if (m != Motion::None) got = m; };
  take(feed(g, t, 20, 0, 0, int16_t(1000 + first)));
  take(feed(g, t, gapMs - 20, 0, 0, 1000));
  take(feed(g, t, 20, 0, 0, int16_t(1000 + second)));
  take(feed(g, t, 600, 0, 0, 1000));
  return got;
}

static void test_pat_pat_real_knock_shapes() {
  MotionGestures g;
  uint32_t t = 1000;
  feed(g, t, 300, 0, 0, 1000);
  const int16_t kPeak[] = {600, 1200, 3300};  // a knock rises >= 400 mg (kTapRiseMg)
  const uint32_t kGap[] = {140, 200, 280};
  for (int16_t peak : kPeak) {
    for (uint32_t gap : kGap) {
      TEST_ASSERT_EQUAL(Motion::DoubleTap, feedRealPat(g, t, peak, gap));
      TEST_ASSERT_EQUAL(int(pet::TapNote::Pat), int(g.tapTrace().note));
      feed(g, t, 2100, 0, 0, 1000);  // past the cooldown
    }
  }
  // In a hand the case never goes quiet between the knocks, and a knock's rebound can dip below the
  // free-fall level for a sample: still a pat.
  for (uint32_t gap : kGap) {
    Motion got = Motion::None;
    auto put = [&](int16_t z) {
      Motion m = g.update(t += 20, 0, 0, z);
      if (m != Motion::None) got = m;
    };
    put(2400);
    put(300);  // rebound: |a| 300 mg
    for (uint32_t e = 40; e < gap; e += 20) put(int16_t(e % 40 ? 1300 : 1200));  // trembling, never quiet
    put(2200);
    for (int i = 0; i < 12; ++i) put(int16_t(i % 2 ? 1300 : 1200));
    if (feed(g, t, 400, 0, 0, 1000) == Motion::DoubleTap) got = Motion::DoubleTap;
    TEST_ASSERT_EQUAL(Motion::DoubleTap, got);
    feed(g, t, 2100, 0, 0, 1000);
  }
  // A very firm first knock and an ordinary second one (traced: 2.7 g then 0.9 g, 210 ms): a pat.
  TEST_ASSERT_EQUAL(Motion::DoubleTap, feed2(g, t, 2700, 900, 210));
  feed(g, t, 2100, 0, 0, 1000);
  // 280 ms apart still counts; 340 ms apart is two separate knocks.
  TEST_ASSERT_EQUAL(Motion::DoubleTap, feed2(g, t, 900, 900, 280));
  feed(g, t, 2100, 0, 0, 1000);
  TEST_ASSERT_EQUAL(Motion::None, feed2(g, t, 900, 900, 340));
  TEST_ASSERT_EQUAL(int(pet::TapNote::NoSecond), int(g.tapTrace().note));  // each knock alone
  feed(g, t, 2100, 0, 0, 1000);
  // Three knocks 250 ms apart (a rhythm), or two knocks 600 ms apart (too slow): no pat.
  for (int i = 0; i < 3; ++i) {
    TEST_ASSERT_NOT_EQUAL(Motion::DoubleTap, feed(g, t, 20, 0, 0, 1900));
    TEST_ASSERT_NOT_EQUAL(Motion::DoubleTap, feed(g, t, 230, 0, 0, 1000));
  }
  TEST_ASSERT_EQUAL(Motion::None, feed(g, t, 600, 0, 0, 1000));
  TEST_ASSERT_EQUAL(int(pet::TapNote::Third), int(g.tapTrace().note));
  feed(g, t, 2100, 0, 0, 1000);
  TEST_ASSERT_EQUAL(Motion::None, feedRealPat(g, t, 900, 600));
}

// Review cases (2026-12-19): each would have broken a real pat or made a false one.
static void test_pat_pat_review_cases() {
  using pet::TapNote;
  MotionGestures g;
  uint32_t t = 1000;
  Motion got = Motion::None;
  auto put = [&](int16_t z, uint32_t ms = 20) {
    for (uint32_t e = 0; e < ms; e += 20) {
      Motion m = g.update(t += 20, 0, 0, z);
      if (m != Motion::None) got = m;
    }
  };
  put(1000, 300);
  // One firm knock whose trembling swings 180 -> 500 mg after the echo window: not a pat.
  got = Motion::None;
  put(3000);
  put(1180, 120);
  put(1500);
  put(1180, 60);
  put(1000, 700);
  TEST_ASSERT_EQUAL(Motion::None, got);
  TEST_ASSERT_EQUAL(int(TapNote::NoSecond), int(g.tapTrace().note));
  put(1000, 2200);
  // Hand-held: the second knock tilts the case 10 deg (jolt ~170 mg) for longer than the settle time.
  got = Motion::None;
  put(1900);
  put(1000, 180);
  put(1800);
  put(1170, 700);
  TEST_ASSERT_EQUAL(Motion::DoubleTap, got);
  put(1170, 2200);
  // A bump, then a real pat whose first knock lands on the bump's time-out sample.
  got = Motion::None;
  put(1800);
  put(1170, 300);  // the bump times out on the next sample (kTapMaxGapMs 300)
  put(1900);
  put(1170, 200);
  put(1900);
  put(1170, 700);
  TEST_ASSERT_EQUAL(Motion::DoubleTap, got);
  put(1170, 2200);
  // After a pause (a button) a knock on the very first sample still counts, though the case was
  // moving for a while before the pause.
  put(1000, 2200);
  got = Motion::None;
  put(1500, 200);  // moving (under the settle time) ...
  g.buttonEdge(t);
  put(1000, 200);  // ... the lockout (150 ms), then still for kTapStillMs ...
  put(1900);       // ... and the knock
  put(1000, 200);
  put(1900);
  put(1000, 700);
  TEST_ASSERT_EQUAL(Motion::DoubleTap, got);
}

// A pat starts from a still case: knocks while it is being handled or carried start nothing.
static void test_pat_pat_starts_from_stillness() {
  using pet::TapNote;
  MotionGestures g;
  uint32_t t = 1000;
  feed(g, t, 300, 0, 0, 1000);
  for (int i = 0; i < 5; ++i) feed(g, t, 20, 0, 0, int16_t(i % 2 ? 1250 : 1150));  // handled: never still
  TEST_ASSERT_EQUAL(Motion::None, feed2(g, t, 1200, 1200, 200));
  bool sawBusy = false;
  feed(g, t, 2100, 0, 0, 1000);
  for (int i = 0; i < 5; ++i) feed(g, t, 20, 0, 0, int16_t(i % 2 ? 1250 : 1150));
  feed(g, t, 20, 0, 0, 2200);
  sawBusy = g.tapTrace().note == TapNote::Busy;
  TEST_ASSERT_TRUE(sawBusy);
  TEST_ASSERT_EQUAL_UINT16(20, g.tapTrace().ms);  // it moved one sample before
  // Still for 160 ms first: the same knocks are a pat.
  feed(g, t, 2100, 0, 0, 1000);
  for (int i = 0; i < 5; ++i) feed(g, t, 20, 0, 0, int16_t(i % 2 ? 1250 : 1150));
  feed(g, t, 160, 0, 0, 1000);
  TEST_ASSERT_EQUAL(Motion::DoubleTap, feed2(g, t, 1200, 1200, 200));
}

// The trace names each decision, so the limits can be tuned from real knocks on the board.
static void test_tap_trace_notes() {
  using pet::TapNote;
  MotionGestures g;
  uint32_t t = 1000;
  feed(g, t, 300, 0, 0, 1000);
  feed(g, t, 20, 0, 0, 1600);
  TEST_ASSERT_EQUAL(int(TapNote::Knock), int(g.tapTrace().note));
  TEST_ASSERT_EQUAL_INT16(600, g.tapTrace().jolt);
  feed(g, t, 200, 0, 0, 1000);
  feed(g, t, 20, 0, 0, 1500);
  TEST_ASSERT_EQUAL(int(TapNote::Second), int(g.tapTrace().note));
  TEST_ASSERT_EQUAL_UINT16(220, g.tapTrace().ms);  // since the first tap began
  TEST_ASSERT_EQUAL(Motion::DoubleTap, feed(g, t, 560, 0, 0, 1000));
  TEST_ASSERT_EQUAL(int(TapNote::Pat), int(g.tapTrace().note));
  const uint16_t seq = g.tapTrace().seq;
  feed(g, t, 20, 0, 0, 1600);  // in the cooldown
  TEST_ASSERT_EQUAL(int(TapNote::Paused), int(g.tapTrace().note));
  TEST_ASSERT_EQUAL('c', g.tapTrace().why);
  TEST_ASSERT_TRUE(g.tapTrace().seq != seq);
  feed(g, t, 2500, 0, 0, 1000);
  feed(g, t, 20, 0, 0, 1600);
  feed(g, t, 40, 0, 0, 1000);  // ringing: a second jolt 40 ms later
  feed(g, t, 20, 0, 0, 1600);
  TEST_ASSERT_EQUAL(int(TapNote::TooSoon), int(g.tapTrace().note));
  feed(g, t, 600, 0, 0, 1000);
  feed(g, t, 20, 0, 0, 1600);
  TEST_ASSERT_EQUAL(int(TapNote::Knock), int(g.tapTrace().note));
  feed(g, t, 600, 0, 0, 1000);
  TEST_ASSERT_EQUAL(int(TapNote::NoSecond), int(g.tapTrace().note));
}

void run_motion_tap_tests() {
  UnitySetTestFile(__FILE__);
  RUN_TEST(test_double_tap_flat_tilted_and_cooldown);
  RUN_TEST(test_double_tap_calibrated_axes);
  RUN_TEST(test_double_tap_negatives_and_lockout);
  RUN_TEST(test_pat_pat_any_side_without_setup);
  RUN_TEST(test_pat_pat_not_from_walking_or_settling);
  RUN_TEST(test_pat_pat_firm_knocks);
  RUN_TEST(test_pat_pat_real_knock_shapes);
  RUN_TEST(test_pat_pat_review_cases);
  RUN_TEST(test_pat_pat_starts_from_stillness);
  RUN_TEST(test_tap_trace_notes);
}
