// Balancing contract runner (PLAN.md 2.9 / 7.2): player profiles drive the Pet API minute by minute.
// "The contract is the spec": rule numbers are tuned until these pass.
#include <unity.h>

#include "contracts_harness.h"

void setUp() {}
void tearDown() {}

int main(int, char**) {
  UNITY_BEGIN();
  run_contracts_care_tests();
  run_contracts_life_tests();
  return UNITY_END();
}
