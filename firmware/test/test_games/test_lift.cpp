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

  // Round 0: period = 2200 ms, meter reaches 65 at t = 65 * 2200 / 200 = 715 ms
  // Short release must be ignored; Down triggers the lift
  g.onButton(Button::Mid, PressKind::Short, now + 715u);
  TEST_ASSERT_EQUAL_INT(0, g.phase());

  g.onButton(Button::Mid, PressKind::Down, now + 715u);
  TEST_ASSERT_EQUAL_INT(1, g.phase());
  TEST_ASSERT_TRUE(g.roundOk());
  TEST_ASSERT_EQUAL_INT(1, g.lifted());

  now += 715u + 1300u;
  TEST_ASSERT_FALSE(g.step(now).finished);
  TEST_ASSERT_EQUAL_INT(1, g.round());

  // Round 1: period = 1900 ms, meter = 0 at t = 0 -> miss
  g.onButton(Button::Mid, PressKind::Down, now);
  TEST_ASSERT_FALSE(g.roundOk());
  now += 1300u;
  TEST_ASSERT_FALSE(g.step(now).finished);

  // Round 2: period = 1600 ms, meter = 65 at t = 65 * 1600 / 200 = 520 ms -> hit (2/3 wins)
  g.onButton(Button::Mid, PressKind::Down, now + 520u);
  TEST_ASSERT_TRUE(g.roundOk());
  now += 520u + 1300u;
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

  // Round 0: hit at 715 ms
  g.onButton(Button::Mid, PressKind::Down, now + 715u);
  TEST_ASSERT_TRUE(g.roundOk());
  now += 715u + 1300u;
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

void test_lift_uint32_wraparound_near_max() {
  LiftGame g;
  uint32_t now = UINT32_MAX - 500u;
  g.start(now);

  // Round 0: t + 715 wraps past UINT32_MAX; meter must still compute 65
  now += 715u;
  g.step(now);
  TEST_ASSERT_EQUAL_INT(65, g.meter());
  g.onButton(Button::Mid, PressKind::Down, now);
  TEST_ASSERT_TRUE(g.roundOk());
  now += 1300u;
  TEST_ASSERT_FALSE(g.step(now).finished);
  TEST_ASSERT_EQUAL_INT(1, g.round());

  // Round 1: hit at 65 * 1900 / 200 = 618 ms -> meter = 65 (618 * 200 / 1900 = 65)
  now += 618u;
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
  RUN_TEST(test_lift_uint32_wraparound_near_max);
}
