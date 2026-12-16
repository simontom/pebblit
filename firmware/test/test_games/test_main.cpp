#include <unity.h>

#include "games_suites.h"

void setUp() {}
void tearDown() {}

int main(int, char**) {
  UNITY_BEGIN();
  run_leaves_tests();
  run_echo_tests();
  run_lift_tests();
  run_dance_tests();
  run_drip_tests();
  run_skip_game_tests();
  return UNITY_END();
}
