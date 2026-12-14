#include <unity.h>

#include <array>
#include <cstdint>

#include "game_echo.h"
#include "games_suites.h"
#include "pcg32.h"

namespace {

using pet::Button;
using pet::games::EchoGame;
using pet::games::GameOutcome;
using pet::games::PressKind;

void waitForEchoTurn(EchoGame& g, uint32_t& now) {
  int guard = 0;
  while (g.phase() == 0 && guard++ < 200) {
    now += 100u;
    g.step(now);
  }
  TEST_ASSERT_EQUAL_INT(1, g.phase());
  TEST_ASSERT_EQUAL_INT(-1, g.litStone());
}

void test_echo_motif_seed_and_win_at_length_5() {
  pet::Pcg32 rng(10u, 20u);
  EchoGame g;
  uint32_t now = 1000u;
  const std::array<uint8_t, 5> motif = {3, 1, 2, 0, 2};  // mod 3 -> {0, 1, 2, 0, 2}
  g.start(now, motif, rng);
  TEST_ASSERT_EQUAL_UINT8(0, g.stoneAt(0));
  TEST_ASSERT_EQUAL_UINT8(1, g.stoneAt(1));
  TEST_ASSERT_EQUAL_UINT8(2, g.stoneAt(2));

  // Clear lengths 3, 4, and 5 (best becomes 5 -> winning threshold), then miss on length 6
  for (int targetLen = 3; targetLen <= 5; ++targetLen) {
    waitForEchoTurn(g, now);
    TEST_ASSERT_EQUAL_INT(targetLen, g.length());
    for (int i = 0; i < targetLen; ++i) {
      g.onButton(Button(g.stoneAt(i)), PressKind::Short, now);
      now += 300u;
      g.step(now);
    }
    TEST_ASSERT_EQUAL_INT(2, g.phase());
    now += 950u;
    GameOutcome mid = g.step(now);
    TEST_ASSERT_FALSE(mid.finished);
  }
  TEST_ASSERT_EQUAL_INT(5, g.best());

  waitForEchoTurn(g, now);
  uint8_t wrong = uint8_t((g.stoneAt(0) + 1) % 3);
  g.onButton(Button(wrong), PressKind::Short, now);
  TEST_ASSERT_EQUAL_INT(2, g.phase());
  TEST_ASSERT_FALSE(g.roundOk());
  now += 1250u;
  GameOutcome out = g.step(now);
  TEST_ASSERT_TRUE(out.finished);
  TEST_ASSERT_TRUE(out.won);
  TEST_ASSERT_EQUAL_UINT16(5u, out.score);
}

void test_echo_early_miss_at_length_3_loses() {
  pet::Pcg32 rng(1u, 1u);
  EchoGame g;
  uint32_t now = 500u;
  g.start(now, {0, 0, 0, 0, 0}, rng);
  waitForEchoTurn(g, now);
  g.onButton(Button::Mid, PressKind::Short, now);  // expected Left (0)
  now += 1250u;
  GameOutcome out = g.step(now);
  TEST_ASSERT_TRUE(out.finished);
  TEST_ASSERT_FALSE(out.won);
  TEST_ASSERT_EQUAL_UINT16(0u, out.score);
}

void test_echo_clears_length_9_and_handles_uint32_wraparound() {
  pet::Pcg32 rng(77u, 99u);
  EchoGame g;
  uint32_t now = UINT32_MAX - 500u;
  const std::array<uint8_t, 5> motif = {0, 1, 2, 1, 0};
  g.start(now, motif, rng);

  GameOutcome out;
  for (int targetLen = 3; targetLen <= 9; ++targetLen) {
    waitForEchoTurn(g, now);
    TEST_ASSERT_EQUAL_INT(targetLen, g.length());
    for (int i = 0; i < targetLen; ++i) {
      g.onButton(Button(g.stoneAt(i)), PressKind::Short, now);
      now += 300u;
      g.step(now);
    }
    TEST_ASSERT_EQUAL_INT(2, g.phase());
    now += 950u;
    out = g.step(now);
    if (targetLen < 9) TEST_ASSERT_FALSE(out.finished);
  }
  TEST_ASSERT_TRUE(out.finished);
  TEST_ASSERT_TRUE(out.won);
  TEST_ASSERT_EQUAL_UINT16(9u, out.score);
  TEST_ASSERT_EQUAL_INT(3, g.phase());
}

}  // namespace

void run_echo_tests() {
  UnitySetTestFile(__FILE__);
  RUN_TEST(test_echo_motif_seed_and_win_at_length_5);
  RUN_TEST(test_echo_early_miss_at_length_3_loses);
  RUN_TEST(test_echo_clears_length_9_and_handles_uint32_wraparound);
}
