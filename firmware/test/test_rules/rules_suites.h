#pragma once
#include <unity.h>

#include "../pet_test_helpers.h"

namespace rules_th {

inline void run(pet::Pet& p, uint32_t minutes, bool attend = false) {
  if (attend) p.setScreenOn(true);
  for (uint32_t i = 0; i < minutes; ++i) {
    if (attend) p.input();
    p.advanceTo(p.s.lastSimEpoch + 60);
  }
}

inline void goDormant(pet::Pet& p) {
  p.s.health = 1;
  p.s.full = 0;
  p.s.accHealth = 14 * 32;
  run(p, 1);
  TEST_ASSERT_TRUE(p.s.dormant);
}

}  // namespace rules_th

void run_rules_sim_tests();
void run_rules_time_calls_tests();
void run_rules_care_shop_tests();
void run_rules_life_traits_tests();
void run_rules_forms_tests();
void run_rules_collection_tests();
void run_rules_calendar_tests();
