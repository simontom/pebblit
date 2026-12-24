// Feature 7: the win line and the score cap of each game, which friends who play together build their goal from.
#include <unity.h>

#include "game_drip.h"
#include "game_lamb.h"
#include "game_lift.h"
#include "games_suites.h"
#include "pcg32.h"
#include "round_tape.h"

namespace {

using pet::Game;
using pet::games::ContinuousInput;
using pet::games::DripGame;
using pet::games::LambGame;
using pet::games::LiftGame;

// Leaves, Echo, Lift, Dance, Drip, Skip, Lamb: written out from the spec (Part B).
constexpr uint8_t kLines[pet::kGameCount] = {2, 5, 12, 6, 10, 6, 2};
constexpr uint8_t kCaps[pet::kGameCount] = {3, 9, 50, 12, 60, 15, 20};

void test_goal_lines_and_caps() {
  for (uint8_t i = 0; i < pet::kGameCount; ++i) {
    TEST_ASSERT_EQUAL_UINT8_MESSAGE(kLines[i], pet::winLine(Game(i)), pet::gameName(Game(i)));
    TEST_ASSERT_EQUAL_UINT8_MESSAGE(kCaps[i], pet::scoreCap(Game(i)), pet::gameName(Game(i)));
  }
  TEST_ASSERT_EQUAL_UINT8(0, pet::winLine(Game(pet::kGameCount)));  // a number that is no game
  TEST_ASSERT_EQUAL_UINT8(0, pet::scoreCap(Game(255)));
}

// Pebble Lift: a pose after every lift, and no time at all to aim.
static_assert(LiftGame::kDurationMs / LiftGame::kLiftHoldMs <= pet::scoreCap(Game::Lift), "more lifts than the cap");

// Lamb Crossing: never a wait for a stone. The last hop may land after the time is up.
constexpr uint32_t kCrossMs = uint32_t(LambGame::kGoal) * LambGame::kHopMs;
static_assert((LambGame::kRoundMs + LambGame::kHopMs + LambGame::kCheerMs) / (kCrossMs + LambGame::kCheerMs) <=
                  pet::scoreCap(Game::Lamb),
              "more crossings than the cap");

// Drip Catch: nobody catches more than falls. Uneven frames shift the ticks, so they can bring a drop more or less.
void test_goal_drip_never_rains_more_than_the_cap() {
  uint32_t most = 0;
  for (uint32_t seed = 1; seed <= 40; ++seed) {
    pet::Pcg32 rng(seed);
    pet::Pcg32 frames(seed, 5u);
    DripGame g;
    uint32_t now = 1000, fell = 0;
    g.start(now);
    bool was[DripGame::kMaxDrops] = {};
    while (!g.step(now += 20 + frames.below(1 + seed), ContinuousInput{}, rng).finished) {
      TEST_ASSERT_LESS_THAN_UINT32(tape::kNeverEndsMs, now);
      for (int i = 0; i < DripGame::kMaxDrops; ++i) {
        if (g.drop(i).active && !was[i]) ++fell;
        was[i] = g.drop(i).active;
      }
    }
    if (fell > most) most = fell;
  }
  TEST_ASSERT_TRUE_MESSAGE(most >= 45, "the rain was not counted");
  TEST_ASSERT_LESS_OR_EQUAL_UINT32(pet::scoreCap(Game::Drip), most);
}

}  // namespace

void run_goal_tests() {
  UnitySetTestFile(__FILE__);
  RUN_TEST(test_goal_lines_and_caps);
  RUN_TEST(test_goal_drip_never_rains_more_than_the_cap);
}
