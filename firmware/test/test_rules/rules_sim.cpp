#include "rules_suites.h"

using namespace pet;
using namespace th;
using rules_th::goDormant;
using rules_th::run;

static Pet P;

// ------------------------------------------------------------------ decay, clamping & burrs

static void test_fullness_decay_by_stage() {
  freshPet(P); P.s.full = 80;
  run(P, 100, true);
  TEST_ASSERT_EQUAL_UINT8(70, P.s.full);  // Pebbling -1/10 min
  freshPet(P); P.s.stage = Stage::Child; P.s.full = 80;
  run(P, 110, true);
  TEST_ASSERT_EQUAL_UINT8(70, P.s.full);  // child -1/11 min
  freshPet(P); P.s.stage = Stage::Teen; P.s.full = 80;
  run(P, 110, true);
  TEST_ASSERT_EQUAL_UINT8(70, P.s.full);  // teen -1/11 min
  freshPet(P); P.s.stage = Stage::Brightstone; P.s.full = 80;
  run(P, 120, true);
  TEST_ASSERT_EQUAL_UINT8(70, P.s.full);  // adult -1/12 min
}

static void test_joy_decay_rates() {
  freshPet(P); P.s.joy = 80;
  run(P, 110, true);
  TEST_ASSERT_EQUAL_UINT8(70, P.s.joy);  // -1/11 min
  freshPet(P); P.s.joy = 80; P.s.clean = 39;
  run(P, 90, true);
  TEST_ASSERT_EQUAL_UINT8(70, P.s.joy);  // -1/9 min while Clean < 40
}

static void test_daydreaming_halves_joy() {
  freshPet(P); P.s.joy = 80; P.s.idleMin = 30;
  P.setScreenOn(false);
  run(P, 220);  // awake, screen off, idle >= 30 min: -1/22 min
  TEST_ASSERT_EQUAL(Sleep::Awake, P.s.sleep);
  TEST_ASSERT_EQUAL_UINT8(70, P.s.joy);
}

static void test_screen_on_is_not_daydreaming() {
  freshPet(P); P.s.joy = 80; P.s.idleMin = 30;
  P.setScreenOn(true);
  run(P, 110);
  TEST_ASSERT_EQUAL_UINT8(70, P.s.joy);
}

static void test_energy_rates() {
  freshPet(P); P.s.energy = 80;
  run(P, 80, true);
  TEST_ASSERT_EQUAL_UINT8(70, P.s.energy);  // -1/8 min awake
  freshPet(P); P.s.energy = 40;
  P.tuckIntoBed();
  run(P, 20);
  TEST_ASSERT_EQUAL_UINT8(50, P.s.energy);  // +1/2 min asleep
}

static void test_half_rate_asleep() {
  freshPet(P); P.s.full = P.s.joy = 80;
  P.s.energy = 10;  // the bed lasts until Energy 90 (160 min)
  P.tuckIntoBed();
  run(P, 110);
  TEST_ASSERT_EQUAL(Sleep::Bed, P.s.sleep);
  TEST_ASSERT_EQUAL_UINT8(80 - 5, P.s.full);  // -1/20 min (Pebbling, half rate), 110 min -> -5
  TEST_ASSERT_EQUAL_UINT8(80, P.s.joy);       // Joy does not fall while asleep (2026-12-12)
}

static void test_bedtime_in_quiet_hours_runs_at_3_8_rate() {
  // 19:00-07:00 is 12 h: 3/8 rate keeps a night as costly as the 9.5 h half-rate night of the plan.
  freshPet(P);
  P.advanceTo(localAt(0, 19, 0));
  TEST_ASSERT_EQUAL(Sleep::Bedtime, P.s.sleep);
  P.s.full = P.s.joy = 80;
  P.s.accFull = P.s.accJoy = 0;
  run(P, 160);
  TEST_ASSERT_EQUAL_UINT8(80 - 6, P.s.full);  // -1/26.7 min (Pebbling)
  TEST_ASSERT_EQUAL_UINT8(80, P.s.joy);       // Joy does not fall while asleep (2026-12-12)
}

static void test_clamping() {
  freshPet(P); P.s.full = P.s.joy = 1; P.s.energy = 50;
  run(P, 60, true);
  TEST_ASSERT_EQUAL_UINT8(0, P.s.full);
  TEST_ASSERT_EQUAL_UINT8(0, P.s.joy);
  freshPet(P); P.s.full = 90;
  TEST_ASSERT_EQUAL(Reaction::Ok, P.feedCracker());
  TEST_ASSERT_EQUAL_UINT8(100, P.s.full);
  P.s.clean = 95;
  P.brushSweep();
  TEST_ASSERT_EQUAL_UINT8(100, P.s.clean);
  P.s.joy = 99;
  P.gameResult(true);
  TEST_ASSERT_EQUAL_UINT8(100, P.s.joy);
}

static void test_health_decays_when_a_stat_is_low_and_recovers_when_all_good() {
  freshPet(P); P.s.health = 60; P.s.full = 10; P.s.energy = 90;
  run(P, 30, true);
  TEST_ASSERT_EQUAL_UINT8(58, P.s.health);  // -1/15 min
  freshPet(P); P.s.health = 60;
  P.s.full = P.s.joy = P.s.clean = P.s.energy = 100;
  run(P, 60, true);
  TEST_ASSERT_EQUAL_UINT8(62, P.s.health);  // +1/30 min
}

static void test_no_decay_before_hatch() {
  P = Pet(); P.s.lastSimEpoch = kStart;
  uint8_t full = P.s.full, joy = P.s.joy, energy = P.s.energy;
  P.advanceTo(kStart + 3 * kHour);
  TEST_ASSERT_EQUAL(Stage::Dewstone, P.s.stage);
  TEST_ASSERT_EQUAL_UINT8(full, P.s.full);
  TEST_ASSERT_EQUAL_UINT8(joy, P.s.joy);
  TEST_ASSERT_EQUAL_UINT8(energy, P.s.energy);
}

static void test_meal_schedules_burr_event_2_to_3h_later() {
  freshPet(P); P.s.full = 40;
  P.feedCracker();
  uint16_t t = P.s.mossTimer[0];
  TEST_ASSERT_TRUE(t >= 120 && t <= 180);
  run(P, t - 1, true);
  TEST_ASSERT_EQUAL_UINT8(100, P.s.clean);
  run(P, 1, true);
  TEST_ASSERT_EQUAL_UINT8(80, P.s.clean);
}

static void test_burr_events_capped_at_two_pending() {
  freshPet(P); P.s.full = 0;
  P.feedCracker(); P.feedCracker();
  P.feedCracker();  // third meal while two are pending: no third event
  TEST_ASSERT_NOT_EQUAL(0, P.s.mossTimer[0]);
  TEST_ASSERT_NOT_EQUAL(0, P.s.mossTimer[1]);
  P.s.full = 60;
  run(P, 181, true);
  TEST_ASSERT_EQUAL_UINT8(60, P.s.clean);
}

static void test_snacks_do_not_schedule_burrs() {
  freshPet(P); P.s.full = 40;
  P.feedRaindrop();
  TEST_ASSERT_EQUAL_UINT16(0, P.s.mossTimer[0]);
  TEST_ASSERT_EQUAL_UINT16(0, P.s.mossTimer[1]);
}

static void test_burrs_visible_from_clean() {
  freshPet(P);
  P.s.clean = 100; TEST_ASSERT_EQUAL_UINT8(0, P.burrs());
  P.s.clean = 80;  TEST_ASSERT_EQUAL_UINT8(1, P.burrs());
  P.s.clean = 10;  TEST_ASSERT_EQUAL_UINT8(4, P.burrs());
}

// ------------------------------------------------------------------ sleep & auto-nap

static void test_auto_nap_starts_after_20_idle_min_below_30() {
  freshPet(P); P.s.energy = 29;
  P.setScreenOn(false);
  run(P, 19);
  TEST_ASSERT_EQUAL(Sleep::Awake, P.s.sleep);
  run(P, 1);
  TEST_ASSERT_EQUAL(Sleep::Nap, P.s.sleep);
}

static void test_no_auto_nap_while_attended_or_energy_30() {
  freshPet(P); P.s.energy = 29;
  run(P, 60, true);  // input every minute
  TEST_ASSERT_EQUAL(Sleep::Awake, P.s.sleep);
  freshPet(P); P.s.energy = 60; P.s.idleMin = 100;
  run(P, 5);
  TEST_ASSERT_EQUAL(Sleep::Awake, P.s.sleep);
}

static void test_auto_nap_ends_at_70_or_on_input() {
  freshPet(P); P.s.energy = 29; P.s.idleMin = 25;
  run(P, 1);
  TEST_ASSERT_EQUAL(Sleep::Nap, P.s.sleep);
  // 29 -> 70 at +1/2 min: 82 min
  run(P, 80);
  TEST_ASSERT_EQUAL(Sleep::Nap, P.s.sleep);
  run(P, 4);
  TEST_ASSERT_EQUAL(Sleep::Awake, P.s.sleep);
  TEST_ASSERT_TRUE(P.s.energy >= 70);
  freshPet(P); P.s.energy = 29; P.s.idleMin = 25;
  run(P, 1);
  TEST_ASSERT_EQUAL(Sleep::Nap, P.s.sleep);
  P.input();
  TEST_ASSERT_EQUAL(Sleep::Awake, P.s.sleep);
  TEST_ASSERT_TRUE(P.s.groggy);
}

static void test_energy_zero_forces_nap_immediately() {
  freshPet(P); P.s.energy = 1;
  P.s.accEnergy = 8 * 32 - 1;  // accumulators count 1/32 minute  // the next awake minute takes it to 0
  P.setScreenOn(true);
  P.input();
  run(P, 1);
  TEST_ASSERT_EQUAL_UINT8(0, P.s.energy);
  TEST_ASSERT_EQUAL(Sleep::Nap, P.s.sleep);  // the same minute it reaches 0, idle or not
}

static void test_energy_clamped_at_zero() {
  freshPet(P); P.s.energy = 5;
  P.gameResult(true);
  TEST_ASSERT_EQUAL_UINT8(0, P.s.energy);
}

static void test_bed_lasts_until_energy_90() {
  freshPet(P); P.s.energy = 50;
  P.tuckIntoBed();
  run(P, 78);
  TEST_ASSERT_EQUAL(Sleep::Bed, P.s.sleep);
  run(P, 4);
  TEST_ASSERT_EQUAL(Sleep::Awake, P.s.sleep);
}

// ------------------------------------------------------------------ Sniffles & Dormant/revive

static void test_sniffles_from_4h_low_clean() {
  freshPet(P); P.s.clean = 10; P.s.full = P.s.joy = 100; P.s.health = 90;
  run(P, 239, true);
  TEST_ASSERT_FALSE(P.s.sick);
  run(P, 1, true);
  TEST_ASSERT_TRUE(P.s.sick);
  TEST_ASSERT_EQUAL(Need::Sick, P.topNeed());
}

static void test_sniffles_low_clean_needs_unbroken_4h() {
  freshPet(P); P.s.clean = 10; P.s.full = P.s.joy = 100; P.s.health = 90;
  run(P, 200, true);
  P.brushSweep();  // 20: the streak breaks
  run(P, 1, true);
  P.s.clean = 10;
  run(P, 239, true);
  TEST_ASSERT_FALSE(P.s.sick);
}

static void test_sniffles_from_low_health() {
  freshPet(P); P.s.health = 29;
  run(P, 1, true);
  TEST_ASSERT_TRUE(P.s.sick);
}

static void test_sniffles_not_while_disarmed_or_immune() {
  freshPet(P); P.s.armed = false; P.s.health = 20;
  run(P, 1, true);
  TEST_ASSERT_FALSE(P.s.sick);
  freshPet(P); P.s.immunityMin = 10; P.s.health = 20;
  run(P, 9, true);
  TEST_ASSERT_FALSE(P.s.sick);
  run(P, 1, true);
  TEST_ASSERT_TRUE(P.s.sick);
}

static void test_sniffles_hysteresis_rearms_above_45() {
  freshPet(P); P.s.armed = false; P.s.health = 45;
  run(P, 1, true);
  TEST_ASSERT_FALSE(P.s.armed);
  P.s.health = 46;
  run(P, 1, true);
  TEST_ASSERT_TRUE(P.s.armed);
}

static void test_sniffles_decay_25_percent_faster() {
  freshPet(P); P.s.full = 80; P.s.immunityMin = 0; P.s.sick = true; P.s.armed = false;
  run(P, 120, true);
  TEST_ASSERT_EQUAL_UINT8(80 - 15, P.s.full);  // 12 * 1.25
}

static void test_sniffles_cure_needs_tea_and_30_min_rest() {
  // tea but no rest
  freshPet(P); P.s.sick = true; P.s.armed = false; P.s.health = 40;
  P.mend();
  run(P, 120, true);
  TEST_ASSERT_TRUE(P.s.sick);
  // rest but no tea
  freshPet(P); P.s.sick = true; P.s.armed = false; P.s.energy = 10;
  P.tuckIntoBed();
  run(P, 60);
  TEST_ASSERT_TRUE(P.s.sick);
  // tea + 30 min rest
  freshPet(P); P.s.sick = true; P.s.armed = false; P.s.health = 20; P.s.energy = 10;
  TEST_ASSERT_EQUAL(Reaction::Ok, P.mend());
  P.tuckIntoBed();
  run(P, 29);
  TEST_ASSERT_TRUE(P.s.sick);
  run(P, 1);
  TEST_ASSERT_FALSE(P.s.sick);
  TEST_ASSERT_EQUAL_UINT8(35, P.s.health);  // +15
  TEST_ASSERT_EQUAL_UINT16(18 * 60, P.s.immunityMin);
  TEST_ASSERT_FALSE(P.s.armed);  // re-arms only once Health is above 45
}

static void test_sniffles_cure_rest_with_high_energy() {
  // A sick pet that is not tired must still be able to complete the 30-min rest in bed.
  freshPet(P); P.s.sick = true; P.s.armed = false; P.s.energy = 95;
  P.mend();
  P.tuckIntoBed();
  run(P, 30);
  TEST_ASSERT_FALSE(P.s.sick);
}

static void test_immunity_runs_on_lived_time() {
  freshPet(P); P.s.immunityMin = 100; P.s.settings.paused = true;
  P.advanceTo(kStart + 5 * kHour);
  P.s.settings.paused = false;
  TEST_ASSERT_EQUAL_UINT16(100, P.s.immunityMin);
  run(P, 40, true);
  TEST_ASSERT_EQUAL_UINT16(60, P.s.immunityMin);
}

static void test_dormant_at_health_zero_freezes_everything() {
  freshPet(P);
  goDormant(P);
  PetState before = P.s;
  run(P, 600);
  TEST_ASSERT_EQUAL_UINT32(before.totalLivedMin, P.s.totalLivedMin);
  TEST_ASSERT_EQUAL_UINT32(before.stageLivedMin, P.s.stageLivedMin);
  TEST_ASSERT_EQUAL_UINT8(before.joy, P.s.joy);
  TEST_ASSERT_EQUAL_UINT8(before.energy, P.s.energy);
  TEST_ASSERT_EQUAL_UINT8(before.clean, P.s.clean);
  TEST_ASSERT_EQUAL(Need::None, P.topNeed());
  TEST_ASSERT_EQUAL(Reaction::Dormant, P.feedCracker());  // food is politely refused
  TEST_ASSERT_EQUAL(Reaction::Dormant, P.feedRaindrop());
  TEST_ASSERT_EQUAL(Reaction::Dormant, P.canPlay());
  TEST_ASSERT_EQUAL_UINT8(0, P.s.reviveActions);
}

static void test_revive_with_3_gentle_actions() {
  freshPet(P);
  goDormant(P);
  P.s.clean = 80;
  TEST_ASSERT_EQUAL(Reaction::Ok, P.nuzzle());
  run(P, 20);
  TEST_ASSERT_EQUAL(Reaction::Ok, P.brushSweep());
  run(P, 20);
  TEST_ASSERT_EQUAL(Reaction::Revived, P.mend());
  TEST_ASSERT_FALSE(P.s.dormant);
  TEST_ASSERT_FALSE(P.s.sick);
  TEST_ASSERT_EQUAL_UINT8(50, P.s.health);
  TEST_ASSERT_EQUAL_UINT8(60, P.s.full);
  TEST_ASSERT_EQUAL_UINT8(50, P.s.joy);
  TEST_ASSERT_EQUAL_UINT8(60, P.s.energy);
  TEST_ASSERT_EQUAL_UINT8(80, P.s.clean);  // at least 60: a higher value is kept
  TEST_ASSERT_EQUAL_UINT16(18 * 60, P.s.immunityMin);
  TEST_ASSERT_EQUAL(Sleep::Awake, P.s.sleep);
  freshPet(P);
  goDormant(P);
  P.s.clean = 5;
  P.mend(); P.mend(); P.mend();
  TEST_ASSERT_FALSE(P.s.dormant);
  TEST_ASSERT_EQUAL_UINT8(60, P.s.clean);
}

static void test_revive_window_is_60_min() {
  freshPet(P);
  goDormant(P);
  P.nuzzle();
  run(P, 61);
  P.nuzzle();  // the first one expired: this starts a new window
  P.nuzzle();
  TEST_ASSERT_TRUE(P.s.dormant);
  TEST_ASSERT_EQUAL(Reaction::Revived, P.nuzzle());
}

static void test_revive_ignores_nuzzle_daily_cap() {
  freshPet(P);
  for (int i = 0; i < 6; ++i) P.nuzzle();
  goDormant(P);
  P.nuzzle();
  P.nuzzle();
  TEST_ASSERT_EQUAL(Reaction::Revived, P.nuzzle());
}

void run_rules_sim_tests() {
  UnitySetTestFile(__FILE__);
  RUN_TEST(test_fullness_decay_by_stage);
  RUN_TEST(test_joy_decay_rates);
  RUN_TEST(test_daydreaming_halves_joy);
  RUN_TEST(test_screen_on_is_not_daydreaming);
  RUN_TEST(test_energy_rates);
  RUN_TEST(test_half_rate_asleep);
  RUN_TEST(test_bedtime_in_quiet_hours_runs_at_3_8_rate);
  RUN_TEST(test_clamping);
  RUN_TEST(test_health_decays_when_a_stat_is_low_and_recovers_when_all_good);
  RUN_TEST(test_no_decay_before_hatch);
  RUN_TEST(test_meal_schedules_burr_event_2_to_3h_later);
  RUN_TEST(test_burr_events_capped_at_two_pending);
  RUN_TEST(test_snacks_do_not_schedule_burrs);
  RUN_TEST(test_burrs_visible_from_clean);
  RUN_TEST(test_auto_nap_starts_after_20_idle_min_below_30);
  RUN_TEST(test_no_auto_nap_while_attended_or_energy_30);
  RUN_TEST(test_auto_nap_ends_at_70_or_on_input);
  RUN_TEST(test_energy_zero_forces_nap_immediately);
  RUN_TEST(test_energy_clamped_at_zero);
  RUN_TEST(test_bed_lasts_until_energy_90);
  RUN_TEST(test_sniffles_from_4h_low_clean);
  RUN_TEST(test_sniffles_low_clean_needs_unbroken_4h);
  RUN_TEST(test_sniffles_from_low_health);
  RUN_TEST(test_sniffles_not_while_disarmed_or_immune);
  RUN_TEST(test_sniffles_hysteresis_rearms_above_45);
  RUN_TEST(test_sniffles_decay_25_percent_faster);
  RUN_TEST(test_sniffles_cure_needs_tea_and_30_min_rest);
  RUN_TEST(test_sniffles_cure_rest_with_high_energy);
  RUN_TEST(test_immunity_runs_on_lived_time);
  RUN_TEST(test_dormant_at_health_zero_freezes_everything);
  RUN_TEST(test_revive_with_3_gentle_actions);
  RUN_TEST(test_revive_window_is_60_min);
  RUN_TEST(test_revive_ignores_nuzzle_daily_cap);
}
