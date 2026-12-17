#include <cstdint>
#include <unity.h>

#include "game_leaves.h"
#include "games_suites.h"
#include "pcg32.h"

namespace {

using pet::Button;
using pet::games::GameOutcome;
using pet::games::LeavesGame;
using pet::games::PressKind;

void advanceLeavesToPick(LeavesGame& g, uint32_t& now, pet::IRng& rng) {
  TEST_ASSERT_EQUAL_INT(0, g.phase());
  // Ignore button taps during show/swap phases
  g.onButton(Button::Left, PressKind::Short, now + 100u);
  TEST_ASSERT_EQUAL_INT(0, g.phase());

  now += 1950u;  // > 1900 ms show phase -> enters swapping (phase 1)
  g.step(now, rng);
  TEST_ASSERT_EQUAL_INT(1, g.phase());

  int guard = 0;
  while (g.phase() == 1 && guard++ < 50) {
    now += 100u;
    g.step(now, rng);
  }
  TEST_ASSERT_EQUAL_INT(2, g.phase());
}

void test_leaves_three_correct_picks_win_with_score_3() {
  pet::Pcg32 rng(42u, 54u);
  LeavesGame g;
  uint32_t now = 1000u;
  g.start(now, rng);

  GameOutcome out;
  for (int r = 0; r < 3; ++r) {
    advanceLeavesToPick(g, now, rng);
    // Find which slot currently holds the hidden leaf
    int correctSlot = g.slotOfLeaf(g.hiddenLeaf());
    g.onButton(Button(correctSlot), PressKind::Short, now);
    TEST_ASSERT_EQUAL_INT(3, g.phase());
    now += 1550u;
    out = g.step(now, rng);
    if (r < 2) TEST_ASSERT_FALSE(out.finished);
  }
  TEST_ASSERT_TRUE(out.finished);
  TEST_ASSERT_TRUE(out.won);
  TEST_ASSERT_EQUAL_UINT16(3u, out.score);
  TEST_ASSERT_FALSE(out.workout);
}

void test_leaves_one_win_of_three_loses() {
  pet::Pcg32 rng(99u, 7u);
  LeavesGame g;
  uint32_t now = 5000u;
  g.start(now, rng);

  GameOutcome out;
  for (int r = 0; r < 3; ++r) {
    advanceLeavesToPick(g, now, rng);
    int correctSlot = g.slotOfLeaf(g.hiddenLeaf());
    int pickSlot = (r == 0) ? correctSlot : ((correctSlot + 1) % 3);
    g.onButton(Button(pickSlot), PressKind::Short, now);
    now += 1550u;
    out = g.step(now, rng);
  }
  TEST_ASSERT_TRUE(out.finished);
  TEST_ASSERT_FALSE(out.won);
  TEST_ASSERT_EQUAL_UINT16(1u, out.score);
}

void test_leaves_uint32_ms_wraparound() {
  pet::Pcg32 rng(123u, 456u);
  LeavesGame g;
  uint32_t now = UINT32_MAX - 2000u;
  g.start(now, rng);
  TEST_ASSERT_EQUAL_INT(0, g.phase());

  // Advance across show deadline near UINT32_MAX
  now += 1901u;  // UINT32_MAX - 99u
  g.step(now, rng);
  TEST_ASSERT_EQUAL_INT(1, g.phase());
  TEST_ASSERT_EQUAL_INT(0, g.swapProgressPermille(now - 10u));

  // Cross UINT32_MAX midway through the 480 ms first swap
  uint32_t midSwap = now + 240u;  // wraps past UINT32_MAX -> 140u
  TEST_ASSERT_EQUAL_INT(500, g.swapProgressPermille(midSwap));

  uint32_t afterSwap = now + 520u;
  TEST_ASSERT_EQUAL_INT(1000, g.swapProgressPermille(afterSwap));

  // Finish round 0 swaps and remaining 2 rounds across wrapped timestamps
  now = afterSwap;
  g.step(now, rng);
  int guard = 0;
  while (g.phase() == 1 && guard++ < 50) {
    now += 100u;
    g.step(now, rng);
  }
  TEST_ASSERT_EQUAL_INT(2, g.phase());

  GameOutcome out;
  for (int r = 0; r < 3; ++r) {
    if (r > 0) advanceLeavesToPick(g, now, rng);
    int correctSlot = g.slotOfLeaf(g.hiddenLeaf());
    g.onButton(Button(correctSlot), PressKind::Short, now);
    TEST_ASSERT_EQUAL_INT(3, g.phase());
    now += 1550u;
    out = g.step(now, rng);
    if (r < 2) TEST_ASSERT_FALSE(out.finished);
  }
  TEST_ASSERT_TRUE(out.finished);
  TEST_ASSERT_TRUE(out.won);
  TEST_ASSERT_EQUAL_UINT16(3u, out.score);
}

void test_leaves_abort_on_mid_long_before_playing() {
  pet::Pcg32 rng(11u, 22u);
  LeavesGame g;
  uint32_t now = 1000u;
  g.start(now, rng);
  TEST_ASSERT_EQUAL_INT(0, g.phase());
  g.onButton(Button::Mid, PressKind::Long, now + 200u);
  GameOutcome out = g.step(now + 200u, rng);
  TEST_ASSERT_TRUE(out.aborted);
  TEST_ASSERT_FALSE(out.finished);
  TEST_ASSERT_EQUAL_INT(4, g.phase());
}

}  // namespace

void run_leaves_tests() {
  UnitySetTestFile(__FILE__);
  RUN_TEST(test_leaves_three_correct_picks_win_with_score_3);
  RUN_TEST(test_leaves_one_win_of_three_loses);
  RUN_TEST(test_leaves_uint32_ms_wraparound);
  RUN_TEST(test_leaves_abort_on_mid_long_before_playing);
}
