#include <unity.h>

#include <cstddef>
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

class ScriptedRng final : public pet::IRng {
 public:
  ScriptedRng(const uint32_t* seq, size_t len, uint32_t fallback = 1u)
      : seq_(seq), len_(len), fallback_(fallback) {}

  uint32_t next() override {
    if (idx_ < len_) return seq_[idx_++];
    return fallback_;
  }

 private:
  const uint32_t* seq_;
  size_t len_;
  size_t idx_ = 0;
  uint32_t fallback_;
};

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

void test_drip_catch_grit_collision_windows_and_stun_halves_speed() {
  // Spawn 1 (t=400): x=8+32=40, non-grit (1%4=1), vy=2 (3%3=0).
  // Spawn 2 (t=1080): x=8+32=40, grit (0%4=0), vy=2 (3%3=0).
  // Spawn 3+ (t>=1720): x=8+0=8, non-grit (1%4=1), vy=1 (1%3=1) -> misses player at x>=40.
  const uint32_t seq[] = {
      65u + 32u, 1u, 3u,
      65u + 32u, 0u, 3u,
      65u + 0u,  1u, 1u,
  };
  ScriptedRng rng(seq, sizeof(seq) / sizeof(seq[0]), 65u);

  DripGame g;
  g.start(0u);

  // Advance until first drop hits at t = 400 + 12*40 = 880 ms (y = 26).
  for (uint32_t t = 40u; t <= 880u; t += 40u) {
    g.step(t, ContinuousInput{}, rng);
  }
  TEST_ASSERT_EQUAL_INT(1, g.caught());
  TEST_ASSERT_EQUAL_INT(0, g.gritHits());
  TEST_ASSERT_TRUE(g.celebratingCatch(880u));
  TEST_ASSERT_TRUE(g.celebratingCatch(880u + 259u));
  TEST_ASSERT_FALSE(g.celebratingCatch(880u + 260u));
  TEST_ASSERT_FALSE(g.stunned(880u));

  // Advance until second (grit) drop hits at t = 1080 + 12*40 = 1560 ms (y = 26).
  for (uint32_t t = 920u; t <= 1560u; t += 40u) {
    g.step(t, ContinuousInput{}, rng);
  }
  TEST_ASSERT_EQUAL_INT(1, g.caught());
  TEST_ASSERT_EQUAL_INT(1, g.gritHits());
  TEST_ASSERT_TRUE(g.stunned(1560u));
  TEST_ASSERT_TRUE(g.stunned(1560u + 449u));
  TEST_ASSERT_FALSE(g.stunned(1560u + 450u));

  // While stunned (t = 1600), holding right moves at halved speed: 25 * 0.04 = 1.0 px.
  ContinuousInput right;
  right.rightHeld = true;
  float xBeforeStunMove = g.playerX();
  g.step(1600u, right, rng);
  TEST_ASSERT_FLOAT_WITHIN(0.01f, xBeforeStunMove + 1.0f, g.playerX());

  // Wait until stun expires (1560 + 450 = 2010 ms), then at t = 2040 move at full 50 * 0.04 = 2.0 px.
  for (uint32_t t = 1640u; t <= 2000u; t += 40u) {
    g.step(t, ContinuousInput{}, rng);
  }
  TEST_ASSERT_FALSE(g.stunned(2040u));
  float xBeforeNormalMove = g.playerX();
  g.step(2040u, right, rng);
  TEST_ASSERT_FLOAT_WITHIN(0.01f, xBeforeNormalMove + 2.0f, g.playerX());
}

void test_drip_win_loss_threshold_9_loses_and_10_wins() {
  // Always spawn non-grit at x=40 (65+32=97 -> x=40; 97%4=1 -> non-grit; 97%3=1 -> vy=1).
  // Wait: alternating sequence ensures exact non-grit vy=2 at x=40 every spawn.
  struct CenterDripRng final : public pet::IRng {
    uint32_t next() override {
      uint32_t r = 0u;
      if (step_ == 0) r = 65u + 32u;  // below(65) = 32 -> x = 40
      else if (step_ == 1) r = 1u;    // below(4) = 1 -> grit = false
      else r = 3u;                    // below(3) = 0 -> vy = 2
      step_ = (step_ + 1) % 3;
      return r;
    }
    int step_ = 0;
  };

  auto runUntilTargetThenDodge = [](int targetCatches) {
    CenterDripRng rng;
    DripGame g;
    g.start(0u);
    GameOutcome out;
    for (uint32_t t = 40u; t <= DripGame::kDurationMs; t += 40u) {
      ContinuousInput in;
      if (g.caught() >= targetCatches) in.leftHeld = true;  // retreat to x=12 so x=40 drops miss
      out = g.step(t, in, rng);
    }
    return out;
  };

  GameOutcome loss9 = runUntilTargetThenDodge(9);
  TEST_ASSERT_TRUE(loss9.finished);
  TEST_ASSERT_FALSE(loss9.won);
  TEST_ASSERT_EQUAL_UINT16(9u, loss9.score);

  GameOutcome win10 = runUntilTargetThenDodge(10);
  TEST_ASSERT_TRUE(win10.finished);
  TEST_ASSERT_TRUE(win10.won);
  TEST_ASSERT_EQUAL_UINT16(10u, win10.score);
}

void test_drip_steering_with_pcg32_wins() {
  pet::Pcg32 rng(42u, 1337u);
  DripGame g;
  g.start(0u);

  GameOutcome out;
  for (uint32_t t = 40u; t <= DripGame::kDurationMs; t += 40u) {
    int bestIdx = -1;
    int bestY = -1;
    for (int i = 0; i < DripGame::kMaxDrops; ++i) {
      const auto& d = g.drop(i);
      if (d.active && !d.grit && d.y > bestY) {
        bestY = d.y;
        bestIdx = i;
      }
    }
    ContinuousInput in;
    if (bestIdx >= 0) {
      int targetX = g.drop(bestIdx).x;
      int px = g.playerLogicalX();
      in.leftHeld = targetX < px - 2;
      in.rightHeld = targetX > px + 2;
    }
    out = g.step(t, in, rng);
  }
  TEST_ASSERT_TRUE(out.finished);
  TEST_ASSERT_TRUE(out.won);
  TEST_ASSERT_TRUE(out.score >= 10u);
  TEST_ASSERT_EQUAL_UINT16(uint16_t(g.caught()), out.score);
}

void test_drip_catchup_cap_limits_large_jump_to_5_ticks() {
  pet::Pcg32 rng(11u, 22u);
  DripGame g;
  g.start(0u);

  ContinuousInput right;
  right.rightHeld = true;
  // Jump 1000 ms (> 240 ms threshold): catch-up is capped at 5 ticks (200 ms) -> +10.0 px, not +50.0 px.
  GameOutcome out = g.step(1000u, right, rng);
  TEST_ASSERT_FALSE(out.finished);
  TEST_ASSERT_FLOAT_WITHIN(0.01f, 50.0f, g.playerX());
  TEST_ASSERT_EQUAL_UINT32(29u, g.remainingSec(1000u));
}

}  // namespace

void run_drip_tests() {
  UnitySetTestFile(__FILE__);
  RUN_TEST(test_drip_button_and_tilt_clamp_bounds_and_abort);
  RUN_TEST(test_drip_completes_after_30_seconds_deterministically);
  RUN_TEST(test_drip_uint32_wraparound_near_max);
  RUN_TEST(test_drip_catch_grit_collision_windows_and_stun_halves_speed);
  RUN_TEST(test_drip_win_loss_threshold_9_loses_and_10_wins);
  RUN_TEST(test_drip_steering_with_pcg32_wins);
  RUN_TEST(test_drip_catchup_cap_limits_large_jump_to_5_ticks);
}
