#include <unity.h>

#include <cstdint>

#include "game_lamb.h"
#include "games_suites.h"
#include "pcg32.h"
#include "time_math.h"

namespace {

using pet::Button;
using pet::games::GameOutcome;
using pet::games::LambGame;
using pet::games::PressKind;

// Drives the game like the UI: step every 20 ms from `t` until `until`; returns the last outcome.
GameOutcome run(LambGame& g, pet::IRng& rng, uint32_t& t, uint32_t until) {
  GameOutcome last;
  for (; pet::timeReached(until, t) && !g.done(); t += 20) {
    GameOutcome o = g.step(t, rng);
    if (o.finished || o.aborted) last = o;
  }
  return last;
}

bool safeFor(const LambGame& g, int i, uint32_t t, uint32_t ms) {
  for (uint32_t d = 0; d <= ms; d += 20) {
    if (g.stone(i, t + d) == LambGame::Under) return false;
  }
  return true;
}

// A careful player, one decision per 20 ms: hop forward when the next stone stays up through the landing
// and a moment after; hop back when the current stone is about to sink and the one behind is safe.
void decide(LambGame& g, uint32_t t) {
  if (g.hopping(t) || g.splashing(t) || g.cheering(t)) return;
  const uint32_t land = LambGame::kHopMs + 300;
  if (g.pos() < LambGame::kGoal && safeFor(g, g.pos() + 1, t, land)) {
    g.onButton(Button::Mid, PressKind::Down, t);
  } else if (g.pos() > 0 && !safeFor(g, g.pos(), t, 200) && safeFor(g, g.pos() - 1, t, land)) {
    g.onButton(Button::Left, PressKind::Down, t);
  }
}

// Plays until `crossings` are done (or the round ends); returns the number of splashes.
int play(LambGame& g, pet::IRng& rng, uint32_t& t, int crossings) {
  int splashes = 0;
  bool was = false;
  while (!g.done() && g.crossings() < crossings) {
    decide(g, t);
    run(g, rng, t, t + 20);
    if (g.splashing(t) && !was) ++splashes;
    was = g.splashing(t);
  }
  return splashes;
}

void test_lamb_hops_across_and_scores() {
  LambGame g;
  pet::Pcg32 rng;
  rng.seed_(7u, 11u);
  uint32_t t = 1000;
  g.start(t, rng);
  TEST_ASSERT_EQUAL(0, g.pos());
  TEST_ASSERT_EQUAL(LambGame::Up, g.stone(0, t));  // banks never sink
  TEST_ASSERT_EQUAL(LambGame::Up, g.stone(LambGame::kGoal, t));
  // The lamb on a bank waits safely for any length of time.
  run(g, rng, t, t + 5000);
  TEST_ASSERT_EQUAL(0, g.pos());
  TEST_ASSERT_FALSE(g.splashing(t));
  // A careful player gets across without a splash.
  uint32_t p0 = g.periodMs(1);
  TEST_ASSERT_EQUAL(0, play(g, rng, t, 1));
  TEST_ASSERT_EQUAL(1, g.crossings());
  TEST_ASSERT_TRUE(g.cheering(t));
  run(g, rng, t, t + LambGame::kCheerMs + 40);
  TEST_ASSERT_EQUAL(0, g.pos());                 // a new lamb, er, crossing starts at the near bank
  TEST_ASSERT_TRUE(g.periodMs(1) < p0);          // and the stones are quicker
}

void test_lamb_splash_when_stone_sinks_or_is_under() {
  LambGame g;
  pet::Pcg32 rng;
  rng.seed_(3u, 5u);
  uint32_t t = 2000;
  g.start(t, rng);
  for (int k = 0; k < 400 && g.pos() == 0; ++k) {
    decide(g, t);
    run(g, rng, t, t + 20);
  }
  run(g, rng, t, t + LambGame::kHopMs + 40);
  TEST_ASSERT_EQUAL(1, g.pos());
  // Stay on stone 1 until it goes under: a splash, then back at the start.
  for (int k = 0; k < 300 && !g.splashing(t); ++k) run(g, rng, t, t + 20);
  TEST_ASSERT_TRUE(g.splashing(t));
  g.onButton(Button::Mid, PressKind::Down, t);   // no moves while splashing
  run(g, rng, t, t + LambGame::kSplashMs + 40);
  TEST_ASSERT_EQUAL(0, g.pos());
  // Hopping onto a stone that is under is a splash too.
  for (int k = 0; k < 400 && g.stone(1, t + LambGame::kHopMs) != LambGame::Under; ++k) run(g, rng, t, t + 20);
  g.onButton(Button::Mid, PressKind::Down, t);
  run(g, rng, t, t + LambGame::kHopMs + 60);
  TEST_ASSERT_TRUE(g.splashing(t));
  // The warning comes before the stone sinks: Sinking is followed by Under, never Up -> Under directly.
  LambGame::Level prev = g.stone(2, t);
  for (uint32_t d = 0; d < 6000; d += 10) {
    LambGame::Level now = g.stone(2, t + d);
    TEST_ASSERT_FALSE(prev == LambGame::Up && now == LambGame::Under);
    prev = now;
  }
}

void test_lamb_back_hop_busy_timeout_and_abort() {
  LambGame g;
  pet::Pcg32 rng;
  rng.seed_(9u, 1u);
  uint32_t t = 0xFFFFFFFFu - 3000u;  // the round straddles the millis() wrap
  g.start(t, rng);
  for (int k = 0; k < 400 && g.pos() == 0; ++k) {
    decide(g, t);
    run(g, rng, t, t + 20);
  }
  run(g, rng, t, t + LambGame::kHopMs + 40);
  TEST_ASSERT_EQUAL(1, g.pos());
  g.onButton(Button::Left, PressKind::Down, t);
  TEST_ASSERT_TRUE(g.hopping(t));
  g.onButton(Button::Left, PressKind::Down, t);  // ignored mid-hop
  run(g, rng, t, t + LambGame::kHopMs + 40);
  TEST_ASSERT_EQUAL(0, g.pos());
  g.onButton(Button::Left, PressKind::Down, t);  // nothing behind the near bank
  TEST_ASSERT_FALSE(g.hopping(t));
  GameOutcome o = run(g, rng, t, t + LambGame::kRoundMs + 100);
  TEST_ASSERT_TRUE(o.finished);
  TEST_ASSERT_FALSE(o.won);
  TEST_ASSERT_EQUAL(pet::Game::Lamb, o.game);
  TEST_ASSERT_EQUAL(0, g.timeLeftMs(t));

  LambGame a;
  a.start(100, rng);
  GameOutcome ab = a.onButton(Button::Mid, PressKind::Long, 200);
  TEST_ASSERT_TRUE(ab.aborted);
  TEST_ASSERT_FALSE(ab.finished);
}

// Fair: on 20 different rivers a careful player always crosses at least twice in 45 s (the measured
// spread is 2..6 crossings with a few splashes from traps, so it is not trivial either).
void test_lamb_every_river_is_winnable() {
  int total = 0;
  for (uint32_t seed = 1; seed <= 20; ++seed) {
    LambGame g;
    pet::Pcg32 rng;
    rng.seed_(seed, 4u);
    uint32_t t = 500;
    g.start(t, rng);
    play(g, rng, t, 99);
    TEST_ASSERT_TRUE_MESSAGE(g.crossings() >= LambGame::kWinCrossings, "a river a careful player cannot win");
    total += g.crossings();
  }
  TEST_ASSERT_TRUE(total < 20 * 8);  // and nobody crosses 8 times every round
}

void test_lamb_two_crossings_win() {
  LambGame g;
  pet::Pcg32 rng;
  rng.seed_(21u, 4u);
  uint32_t t = 500;
  g.start(t, rng);
  play(g, rng, t, 2);
  TEST_ASSERT_EQUAL(2, g.crossings());
  GameOutcome o = run(g, rng, t, 500 + LambGame::kRoundMs + 100);
  TEST_ASSERT_TRUE(o.finished && o.won);
  TEST_ASSERT_EQUAL(2, o.score);
}

}  // namespace

void run_lamb_tests() {
  UnitySetTestFile(__FILE__);
  RUN_TEST(test_lamb_hops_across_and_scores);
  RUN_TEST(test_lamb_splash_when_stone_sinks_or_is_under);
  RUN_TEST(test_lamb_back_hop_busy_timeout_and_abort);
  RUN_TEST(test_lamb_two_crossings_win);
  RUN_TEST(test_lamb_every_river_is_winnable);
}
