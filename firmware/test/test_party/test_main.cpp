// Native unit test runner for friend visits (Feature 7).
#include <unity.h>

#include "../test_entry.h"

#include "party_suites.h"

void setUp() {}
void tearDown() {}

PET_TEST_MAIN {
  UNITY_BEGIN();
  run_ring_tests();
  run_sender_tests();
  run_leaf_tests();
  run_air_tests();
  run_wire_tests();
  run_wire_check_tests();
  run_wire_random_tests();
  return UNITY_END();
}
