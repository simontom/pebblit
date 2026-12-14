// Native unit test runner for pet_core game rules (PLAN.md 7.1).
#include <unity.h>

#include "rules_suites.h"

void setUp() {}
void tearDown() {}

int main(int, char**) {
  UNITY_BEGIN();
  run_rules_sim_tests();
  run_rules_time_calls_tests();
  run_rules_care_shop_tests();
  run_rules_life_traits_tests();
  return UNITY_END();
}
