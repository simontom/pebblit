// Native unit test runner for friend visits (Feature 7).
#include <unity.h>

#include "../test_entry.h"

#include "party_suites.h"

void setUp() {}
void tearDown() {}

PET_TEST_MAIN {
  UNITY_BEGIN();
  run_layout_tests();
  run_pet_rule_tests();
  run_ring_tests();
  run_text_tests();
  run_wire_tests();
  run_wire_check_tests();
  run_wire_random_tests();
  return UNITY_END();
}
