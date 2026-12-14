#include <unity.h>

#include <cstdint>

#include "game_drip.h"
#include "games_suites.h"
#include "pcg32.h"

namespace {

using pet::Button;
using pet::games::ContinuousInput;
using pet::games::DripGame;
using pet::games::GameOutcome;
using pet::games::PressKind;

void test_drip_button_and_tilt_clamp_bounds_and_abort() {
  pet::Pcg32 rng(7u, 11u);
  DripGame g;
  uint32_t now = 1000u;
  g.start(now);

  ContinuousInput left;
  left.leftHeld = true;
  for (int i = 0; i < 60; ++i) {
    now += 40u;
    g.step(now, left, rng);
  }
  TEST_ASSERT_FLOAT_WITHIN(0.01f, 12.0f, g.playerX());

  ContinuousInput tiltRight;
  tiltRight.hasTilt = true;
  tiltRight.tiltNorm = 1.0f;
  for (int i = 0; i < 60; ++i) {
    now += 40u;
    g.step(now, tiltRight, rng);
  }
  TEST_ASSERT_FLOAT_WITHIN(0.01f, 68.0f, g.playerX());

  // M+Long aborts immediately without marking finished
  g.onButton(Button::Mid, PressKind::Long, now);
  GameOutcome aborted = g.step(now + 40u, ContinuousInput{}, rng);
  TEST_ASSERT_TRUE(aborted.aborted);
  TEST_ASSERT_FALSE(aborted.finished);
}

void test_drip_completes_after_30_seconds_deterministically() {
  pet::Pcg32 rngA(55u, 99u), rngB(55u, 99u);
  DripGame a, b;
  a.start(0u);
  b.start(0u);

  GameOutcome outA, outB;
  // Step A at 40 ms intervals and B at 80 ms intervals: fixed-timestep physics must match identically!
  for (uint32_t t = 40u; t <= DripGame::kDurationMs; t += 40u) {
    ContinuousInput in;
    in.rightHeld = (t <= 800u);
    outA = a.step(t, in, rngA);
  }
  for (uint32_t t = 80u; t <= DripGame::kDurationMs; t += 80u) {
    ContinuousInput in;
    in.rightHeld = (t <= 800u);
    outB = b.step(t, in, rngB);
  }
  TEST_ASSERT_TRUE(outA.finished);
  TEST_ASSERT_TRUE(outB.finished);
  TEST_ASSERT_EQUAL_UINT16(outA.score, outB.score);
}

void test_drip_uint32_wraparound_near_max() {
  pet::Pcg32 rng(17u, 29u);
  DripGame g;
  uint32_t start = UINT32_MAX - 1000u;
  g.start(start);
  TEST_ASSERT_EQUAL_UINT32(30u, g.remainingSec(start));

  GameOutcome out;
  for (uint32_t elapsed = 40u; elapsed <= DripGame::kDurationMs; elapsed += 40u) {
    out = g.step(start + elapsed, ContinuousInput{}, rng);
  }
  TEST_ASSERT_TRUE(out.finished);
  TEST_ASSERT_FALSE(out.aborted);
  TEST_ASSERT_EQUAL_UINT32(0u, g.remainingSec(start + DripGame::kDurationMs));
}

}  // namespace

void run_drip_tests() {
  UnitySetTestFile(__FILE__);
  RUN_TEST(test_drip_button_and_tilt_clamp_bounds_and_abort);
  RUN_TEST(test_drip_completes_after_30_seconds_deterministically);
  RUN_TEST(test_drip_uint32_wraparound_near_max);
}
