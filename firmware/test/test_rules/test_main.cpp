// Native unit test runner for pet_core game rules (PLAN.md 7.1).
#include <unity.h>

#include "../test_entry.h"

#include "rules_suites.h"

void setUp() {}
void tearDown() {}

PET_TEST_MAIN {
  UNITY_BEGIN();
  run_rules_sim_tests();
  run_rules_time_calls_tests();
  run_rules_care_shop_tests();
  run_rules_life_traits_tests();
  run_rules_forms_tests();
  run_rules_collection_tests();
  run_rules_calendar_tests();
  return UNITY_END();
}
