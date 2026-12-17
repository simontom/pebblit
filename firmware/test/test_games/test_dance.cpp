#include <unity.h>

#include <cstdint>

#include "game_dance.h"
#include "games_suites.h"
#include "pcg32.h"

namespace {

using pet::Button;
using pet::games::DanceGame;
using pet::games::GameOutcome;
using pet::games::PressKind;

void test_dance_never_generates_three_identical_lanes_and_scores_hits() {
  pet::Pcg32 rng(123u, 456u);
  DanceGame g;
  g.start(1000u, /*slowTempo=*/true, rng);
  TEST_ASSERT_EQUAL_UINT32(900u, g.beatMs());

  for (int i = 2; i < DanceGame::kNotes; ++i) {
    bool triple = (g.lane(i) == g.lane(i - 1)) && (g.lane(i) == g.lane(i - 2));
    TEST_ASSERT_FALSE(triple);
  }

  // Hit first 7 notes within [-300, +300] ms window, let remaining 5 expire
  for (int i = 0; i < 7; ++i) {
    uint32_t t = g.noteTime(i) - 50u;
    g.step(t);
    g.onButton(Button(g.lane(i)), PressKind::Down, t);
  }
  TEST_ASSERT_EQUAL_INT(7, g.hits());
  TEST_ASSERT_EQUAL_INT(7, g.combo());

  GameOutcome out = g.step(g.noteTime(DanceGame::kNotes - 1) + 950u);
  TEST_ASSERT_TRUE(out.finished);
  TEST_ASSERT_TRUE(out.won);
  TEST_ASSERT_TRUE(out.workout);
  TEST_ASSERT_EQUAL_UINT16(7u, out.score);
  TEST_ASSERT_EQUAL_INT(0, g.combo());  // broken by missed trailing notes
  TEST_ASSERT_EQUAL_INT(7, g.bestCombo());
}

void test_dance_wrong_lane_resets_combo_and_flashes() {
  pet::Pcg32 rng(77u, 88u);
  DanceGame g;
  uint32_t start = 2000u;
  g.start(start, /*slowTempo=*/false, rng);
  TEST_ASSERT_EQUAL_UINT32(780u, g.beatMs());

  // Short release must be ignored
  g.onButton(Button(g.lane(0)), PressKind::Short, g.noteTime(0));
  TEST_ASSERT_EQUAL_INT(0, g.hits());
  TEST_ASSERT_FALSE(g.flashing(g.noteTime(0)));

  // Hit notes 0 and 1 to build a combo of 2
  for (int i = 0; i < 2; ++i) {
    uint32_t t = g.noteTime(i);
    g.step(t);
    g.onButton(Button(g.lane(i)), PressKind::Down, t);
    TEST_ASSERT_TRUE(g.flashing(t));
    TEST_ASSERT_TRUE(g.flashOk());
    TEST_ASSERT_FALSE(g.flashing(t + 200u));
  }
  TEST_ASSERT_EQUAL_INT(2, g.hits());
  TEST_ASSERT_EQUAL_INT(2, g.combo());
  TEST_ASSERT_EQUAL_INT(2, g.bestCombo());

  // Press wrong lane on note 2 within window -> combo resets, flashOk is false
  uint32_t tWrong = g.noteTime(2) + 50u;
  g.step(tWrong);
  uint8_t wrongLane = uint8_t((g.lane(2) + 1) % 3);
  g.onButton(Button(wrongLane), PressKind::Down, tWrong);
  TEST_ASSERT_EQUAL_INT(2, g.hits());
  TEST_ASSERT_EQUAL_INT(0, g.combo());
  TEST_ASSERT_EQUAL_INT(2, g.bestCombo());
  TEST_ASSERT_EQUAL_UINT8(0, g.noteState(2));
  TEST_ASSERT_TRUE(g.flashing(tWrong));
  TEST_ASSERT_FALSE(g.flashOk());
  TEST_ASSERT_FALSE(g.flashing(tWrong + 200u));

  // Let remaining notes expire -> 2 hits (< 6) loses
  GameOutcome out = g.step(g.noteTime(DanceGame::kNotes - 1) + 950u);
  TEST_ASSERT_TRUE(out.finished);
  TEST_ASSERT_FALSE(out.won);
  TEST_ASSERT_TRUE(out.workout);
  TEST_ASSERT_EQUAL_UINT16(2u, out.score);
  TEST_ASSERT_EQUAL_INT(2, g.bestCombo());
}

void test_dance_uint32_wraparound_near_max() {
  pet::Pcg32 rng(321u, 654u);
  DanceGame g;
  uint32_t now = UINT32_MAX - 1000u;
  g.start(now, /*slowTempo=*/false, rng);

  // Presses before startMs_ (which wrapped past UINT32_MAX) must be ignored
  g.onButton(Button(g.lane(0)), PressKind::Down, now + 500u);
  TEST_ASSERT_FALSE(g.flashing(now + 500u));

  // Hit first 6 notes (exactly winning threshold) across the wrap boundary
  for (int i = 0; i < 6; ++i) {
    uint32_t t = g.noteTime(i);
    g.step(t);
    g.onButton(Button(g.lane(i)), PressKind::Down, t);
    TEST_ASSERT_TRUE(g.flashing(t));
    TEST_ASSERT_TRUE(g.flashOk());
    TEST_ASSERT_FALSE(g.flashing(t + 200u));
  }
  TEST_ASSERT_EQUAL_INT(6, g.hits());
  TEST_ASSERT_EQUAL_INT(6, g.combo());

  GameOutcome out = g.step(g.noteTime(DanceGame::kNotes - 1) + 950u);
  TEST_ASSERT_TRUE(out.finished);
  TEST_ASSERT_TRUE(out.won);
  TEST_ASSERT_TRUE(out.workout);
  TEST_ASSERT_EQUAL_UINT16(6u, out.score);
}

void test_dance_abort_on_mid_long_before_playing() {
  pet::Pcg32 rng(15u, 16u);
  DanceGame g;
  uint32_t now = 1000u;
  g.start(now, /*slowTempo=*/false, rng);
  g.onButton(Button::Mid, PressKind::Long, now + 300u);
  GameOutcome out = g.step(now + 300u);
  TEST_ASSERT_TRUE(out.aborted);
  TEST_ASSERT_FALSE(out.finished);
}

}  // namespace

void run_dance_tests() {
  UnitySetTestFile(__FILE__);
  RUN_TEST(test_dance_never_generates_three_identical_lanes_and_scores_hits);
  RUN_TEST(test_dance_wrong_lane_resets_combo_and_flashes);
  RUN_TEST(test_dance_uint32_wraparound_near_max);
  RUN_TEST(test_dance_abort_on_mid_long_before_playing);
}
