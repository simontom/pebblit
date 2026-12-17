#include <unity.h>

#include <cstdint>

#include "game_lift.h"
#include "games_suites.h"

namespace {

using pet::Button;
using pet::games::GameOutcome;
using pet::games::LiftGame;
using pet::games::PressKind;

void test_lift_hits_green_zone_on_button_down_and_wins() {
  LiftGame g;
  uint32_t now = 2000u;
  g.start(now);

  // Round 0: period = 1700 ms, zoneHalf = 14, meter reaches 65 at t = 553 ms
  // Short release must be ignored; Down triggers the lift
  g.onButton(Button::Mid, PressKind::Short, now + 553u);
  TEST_ASSERT_EQUAL_INT(0, g.phase());

  g.onButton(Button::Mid, PressKind::Down, now + 553u);
  TEST_ASSERT_EQUAL_INT(1, g.phase());
  TEST_ASSERT_TRUE(g.roundOk());
  TEST_ASSERT_EQUAL_INT(1, g.lifted());

  now += 553u + 1300u;
  TEST_ASSERT_FALSE(g.step(now).finished);
  TEST_ASSERT_EQUAL_INT(1, g.round());

  // Round 1: period = 1450 ms, meter = 0 at t = 0 -> miss
  g.onButton(Button::Mid, PressKind::Down, now);
  TEST_ASSERT_FALSE(g.roundOk());
  now += 1300u;
  TEST_ASSERT_FALSE(g.step(now).finished);

  // Round 2: period = 1200 ms, meter = 65 at t = 390 ms -> hit (2/3 wins)
  g.onButton(Button::Mid, PressKind::Down, now + 390u);
  TEST_ASSERT_TRUE(g.roundOk());
  now += 390u + 1300u;
  GameOutcome out = g.step(now);
  TEST_ASSERT_TRUE(out.finished);
  TEST_ASSERT_TRUE(out.won);
  TEST_ASSERT_TRUE(out.workout);
  TEST_ASSERT_EQUAL_UINT16(2u, out.score);
}

void test_lift_one_of_three_loses() {
  LiftGame g;
  uint32_t now = 1000u;
  g.start(now);

  // Round 0: hit at 553 ms
  g.onButton(Button::Mid, PressKind::Down, now + 553u);
  TEST_ASSERT_TRUE(g.roundOk());
  now += 553u + 1300u;
  TEST_ASSERT_FALSE(g.step(now).finished);

  // Round 1: miss at 0 ms
  g.onButton(Button::Mid, PressKind::Down, now);
  TEST_ASSERT_FALSE(g.roundOk());
  now += 1300u;
  TEST_ASSERT_FALSE(g.step(now).finished);

  // Round 2: miss at 0 ms (1/3 -> loses)
  g.onButton(Button::Mid, PressKind::Down, now);
  TEST_ASSERT_FALSE(g.roundOk());
  now += 1300u;
  GameOutcome out = g.step(now);
  TEST_ASSERT_TRUE(out.finished);
  TEST_ASSERT_FALSE(out.won);
  TEST_ASSERT_TRUE(out.workout);
  TEST_ASSERT_EQUAL_UINT16(1u, out.score);
}

void test_lift_tighter_zone_rejects_outer_edge() {
  LiftGame g;
  uint32_t now = 1000u;
  g.start(now);
  TEST_ASSERT_EQUAL_UINT32(1700u, g.periodMs());
  TEST_ASSERT_EQUAL_INT(14, g.zoneHalf());

  // At t = 680 ms, meter = 680 * 200 / 1700 = 80 (> 65 + 14 = 79 -> miss)
  g.onButton(Button::Mid, PressKind::Down, now + 680u);
  TEST_ASSERT_EQUAL_INT(80, g.meter());
  TEST_ASSERT_FALSE(g.roundOk());
}

void test_lift_abort_via_right_back_or_mid_long() {
  LiftGame g;
  uint32_t now = 1000u;
  g.start(now);

  // Right short in phase 0 ("Back") aborts without playing
  g.onButton(Button::Right, PressKind::Short, now + 100u);
  GameOutcome out = g.step(now + 100u);
  TEST_ASSERT_TRUE(out.aborted);
  TEST_ASSERT_FALSE(out.finished);
  TEST_ASSERT_EQUAL_INT(2, g.phase());

  // Mid long also aborts (even during phase 1 hold)
  g.start(now);
  g.onButton(Button::Mid, PressKind::Down, now + 553u);
  TEST_ASSERT_EQUAL_INT(1, g.phase());
  g.onButton(Button::Mid, PressKind::Long, now + 1153u);
  out = g.step(now + 1153u);
  TEST_ASSERT_TRUE(out.aborted);
  TEST_ASSERT_FALSE(out.finished);
}

void test_lift_uint32_wraparound_near_max() {
  LiftGame g;
  uint32_t now = UINT32_MAX - 500u;
  g.start(now);

  // Round 0: t + 553 wraps past UINT32_MAX; meter must still compute 65
  now += 553u;
  g.step(now);
  TEST_ASSERT_EQUAL_INT(65, g.meter());
  g.onButton(Button::Mid, PressKind::Down, now);
  TEST_ASSERT_TRUE(g.roundOk());
  now += 1300u;
  TEST_ASSERT_FALSE(g.step(now).finished);
  TEST_ASSERT_EQUAL_INT(1, g.round());

  // Round 1: hit at 65 * 1450 / 200 = 472 ms -> meter = 65
  now += 472u;
  g.onButton(Button::Mid, PressKind::Down, now);
  TEST_ASSERT_TRUE(g.roundOk());
  now += 1300u;
  TEST_ASSERT_FALSE(g.step(now).finished);

  // Round 2: miss at 0 ms -> 2/3 still wins
  g.onButton(Button::Mid, PressKind::Down, now);
  TEST_ASSERT_FALSE(g.roundOk());
  now += 1300u;
  GameOutcome out = g.step(now);
  TEST_ASSERT_TRUE(out.finished);
  TEST_ASSERT_TRUE(out.won);
  TEST_ASSERT_EQUAL_UINT16(2u, out.score);
}

}  // namespace

void run_lift_tests() {
  UnitySetTestFile(__FILE__);
  RUN_TEST(test_lift_hits_green_zone_on_button_down_and_wins);
  RUN_TEST(test_lift_one_of_three_loses);
  RUN_TEST(test_lift_tighter_zone_rejects_outer_edge);
  RUN_TEST(test_lift_abort_via_right_back_or_mid_long);
  RUN_TEST(test_lift_uint32_wraparound_near_max);
}
