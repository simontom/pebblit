#include <unity.h>

#include <cstdint>

#include "game_skip.h"
#include "games_suites.h"
#include "pcg32.h"

namespace {

using pet::Button;
using pet::games::GameOutcome;
using pet::games::PressKind;
using pet::games::SkipGame;

struct FixedRng : pet::IRng {
  uint32_t val = 12;  // next() returns 25 + val >= threshold, so below(25) == val (12 => wind 0, target 50)
  uint32_t next() override { return 25u + val; }
};

uint32_t timeForMeter(uint32_t periodMs, int meter) {
  return (uint32_t(meter) * periodMs + 100u) / 200u;
}

void test_skip_sweet_spot_hits_yield_15_and_win() {
  SkipGame g;
  pet::Pcg32 rng;
  rng.seed_(12345u, 67890u);
  uint32_t now = 1000u;
  g.start(now, rng);

  for (int r = 0; r < SkipGame::kThrows; ++r) {
    TEST_ASSERT_EQUAL_INT(r, g.round());
    TEST_ASSERT_EQUAL_INT(0, g.phase());
    TEST_ASSERT_TRUE(g.wind() >= -12 && g.wind() <= 12);
    TEST_ASSERT_EQUAL_INT(50 + int(g.wind()), g.target());

    uint32_t hitDt = timeForMeter(g.periodMs(), g.target());
    now += hitDt;
    // Short press must be ignored; Down throws
    GameOutcome ignored = g.onButton(Button::Mid, PressKind::Short, now);
    TEST_ASSERT_FALSE(ignored.finished);
    TEST_ASSERT_FALSE(ignored.aborted);
    TEST_ASSERT_EQUAL_INT(0, g.phase());

    GameOutcome thrown = g.onButton(Button::Mid, PressKind::Down, now);
    TEST_ASSERT_FALSE(thrown.finished);
    TEST_ASSERT_FALSE(thrown.aborted);
    TEST_ASSERT_EQUAL_INT(1, g.phase());
    TEST_ASSERT_EQUAL_INT(5, g.lastSkips());
    TEST_ASSERT_EQUAL_INT((r + 1) * 5, g.totalSkips());

    uint32_t dur = 600u + 5u * 280u;
    now += dur - 1u;
    TEST_ASSERT_FALSE(g.step(now, rng).finished);
    TEST_ASSERT_EQUAL_INT(1, g.phase());

    now += 1u;
    GameOutcome out = g.step(now, rng);
    if (r < SkipGame::kThrows - 1) {
      TEST_ASSERT_FALSE(out.finished);
      TEST_ASSERT_EQUAL_INT(0, g.phase());
    } else {
      TEST_ASSERT_TRUE(out.finished);
      TEST_ASSERT_TRUE(out.won);
      TEST_ASSERT_FALSE(out.workout);
      TEST_ASSERT_EQUAL_UINT16(15u, out.score);
      TEST_ASSERT_EQUAL(pet::Game::Skip, out.game);
    }
  }
}

void test_skip_win_threshold_5_loses_6_wins() {
  FixedRng rng;
  rng.val = 12;  // wind = 0, target = 50 on every throw

  // Case A: 5 total skips (2 + 2 + 1) -> loses
  {
    SkipGame g;
    uint32_t now = 500u;
    g.start(now, rng);
    const int errs[3] = {20, 20, 25};  // -> 2, 2, 1 skips (total 5)
    GameOutcome finalOut;
    for (int r = 0; r < 3; ++r) {
      now += timeForMeter(g.periodMs(), g.target() - errs[r]);
      g.onButton(Button::Mid, PressKind::Down, now);
      now += 600u + uint32_t(g.lastSkips()) * 280u;
      finalOut = g.step(now, rng);
    }
    TEST_ASSERT_TRUE(finalOut.finished);
    TEST_ASSERT_FALSE(finalOut.won);
    TEST_ASSERT_EQUAL_UINT16(5u, finalOut.score);
  }

  // Case B: 6 total skips (2 + 2 + 2) -> wins
  {
    SkipGame g;
    uint32_t now = 500u;
    g.start(now, rng);
    GameOutcome finalOut;
    for (int r = 0; r < 3; ++r) {
      now += timeForMeter(g.periodMs(), g.target() - 20);  // err = 20 -> 2 skips
      g.onButton(Button::Mid, PressKind::Down, now);
      TEST_ASSERT_EQUAL_INT(2, g.lastSkips());
      now += 600u + uint32_t(g.lastSkips()) * 280u;
      finalOut = g.step(now, rng);
    }
    TEST_ASSERT_TRUE(finalOut.finished);
    TEST_ASSERT_TRUE(finalOut.won);
    TEST_ASSERT_EQUAL_UINT16(6u, finalOut.score);
  }
}

void test_skip_mid_long_aborts() {
  SkipGame g;
  FixedRng rng;
  uint32_t now = 2000u;
  g.start(now, rng);

  // Score 5 on first throw, then abort mid-game
  now += timeForMeter(g.periodMs(), g.target());
  g.onButton(Button::Mid, PressKind::Down, now);
  TEST_ASSERT_EQUAL_INT(5, g.totalSkips());

  GameOutcome abortOut = g.onButton(Button::Mid, PressKind::Long, now + 100u);
  TEST_ASSERT_TRUE(abortOut.aborted);
  TEST_ASSERT_FALSE(abortOut.finished);
  TEST_ASSERT_FALSE(abortOut.won);
  TEST_ASSERT_EQUAL(pet::Game::Skip, abortOut.game);
  TEST_ASSERT_EQUAL_UINT16(5u, abortOut.score);
  // Completed/aborted game ignores subsequent button presses
  TEST_ASSERT_FALSE(g.onButton(Button::Mid, PressKind::Long, now + 200u).aborted);
}

void test_skip_right_short_aborts_cleanly_from_aim() {
  SkipGame g;
  FixedRng rng;
  rng.val = 12;
  g.start(500u, rng);
  GameOutcome out = g.onButton(Button::Right, PressKind::Short, 600u);
  TEST_ASSERT_TRUE(out.aborted);
  TEST_ASSERT_FALSE(out.finished);
  TEST_ASSERT_EQUAL_UINT16(0u, out.score);
  TEST_ASSERT_EQUAL_INT(2, g.phase());
}

void test_skip_uint32_wraparound_near_max() {
  SkipGame g;
  FixedRng rng;
  rng.val = 12;  // target = 50
  uint32_t now = UINT32_MAX - 300u;
  g.start(now, rng);

  // Round 0: period 1800ms, target 50 -> dt = 450ms wraps past UINT32_MAX
  now += 450u;
  g.step(now, rng);
  TEST_ASSERT_EQUAL_INT(50, g.meter());
  g.onButton(Button::Mid, PressKind::Down, now);
  TEST_ASSERT_EQUAL_INT(5, g.lastSkips());
  TEST_ASSERT_EQUAL_UINT32(0u, g.throwElapsedMs(now));
  TEST_ASSERT_EQUAL_UINT32(250u, g.throwElapsedMs(now + 250u));

  // Finish remaining throws across wrapped timeline
  now += 600u + 5u * 280u;
  TEST_ASSERT_FALSE(g.step(now, rng).finished);
  TEST_ASSERT_EQUAL_INT(1, g.round());

  now += timeForMeter(g.periodMs(), g.target());
  g.onButton(Button::Mid, PressKind::Down, now);
  now += 600u + uint32_t(g.lastSkips()) * 280u;
  TEST_ASSERT_FALSE(g.step(now, rng).finished);
  TEST_ASSERT_EQUAL_INT(2, g.round());

  now += timeForMeter(g.periodMs(), g.target());
  g.onButton(Button::Mid, PressKind::Down, now);
  now += 600u + uint32_t(g.lastSkips()) * 280u;
  GameOutcome out = g.step(now, rng);
  TEST_ASSERT_TRUE(out.finished);
  TEST_ASSERT_TRUE(out.won);
  TEST_ASSERT_EQUAL_UINT16(15u, out.score);
}

}  // namespace

void run_skip_game_tests() {
  UnitySetTestFile(__FILE__);
  RUN_TEST(test_skip_sweet_spot_hits_yield_15_and_win);
  RUN_TEST(test_skip_win_threshold_5_loses_6_wins);
  RUN_TEST(test_skip_mid_long_aborts);
  RUN_TEST(test_skip_right_short_aborts_cleanly_from_aim);
  RUN_TEST(test_skip_uint32_wraparound_near_max);
}
