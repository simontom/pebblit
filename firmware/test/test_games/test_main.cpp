#include <unity.h>

#include "../test_entry.h"

#include "games_suites.h"

void setUp() {}
void tearDown() {}

PET_TEST_MAIN {
  UNITY_BEGIN();
  run_leaves_tests();
  run_echo_tests();
  run_lift_tests();
  run_dance_tests();
  run_drip_tests();
  run_skip_game_tests();
  run_lamb_tests();
  run_result_text_tests();
  run_goal_tests();
  run_round_tests();
  run_bot_tests();
  run_round_player_tests();
  run_crowd_player_tests();
  return UNITY_END();
}
