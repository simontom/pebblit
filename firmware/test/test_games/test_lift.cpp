#include <unity.h>

#include <cstdint>

#include "game_lift.h"
#include "games_suites.h"

namespace {

using pet::Button;
using pet::games::GameOutcome;
using pet::games::LiftGame;
using pet::games::PressKind;

// Time from the start of an aim phase until the marker reaches the zone centre (65) for the current tier.
uint32_t hitDelay(const LiftGame& g) { return 65u * g.periodMs() / 200u; }

// Lifts once in the green zone and waits out the pose; returns the time the next aim phase starts.
uint32_t liftOnce(LiftGame& g, uint32_t now) {
  now += hitDelay(g);
  g.onButton(Button::Mid, PressKind::Down, now);
  TEST_ASSERT_TRUE(g.lastOk());
  now += LiftGame::kLiftHoldMs;
  g.step(now);
  TEST_ASSERT_EQUAL_INT(0, g.phase());
  return now;
}

void test_lift_hits_green_zone_on_button_down() {
  LiftGame g;
  uint32_t now = 2000u;
  g.start(now);
  TEST_ASSERT_EQUAL_UINT32(1700u, g.periodMs());
  TEST_ASSERT_EQUAL_INT(14, g.zoneHalf());

  // A short release is ignored; the lift counts the moment the button goes down (65 at t = 553 ms)
  g.onButton(Button::Mid, PressKind::Short, now + 553u);
  TEST_ASSERT_EQUAL_INT(0, g.phase());
  g.onButton(Button::Mid, PressKind::Down, now + 553u);
  TEST_ASSERT_EQUAL_INT(1, g.phase());
  TEST_ASSERT_TRUE(g.lastOk());
  TEST_ASSERT_EQUAL_INT(1, g.lifted());

  // Further presses during the pose do nothing; the aim phase returns after kLiftHoldMs
  g.onButton(Button::Mid, PressKind::Down, now + 600u);
  TEST_ASSERT_EQUAL_INT(1, g.lifted());
  g.step(now + 553u + LiftGame::kLiftHoldMs - 1u);
  TEST_ASSERT_EQUAL_INT(1, g.phase());
  g.step(now + 553u + LiftGame::kLiftHoldMs);
  TEST_ASSERT_EQUAL_INT(0, g.phase());
}

void test_lift_miss_holds_longer_and_scores_nothing() {
  LiftGame g;
  uint32_t now = 1000u;
  g.start(now);

  g.onButton(Button::Mid, PressKind::Down, now);  // meter 0: miss
  TEST_ASSERT_FALSE(g.lastOk());
  TEST_ASSERT_EQUAL_INT(0, g.lifted());
  g.step(now + LiftGame::kLiftHoldMs);
  TEST_ASSERT_EQUAL_INT(1, g.phase());  // still wobbling
  g.step(now + LiftGame::kMissHoldMs);
  TEST_ASSERT_EQUAL_INT(0, g.phase());
}

void test_lift_tighter_zone_rejects_outer_edge() {
  LiftGame g;
  uint32_t now = 1000u;
  g.start(now);

  // At t = 680 ms, meter = 680 * 200 / 1700 = 80 (> 65 + 14 = 79 -> miss)
  g.onButton(Button::Mid, PressKind::Down, now + 680u);
  TEST_ASSERT_EQUAL_INT(80, g.meter());
  TEST_ASSERT_FALSE(g.lastOk());
}

void test_lift_weight_grows_with_lifts() {
  LiftGame g;
  uint32_t now = 1000u;
  g.start(now);
  for (int i = 0; i < LiftGame::kPebbleAt; ++i) {
    TEST_ASSERT_EQUAL_INT(0, g.tier());
    now = liftOnce(g, now);
  }
  TEST_ASSERT_EQUAL_INT(1, g.tier());  // pebble
  TEST_ASSERT_EQUAL_UINT32(1450u, g.periodMs());
  TEST_ASSERT_EQUAL_INT(11, g.zoneHalf());
  for (int i = LiftGame::kPebbleAt; i < LiftGame::kStoneAt; ++i) now = liftOnce(g, now);
  TEST_ASSERT_EQUAL_INT(2, g.tier());  // river stone
  TEST_ASSERT_EQUAL_UINT32(1200u, g.periodMs());
  TEST_ASSERT_EQUAL_INT(8, g.zoneHalf());
  TEST_ASSERT_TRUE(now - 1000u < LiftGame::kDurationMs);  // a steady player reaches the stone in time
}

void test_lift_round_ends_after_30_s_and_wins_at_12() {
  LiftGame g;
  const uint32_t t0 = 1000u;
  uint32_t now = t0;
  g.start(now);
  TEST_ASSERT_EQUAL_UINT32(30u, g.remainingSec(now));
  for (int i = 0; i < LiftGame::kWinLifts; ++i) now = liftOnce(g, now);

  GameOutcome out = g.step(t0 + LiftGame::kDurationMs - 1u);
  TEST_ASSERT_FALSE(out.finished);
  TEST_ASSERT_EQUAL_UINT32(1u, g.remainingSec(t0 + LiftGame::kDurationMs - 1u));
  out = g.step(t0 + LiftGame::kDurationMs);
  TEST_ASSERT_TRUE(out.finished);
  TEST_ASSERT_TRUE(out.won);
  TEST_ASSERT_TRUE(out.workout);
  TEST_ASSERT_EQUAL_UINT16(uint16_t(LiftGame::kWinLifts), out.score);
  TEST_ASSERT_EQUAL_INT(2, g.phase());
  TEST_ASSERT_EQUAL_UINT32(0u, g.remainingSec(t0 + LiftGame::kDurationMs));
}

void test_lift_fewer_than_12_loses_and_late_press_is_ignored() {
  LiftGame g;
  const uint32_t t0 = 1000u;
  uint32_t now = t0;
  g.start(now);
  for (int i = 0; i < LiftGame::kWinLifts - 1; ++i) now = liftOnce(g, now);

  g.onButton(Button::Mid, PressKind::Down, t0 + LiftGame::kDurationMs);  // time is up: no lift
  TEST_ASSERT_EQUAL_INT(0, g.phase());
  GameOutcome out = g.step(t0 + LiftGame::kDurationMs);
  TEST_ASSERT_TRUE(out.finished);
  TEST_ASSERT_FALSE(out.won);
  TEST_ASSERT_EQUAL_UINT16(uint16_t(LiftGame::kWinLifts - 1), out.score);
}

void test_lift_pressed_in_time_finishes_its_pose_and_counts() {
  LiftGame g;
  const uint32_t t0 = 1000u;
  g.start(t0);
  // The marker keeps swinging while nobody presses: it is at 65 again 17 periods + 553 ms in (29 453 ms),
  // so this lift is pressed 547 ms before the deadline and its pose ends 53 ms after it.
  const uint32_t press = t0 + 17u * 1700u + 553u;
  g.onButton(Button::Mid, PressKind::Down, press);
  TEST_ASSERT_TRUE(g.lastOk());
  TEST_ASSERT_FALSE(g.step(t0 + LiftGame::kDurationMs).finished);  // still in the pose
  TEST_ASSERT_FALSE(g.step(press + LiftGame::kLiftHoldMs - 1u).finished);
  GameOutcome out = g.step(press + LiftGame::kLiftHoldMs);
  TEST_ASSERT_TRUE(out.finished);
  TEST_ASSERT_EQUAL_UINT16(1u, out.score);  // the last lift counts
}

void test_lift_remaining_seconds_round_up() {
  LiftGame g;
  g.start(5000u);
  TEST_ASSERT_EQUAL_UINT32(30u, g.remainingSec(5000u + 999u));
  TEST_ASSERT_EQUAL_UINT32(29u, g.remainingSec(5000u + 1000u));
  TEST_ASSERT_EQUAL_UINT32(1u, g.remainingSec(5000u + LiftGame::kDurationMs - 1u));
}

void test_lift_weight_switches_after_the_pose() {
  LiftGame g;
  uint32_t now = 1000u;
  g.start(now);
  for (int i = 0; i < LiftGame::kPebbleAt - 1; ++i) now = liftOnce(g, now);
  now += hitDelay(g);
  g.onButton(Button::Mid, PressKind::Down, now);  // the 5th lift, still an acorn
  TEST_ASSERT_EQUAL_INT(LiftGame::kPebbleAt, g.lifted());
  TEST_ASSERT_EQUAL_INT(0, g.tier());
  TEST_ASSERT_EQUAL_INT(14, g.zoneHalf());
  g.step(now + LiftGame::kLiftHoldMs);
  TEST_ASSERT_EQUAL_INT(1, g.tier());  // the pebble comes with the next aim
}

void test_lift_abort_via_right_back_or_mid_long_before_lifting() {
  LiftGame g;
  uint32_t now = 1000u;
  g.start(now);

  // Right short in phase 0 ("Back") aborts without playing
  g.onButton(Button::Right, PressKind::Short, now + 100u);
  GameOutcome out = g.step(now + 100u);
  TEST_ASSERT_TRUE(out.aborted);
  TEST_ASSERT_FALSE(out.finished);
  TEST_ASSERT_EQUAL_INT(2, g.phase());

  // Mid long also aborts before the first lift
  g.start(now);
  g.onButton(Button::Mid, PressKind::Down, now + 100u);  // a miss: no lift yet
  g.onButton(Button::Mid, PressKind::Long, now + 700u);
  out = g.step(now + 700u);
  TEST_ASSERT_TRUE(out.aborted);

  // ...but never throws a round with lifts away (holding MIDDLE after a lift)
  g.start(now);
  g.onButton(Button::Mid, PressKind::Down, now + 553u);
  TEST_ASSERT_TRUE(g.lastOk());
  g.onButton(Button::Mid, PressKind::Long, now + 1153u);
  out = g.step(now + 1153u);
  TEST_ASSERT_FALSE(out.aborted);
  TEST_ASSERT_EQUAL_INT(1, g.lifted());
  // RIGHT ("Back") while aiming still quits
  g.step(now + 553u + LiftGame::kLiftHoldMs);
  g.onButton(Button::Right, PressKind::Short, now + 1200u);
  TEST_ASSERT_TRUE(g.step(now + 1200u).aborted);
}

void test_lift_uint32_wraparound_near_max() {
  LiftGame g;
  const uint32_t t0 = UINT32_MAX - 500u;
  uint32_t now = t0;
  g.start(now);

  // The aim phase and the round deadline both wrap past UINT32_MAX
  now += 553u;
  g.step(now);
  TEST_ASSERT_EQUAL_INT(65, g.meter());
  g.onButton(Button::Mid, PressKind::Down, now);
  TEST_ASSERT_TRUE(g.lastOk());
  now += LiftGame::kLiftHoldMs;
  TEST_ASSERT_FALSE(g.step(now).finished);
  TEST_ASSERT_EQUAL_INT(0, g.phase());
  TEST_ASSERT_TRUE(g.remainingSec(now) > 25u);

  GameOutcome out = g.step(t0 + LiftGame::kDurationMs);
  TEST_ASSERT_TRUE(out.finished);
  TEST_ASSERT_EQUAL_UINT16(1u, out.score);
}

}  // namespace

void run_lift_tests() {
  UnitySetTestFile(__FILE__);
  RUN_TEST(test_lift_hits_green_zone_on_button_down);
  RUN_TEST(test_lift_miss_holds_longer_and_scores_nothing);
  RUN_TEST(test_lift_tighter_zone_rejects_outer_edge);
  RUN_TEST(test_lift_weight_grows_with_lifts);
  RUN_TEST(test_lift_round_ends_after_30_s_and_wins_at_12);
  RUN_TEST(test_lift_fewer_than_12_loses_and_late_press_is_ignored);
  RUN_TEST(test_lift_pressed_in_time_finishes_its_pose_and_counts);
  RUN_TEST(test_lift_remaining_seconds_round_up);
  RUN_TEST(test_lift_weight_switches_after_the_pose);
  RUN_TEST(test_lift_abort_via_right_back_or_mid_long_before_lifting);
  RUN_TEST(test_lift_uint32_wraparound_near_max);
}
