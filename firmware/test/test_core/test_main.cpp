#include <unity.h>

#include "../test_entry.h"

#include "core_suites.h"
#include "pcg32.h"

void setUp() {}
void tearDown() {}

// Reference values from pcg32-demo: pcg32_srandom_r(&rng, 42u, 54u).
static void test_pcg32_reference_sequence() {
  pet::Pcg32 rng(42u, 54u);
  const uint32_t expected[] = {0xa15c02b7, 0x7b47f409, 0xba1d3330, 0x83d2f293, 0xbfa4784b, 0xcbed606e};
  for (uint32_t e : expected) TEST_ASSERT_EQUAL_HEX32(e, rng.next());
}

static void test_pcg32_restore_continues_sequence() {
  pet::Pcg32 a(7u, 3u);
  a.next();
  pet::Pcg32 b;
  b.restore(a.state(), a.inc());
  for (int i = 0; i < 10; ++i) TEST_ASSERT_EQUAL_HEX32(a.next(), b.next());
}

static void test_below_stays_in_range() {
  pet::Pcg32 rng(1u, 1u);
  for (int i = 0; i < 1000; ++i) TEST_ASSERT_LESS_THAN_UINT32(6u, rng.below(6u));
  TEST_ASSERT_EQUAL_UINT32(0u, rng.below(0u));
}

PET_TEST_MAIN {
  UNITY_BEGIN();
  RUN_TEST(test_pcg32_reference_sequence);
  RUN_TEST(test_pcg32_restore_continues_sequence);
  RUN_TEST(test_below_stays_in_range);
  run_save_codec_tests();
  run_time_math_tests();
  run_save_timer_tests();
  run_imu_power_tests();
  run_restore_tests();
  run_wifi_auth_tests();
  run_web_text_tests();
  run_seal_tests();
  run_http_head_tests();
  return UNITY_END();
}
