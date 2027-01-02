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
  run_sender_tests();
  run_leaf_tests();
  run_air_tests();
  run_looking_tests();
  run_session_tests();
  run_seating_tests();
  run_leaving_tests();
  run_handover_tests();
  run_two_host_tests();
  run_full_half_tests();
  run_half_seat_tests();
  run_way_back_tests();
  run_stall_tests();
  run_link_tests();
  run_consent_tests();
  run_phase_tests();
  run_held_tests();
  run_round_offer_tests();
  run_round_answer_tests();
  run_round_play_tests();
  run_round_results_tests();
  run_round_host_tests();
  run_round_air_tests();
  run_round_crowd_tests();
  run_round_show_tests();
  run_round_countdown_tests();
  run_round_card_tests();
  run_round_rows_tests();
  run_page_tests();
  run_supper_show_tests();
  run_supper_told_tests();
  run_moves_tests();
  run_table_life_tests();
  run_news_line_tests();
  run_news_tests();
  run_supper_tests();
  run_supper_serving_tests();
  run_supper_host_tests();
  run_supper_table_tests();
  run_supper_reward_tests();
  run_supper_gain_tests();
  run_company_tests();
  run_keepsake_tests();
  run_friend_tests();
  run_friend_round_tests();
  run_crowd_tests();
  run_command_tests();
  run_shown_tests();
  run_visit_tests();
  run_visit_key_tests();
  run_visit_guest_tests();
  run_wire_tests();
  run_wire_check_tests();
  run_wire_random_tests();
  return UNITY_END();
}
