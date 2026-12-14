// Native unit tests for the pet_core game rules (PLAN.md 7.1).
#include <unity.h>

#include "../pet_test_helpers.h"

using namespace pet;
using namespace th;

void setUp() {}
void tearDown() {}

static Pet P;

// Advance `minutes` lived minutes. `attend` = screen on + an input every minute (no daydream, no auto-nap).
static void run(Pet& p, uint32_t minutes, bool attend = false) {
  if (attend) p.setScreenOn(true);
  for (uint32_t i = 0; i < minutes; ++i) {
    if (attend) p.input();
    p.advanceTo(p.s.lastSimEpoch + 60);
  }
}

// ------------------------------------------------------------------ decay and clamping

static void test_fullness_decay_by_stage() {
  freshPet(P);
  P.s.full = 80;
  run(P, 100, true);
  TEST_ASSERT_EQUAL_UINT8(70, P.s.full);  // Pebbling -1/10 min

  freshPet(P);
  P.s.stage = Stage::Child;
  P.s.full = 80;
  run(P, 110, true);
  TEST_ASSERT_EQUAL_UINT8(70, P.s.full);  // child -1/11 min

  freshPet(P);
  P.s.stage = Stage::Brightstone;
  P.s.full = 80;
  run(P, 120, true);
  TEST_ASSERT_EQUAL_UINT8(70, P.s.full);  // adult -1/12 min
}

static void test_joy_decay_rates() {
  freshPet(P);
  P.s.joy = 80;
  run(P, 110, true);
  TEST_ASSERT_EQUAL_UINT8(70, P.s.joy);  // -1/11 min

  freshPet(P);
  P.s.joy = 80;
  P.s.clean = 39;
  run(P, 90, true);
  TEST_ASSERT_EQUAL_UINT8(70, P.s.joy);  // -1/9 min while Clean < 40
}

static void test_daydreaming_halves_joy() {
  freshPet(P);
  P.s.joy = 80;
  P.s.idleMin = 30;
  P.setScreenOn(false);
  run(P, 220);  // awake, screen off, idle >= 30 min: -1/22 min
  TEST_ASSERT_EQUAL(Sleep::Awake, P.s.sleep);
  TEST_ASSERT_EQUAL_UINT8(70, P.s.joy);
}

static void test_screen_on_is_not_daydreaming() {
  freshPet(P);
  P.s.joy = 80;
  P.s.idleMin = 30;
  P.setScreenOn(true);
  run(P, 110);
  TEST_ASSERT_EQUAL_UINT8(70, P.s.joy);
}

static void test_energy_rates() {
  freshPet(P);
  P.s.energy = 80;
  run(P, 80, true);
  TEST_ASSERT_EQUAL_UINT8(70, P.s.energy);  // -1/8 min awake

  freshPet(P);
  P.s.energy = 40;
  P.tuckIntoBed();
  run(P, 20);
  TEST_ASSERT_EQUAL_UINT8(50, P.s.energy);  // +1/2 min asleep
}

static void test_half_rate_asleep() {
  freshPet(P);
  P.s.full = 80;
  P.s.joy = 80;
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
  freshPet(P);
  P.s.full = 1;
  P.s.joy = 1;
  P.s.energy = 50;
  run(P, 60, true);
  TEST_ASSERT_EQUAL_UINT8(0, P.s.full);
  TEST_ASSERT_EQUAL_UINT8(0, P.s.joy);

  freshPet(P);
  P.s.full = 90;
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
  freshPet(P);
  P.s.health = 60;
  P.s.full = 10;
  P.s.energy = 90;
  run(P, 30, true);
  TEST_ASSERT_EQUAL_UINT8(58, P.s.health);  // -1/15 min

  freshPet(P);
  P.s.health = 60;
  P.s.full = P.s.joy = P.s.clean = 100;
  P.s.energy = 100;
  run(P, 60, true);
  TEST_ASSERT_EQUAL_UINT8(62, P.s.health);  // +1/30 min
}

static void test_no_decay_before_hatch() {
  P = Pet();
  P.s.lastSimEpoch = kStart;
  uint8_t full = P.s.full, joy = P.s.joy, energy = P.s.energy;
  P.advanceTo(kStart + 3 * kHour);
  TEST_ASSERT_EQUAL(Stage::Dewstone, P.s.stage);
  TEST_ASSERT_EQUAL_UINT8(full, P.s.full);
  TEST_ASSERT_EQUAL_UINT8(joy, P.s.joy);
  TEST_ASSERT_EQUAL_UINT8(energy, P.s.energy);
}

// ------------------------------------------------------------------ burrs (moss events)

static void test_meal_schedules_burr_event_2_to_3h_later() {
  freshPet(P);
  P.s.full = 40;
  P.feedCracker();
  uint16_t t = P.s.mossTimer[0];
  TEST_ASSERT_TRUE(t >= 120 && t <= 180);
  run(P, t - 1, true);
  TEST_ASSERT_EQUAL_UINT8(100, P.s.clean);
  run(P, 1, true);
  TEST_ASSERT_EQUAL_UINT8(80, P.s.clean);
}

static void test_burr_events_capped_at_two_pending() {
  freshPet(P);
  P.s.full = 0;
  P.feedCracker();
  P.feedCracker();
  P.feedCracker();  // third meal while two are pending: no third event
  TEST_ASSERT_NOT_EQUAL(0, P.s.mossTimer[0]);
  TEST_ASSERT_NOT_EQUAL(0, P.s.mossTimer[1]);
  P.s.full = 60;
  run(P, 181, true);
  TEST_ASSERT_EQUAL_UINT8(60, P.s.clean);
}

static void test_snacks_do_not_schedule_burrs() {
  freshPet(P);
  P.s.full = 40;
  P.feedRaindrop();
  TEST_ASSERT_EQUAL_UINT16(0, P.s.mossTimer[0]);
  TEST_ASSERT_EQUAL_UINT16(0, P.s.mossTimer[1]);
}

static void test_burrs_visible_from_clean() {
  freshPet(P);
  P.s.clean = 100;
  TEST_ASSERT_EQUAL_UINT8(0, P.burrs());
  P.s.clean = 80;
  TEST_ASSERT_EQUAL_UINT8(1, P.burrs());
  P.s.clean = 10;
  TEST_ASSERT_EQUAL_UINT8(4, P.burrs());
}

// ------------------------------------------------------------------ refusals

static void test_snack_refusal_after_3_in_4h() {
  freshPet(P);
  P.s.full = 10;
  run(P, 5, true);
  TEST_ASSERT_EQUAL(Reaction::Ok, P.feedRaindrop());
  TEST_ASSERT_EQUAL(Reaction::Ok, P.feedRaindrop());
  TEST_ASSERT_EQUAL(Reaction::Ok, P.feedRaindrop());
  uint8_t full = P.s.full, joy = P.s.joy;
  TEST_ASSERT_EQUAL(Reaction::TooManySnacks, P.feedRaindrop());
  TEST_ASSERT_EQUAL_UINT8(full, P.s.full);  // no harm, no effect
  TEST_ASSERT_EQUAL_UINT8(joy, P.s.joy);
  run(P, 239, true);
  TEST_ASSERT_EQUAL(Reaction::TooManySnacks, P.feedRaindrop());
  run(P, 1, true);
  TEST_ASSERT_EQUAL(Reaction::Ok, P.feedRaindrop());
}

static void test_full_refusal() {
  freshPet(P);
  P.s.full = 95;
  TEST_ASSERT_EQUAL(Reaction::Full, P.feedCracker());
  TEST_ASSERT_EQUAL(Reaction::Full, P.feedRaindrop());
  TEST_ASSERT_EQUAL_UINT16(0, P.s.mossTimer[0]);
  P.s.full = 94;
  TEST_ASSERT_EQUAL(Reaction::Ok, P.feedCracker());
}

static void test_actions_blocked_while_asleep() {
  freshPet(P);
  P.s.energy = 10;
  P.tuckIntoBed();
  TEST_ASSERT_EQUAL(Reaction::Asleep, P.feedCracker());
  TEST_ASSERT_EQUAL(Reaction::Asleep, P.brushSweep());
  TEST_ASSERT_EQUAL(Reaction::Asleep, P.canPlay());
}

// ------------------------------------------------------------------ sleep and energy edges

static void test_auto_nap_starts_after_20_idle_min_below_30() {
  freshPet(P);
  P.s.energy = 29;
  P.setScreenOn(false);
  run(P, 19);
  TEST_ASSERT_EQUAL(Sleep::Awake, P.s.sleep);
  run(P, 1);
  TEST_ASSERT_EQUAL(Sleep::Nap, P.s.sleep);
}

static void test_no_auto_nap_while_attended_or_energy_30() {
  freshPet(P);
  P.s.energy = 29;
  run(P, 60, true);  // input every minute
  TEST_ASSERT_EQUAL(Sleep::Awake, P.s.sleep);

  freshPet(P);
  P.s.energy = 60;
  P.s.idleMin = 100;
  run(P, 5);
  TEST_ASSERT_EQUAL(Sleep::Awake, P.s.sleep);
}

static void test_auto_nap_ends_at_70_or_on_input() {
  freshPet(P);
  P.s.energy = 29;
  P.s.idleMin = 25;
  run(P, 1);
  TEST_ASSERT_EQUAL(Sleep::Nap, P.s.sleep);
  // 29 -> 70 at +1/2 min: 82 min
  run(P, 80);
  TEST_ASSERT_EQUAL(Sleep::Nap, P.s.sleep);
  run(P, 4);
  TEST_ASSERT_EQUAL(Sleep::Awake, P.s.sleep);
  TEST_ASSERT_TRUE(P.s.energy >= 70);

  freshPet(P);
  P.s.energy = 29;
  P.s.idleMin = 25;
  run(P, 1);
  TEST_ASSERT_EQUAL(Sleep::Nap, P.s.sleep);
  P.input();
  TEST_ASSERT_EQUAL(Sleep::Awake, P.s.sleep);
  TEST_ASSERT_TRUE(P.s.groggy);
}

static void test_energy_zero_forces_nap_immediately() {
  freshPet(P);
  P.s.energy = 1;
  P.s.accEnergy = 8 * 32 - 1;  // accumulators count 1/32 minute  // the next awake minute takes it to 0
  P.setScreenOn(true);
  P.input();
  run(P, 1);
  TEST_ASSERT_EQUAL_UINT8(0, P.s.energy);
  TEST_ASSERT_EQUAL(Sleep::Nap, P.s.sleep);  // the same minute it reaches 0, idle or not
}

static void test_energy_clamped_at_zero() {
  freshPet(P);
  P.s.energy = 5;
  P.gameResult(true);
  TEST_ASSERT_EQUAL_UINT8(0, P.s.energy);
}

static void test_games_refused_below_15() {
  freshPet(P);
  P.s.energy = 14;
  TEST_ASSERT_EQUAL(Reaction::TooSleepy, P.canPlay());
  P.s.energy = 15;
  TEST_ASSERT_EQUAL(Reaction::Ok, P.canPlay());
}

static void test_bed_lasts_until_energy_90() {
  freshPet(P);
  P.s.energy = 50;
  P.tuckIntoBed();
  run(P, 78);
  TEST_ASSERT_EQUAL(Sleep::Bed, P.s.sleep);
  run(P, 4);
  TEST_ASSERT_EQUAL(Sleep::Awake, P.s.sleep);
}

// ------------------------------------------------------------------ catch-up

static void careAtStart(Pet& p) {
  p.s.full = 40;
  p.feedCracker();  // uses the RNG and schedules a burr event
  p.feedRaindrop();
}

static void test_catch_up_10h_equals_600_steps() {
  Pet a, b, c;
  freshPet(a);
  freshPet(b);
  freshPet(c);
  careAtStart(a);
  careAtStart(b);
  careAtStart(c);
  TEST_ASSERT_EQUAL_UINT32(600, a.advanceTo(kStart + 10 * kHour));
  for (int i = 1; i <= 600; ++i) TEST_ASSERT_EQUAL_UINT32(1, b.advanceTo(kStart + i * kMin));
  for (int i = 0; i < 600; ++i) {
    c.s.lastSimEpoch += 60;
    c.tick();
  }
  TEST_ASSERT_TRUE(sameState(a.s, b.s));
  TEST_ASSERT_TRUE(sameState(a.s, c.s));
  TEST_ASSERT_EQUAL_UINT32(600, a.s.tick);
}

static void test_catch_up_carries_the_seconds_remainder() {
  freshPet(P);
  TEST_ASSERT_EQUAL_UINT32(0, P.advanceTo(kStart + 59));
  TEST_ASSERT_EQUAL_UINT32(1, P.advanceTo(kStart + 61));
  TEST_ASSERT_EQUAL_UINT32(kStart + 60, P.s.lastSimEpoch);
  TEST_ASSERT_EQUAL_UINT32(1, P.advanceTo(kStart + 120));
}

static void test_catch_up_capped_at_72h() {
  freshPet(P);
  uint32_t now = kStart + 100 * kHour;
  uint32_t n = P.advanceTo(now);
  TEST_ASSERT_EQUAL_UINT32(72 * 60, n);  // tick-count bound per call
  TEST_ASSERT_EQUAL_UINT32(72 * 60, P.s.tick);
  TEST_ASSERT_EQUAL_UINT32(now, P.s.lastSimEpoch);
  TEST_ASSERT_EQUAL_UINT32(0, P.advanceTo(now));
}

static void test_unanchored_new_pet_does_not_catch_up() {
  P = Pet();
  P.seed(1, 2);
  P.hatch();
  TEST_ASSERT_EQUAL_UINT32(0, P.advanceTo(kStart));  // lastSimEpoch 0: anchors, never a 72 h catch-up
  TEST_ASSERT_EQUAL_UINT32(kStart, P.s.lastSimEpoch);
  TEST_ASSERT_EQUAL_UINT32(1, P.advanceTo(kStart + 60));
}

static void test_negative_elapsed_never_runs() {
  freshPet(P);
  PetState before = P.s;
  TEST_ASSERT_EQUAL_UINT32(0, P.advanceTo(kStart - kHour));
  TEST_ASSERT_EQUAL_UINT32(0, P.advanceTo(kStart));
  TEST_ASSERT_TRUE(sameState(before, P.s));
}

// ------------------------------------------------------------------ clock rebase

static void test_cold_boot_then_clock_set_5_days_later() {
  freshPet(P);
  run(P, 120, true);
  PetState saved = P.s;  // what NVS holds
  Pet boot;
  boot.s = saved;
  uint32_t bootClock = saved.lastSimEpoch;  // approximate clock = last saved epoch
  boot.s.settings.clock = ClockState::Approx;
  TEST_ASSERT_EQUAL_UINT32(0, boot.advanceTo(bootClock));
  uint32_t real = bootClock + 5 * kDay;
  boot.onClockStepped(bootClock, real);
  boot.s.settings.clock = ClockState::Known;
  TEST_ASSERT_EQUAL_UINT32(0, boot.advanceTo(real));
  TEST_ASSERT_EQUAL_UINT32(saved.totalLivedMin, boot.s.totalLivedMin);
  TEST_ASSERT_EQUAL_UINT8(saved.full, boot.s.full);
  TEST_ASSERT_EQUAL_UINT8(saved.joy, boot.s.joy);
  TEST_ASSERT_EQUAL_UINT8(saved.energy, boot.s.energy);
  TEST_ASSERT_EQUAL_UINT8(saved.health, boot.s.health);
  // and time keeps running normally from there
  TEST_ASSERT_EQUAL_UINT32(1, boot.advanceTo(real + 60));
}

static void test_clock_stepped_back_1h_changes_nothing() {
  freshPet(P);
  run(P, 30, true);
  PetState before = P.s;
  uint32_t now = P.s.lastSimEpoch + 20;
  P.onClockStepped(now, now - kHour);
  TEST_ASSERT_EQUAL_UINT32(0, P.advanceTo(now - kHour));
  TEST_ASSERT_EQUAL_UINT32(0, P.advanceTo(now - kHour + 39));
  TEST_ASSERT_EQUAL_UINT8(before.full, P.s.full);
  TEST_ASSERT_EQUAL_UINT32(before.tick, P.s.tick);
  TEST_ASSERT_EQUAL_UINT32(1, P.advanceTo(now - kHour + 40));  // the carried 20 s + 40 s
}

static void test_clock_plus_90s_correction_adds_no_ticks() {
  freshPet(P);
  uint32_t now = kStart + 10 * kMin + 30;
  P.advanceTo(now);
  uint32_t ticks = P.s.tick;
  P.onClockStepped(now, now + 90);
  TEST_ASSERT_EQUAL_UINT32(0, P.advanceTo(now + 90));
  TEST_ASSERT_EQUAL_UINT32(ticks, P.s.tick);
  TEST_ASSERT_EQUAL_UINT32(1, P.advanceTo(now + 90 + 30));
}

static void test_pause_freezes_everything() {
  freshPet(P);
  P.s.settings.paused = true;
  PetState before = P.s;
  TEST_ASSERT_EQUAL_UINT32(0, P.advanceTo(kStart + 5 * kDay + 10));
  TEST_ASSERT_EQUAL_UINT32(before.totalLivedMin, P.s.totalLivedMin);
  TEST_ASSERT_EQUAL_UINT8(before.full, P.s.full);
  TEST_ASSERT_EQUAL_UINT32(kStart + 5 * kDay, P.s.lastSimEpoch);  // resume without a catch-up
  P.s.settings.paused = false;
  TEST_ASSERT_EQUAL_UINT32(1, P.advanceTo(kStart + 5 * kDay + 60));
}

// ------------------------------------------------------------------ needs

static void test_need_thresholds() {
  freshPet(P);
  P.s.full = 25;
  TEST_ASSERT_FALSE(P.needActive(Need::Hungry));
  P.s.full = 24;
  TEST_ASSERT_TRUE(P.needActive(Need::Hungry));
  P.s.clean = 25;
  TEST_ASSERT_FALSE(P.needActive(Need::Mossy));
  P.s.clean = 24;
  TEST_ASSERT_TRUE(P.needActive(Need::Mossy));
  P.s.joy = 25;
  TEST_ASSERT_FALSE(P.needActive(Need::Bored));
  P.s.joy = 24;
  TEST_ASSERT_TRUE(P.needActive(Need::Bored));
  P.s.energy = 20;
  TEST_ASSERT_FALSE(P.needActive(Need::Tired));
  P.s.energy = 19;
  TEST_ASSERT_TRUE(P.needActive(Need::Tired));
  P.s.sick = true;
  TEST_ASSERT_TRUE(P.needActive(Need::Sick));
}

static void test_need_priority() {
  freshPet(P);
  P.s.sick = true;
  P.s.full = P.s.energy = P.s.clean = P.s.joy = 10;
  TEST_ASSERT_EQUAL(Need::Sick, P.topNeed());
  TEST_ASSERT_EQUAL_UINT8(5, P.needCount());
  P.s.sick = false;
  TEST_ASSERT_EQUAL(Need::Hungry, P.topNeed());
  P.s.full = 80;
  TEST_ASSERT_EQUAL(Need::Tired, P.topNeed());
  P.s.energy = 80;
  TEST_ASSERT_EQUAL(Need::Mossy, P.topNeed());
  P.s.clean = 100;
  TEST_ASSERT_EQUAL(Need::Bored, P.topNeed());
  TEST_ASSERT_EQUAL_UINT8(1, P.needCount());
  P.s.joy = 80;
  TEST_ASSERT_EQUAL(Need::None, P.topNeed());
  TEST_ASSERT_EQUAL_UINT8(0, P.needCount());
}

static void test_asleep_only_shows_sick() {
  freshPet(P);
  P.s.full = 10;
  P.s.energy = 10;
  P.tuckIntoBed();
  TEST_ASSERT_EQUAL(Need::None, P.topNeed());
  P.s.sick = true;
  TEST_ASSERT_EQUAL(Need::Sick, P.topNeed());
}

// Hungry call active, but never on screen.
static void makeHungry(Pet& p) {
  p.s.full = 10;
  run(p, 1);
  TEST_ASSERT_TRUE(p.s.calls[int(Need::Hungry)].active);
}

static void test_led_only_or_screen_off_never_counts_as_seen() {
  freshPet(P);
  makeHungry(P);
  P.setScreenOn(false);
  P.markShown(Need::Hungry);  // LED pulse with the screen off
  TEST_ASSERT_FALSE(P.s.calls[int(Need::Hungry)].shown);
  run(P, 300);
  TEST_ASSERT_EQUAL_UINT16(0, P.s.ledger.unanswered);
  // answering an unseen call is not counted either way
  P.feedCracker();
  run(P, 1);
  TEST_ASSERT_EQUAL_UINT16(0, P.s.ledger.answered);
}

static void test_unanswered_after_90_min_shown() {
  freshPet(P);
  makeHungry(P);
  P.setScreenOn(true);
  P.markShown(Need::Hungry);
  P.setScreenOn(false);
  run(P, 89);
  TEST_ASSERT_EQUAL_UINT16(0, P.s.ledger.unanswered);
  run(P, 1);
  TEST_ASSERT_EQUAL_UINT16(1, P.s.ledger.unanswered);
  run(P, 200);
  TEST_ASSERT_EQUAL_UINT16(1, P.s.ledger.unanswered);  // at most one per call
  P.feedCracker();
  run(P, 1);
  TEST_ASSERT_EQUAL_UINT16(0, P.s.ledger.answered);  // already counted as unanswered
}

static void test_shown_and_answered_counts_and_bonds() {
  freshPet(P);
  makeHungry(P);
  P.setScreenOn(true);
  P.markShown(Need::Hungry);
  uint8_t bond = P.s.bond;
  P.feedCracker();
  run(P, 1);
  TEST_ASSERT_EQUAL_UINT16(1, P.s.ledger.answered);
  TEST_ASSERT_EQUAL_UINT8(bond + 2, P.s.bond);
  TEST_ASSERT_FALSE(P.s.calls[int(Need::Hungry)].active);
}

static void test_screen_on_occasions_counted_once_each() {
  freshPet(P);
  makeHungry(P);
  P.setScreenOn(true);
  P.markShown(Need::Hungry);
  P.markShown(Need::Hungry);
  TEST_ASSERT_EQUAL_UINT8(1, P.s.calls[int(Need::Hungry)].occasions);
  P.setScreenOn(false);
  P.setScreenOn(true);
  P.markShown(Need::Hungry);
  TEST_ASSERT_EQUAL_UINT8(2, P.s.calls[int(Need::Hungry)].occasions);
}

static void test_unanswered_clock_paused_while_asleep() {
  freshPet(P);
  makeHungry(P);
  P.setScreenOn(true);
  P.markShown(Need::Hungry);
  P.setScreenOn(false);
  run(P, 30);
  P.s.energy = 10;
  P.tuckIntoBed();
  run(P, 120);  // asleep: the clock does not run
  TEST_ASSERT_EQUAL(Sleep::Bed, P.s.sleep);
  TEST_ASSERT_EQUAL_UINT16(30, P.s.calls[int(Need::Hungry)].ageMin);
  TEST_ASSERT_EQUAL_UINT16(0, P.s.ledger.unanswered);
}

static void test_unanswered_clock_paused_in_quiet_hours() {
  freshPet(P);
  P.advanceTo(localAt(0, 18, 0));
  P.s.full = 10;
  P.s.energy = 90;
  P.setScreenOn(true);
  run(P, 1, true);
  P.markShown(Need::Hungry);
  run(P, 59, true);  // 18:01 -> 19:00, awake: 59 min aged... plus the 19:00 tick goes to bed
  P.wake();          // the owner keeps it up in quiet hours
  run(P, 120, true);
  TEST_ASSERT_EQUAL(Sleep::Awake, P.s.sleep);
  TEST_ASSERT_TRUE(P.inQuietHours(P.s.lastSimEpoch));
  TEST_ASSERT_TRUE(P.s.calls[int(Need::Hungry)].ageMin < 60);
  TEST_ASSERT_EQUAL_UINT16(0, P.s.ledger.unanswered);
}

static void test_unanswered_clock_paused_while_paused() {
  freshPet(P);
  makeHungry(P);
  P.setScreenOn(true);
  P.markShown(Need::Hungry);
  P.setScreenOn(false);
  run(P, 60);
  P.s.settings.paused = true;
  P.advanceTo(P.s.lastSimEpoch + 10 * kHour);
  P.s.settings.paused = false;
  TEST_ASSERT_EQUAL_UINT16(60, P.s.calls[int(Need::Hungry)].ageMin);
  run(P, 29);
  TEST_ASSERT_EQUAL_UINT16(0, P.s.ledger.unanswered);
  run(P, 1);
  TEST_ASSERT_EQUAL_UINT16(1, P.s.ledger.unanswered);
}

static void test_tired_never_becomes_unanswered() {
  freshPet(P);
  P.s.energy = 19;
  P.setScreenOn(true);
  run(P, 1, true);
  P.markShown(Need::Tired);
  run(P, 150, true);  // input every minute keeps it from napping... until Energy 0
  TEST_ASSERT_EQUAL_UINT16(0, P.s.ledger.unanswered);
}

// ------------------------------------------------------------------ quiet hours

static void test_quiet_hours_across_midnight_known_and_approx() {
  for (ClockState cs : {ClockState::Known, ClockState::Approx}) {
    freshPet(P, cs);
    TEST_ASSERT_FALSE(P.inQuietHours(localAt(0, 18, 59)));
    TEST_ASSERT_TRUE(P.inQuietHours(localAt(0, 19, 0)));
    TEST_ASSERT_TRUE(P.inQuietHours(localAt(0, 23, 59)));
    TEST_ASSERT_TRUE(P.inQuietHours(localAt(1, 0, 0)));
    TEST_ASSERT_TRUE(P.inQuietHours(localAt(1, 6, 59)));
    TEST_ASSERT_FALSE(P.inQuietHours(localAt(1, 7, 0)));
    TEST_ASSERT_FALSE(P.inQuietHours(localAt(1, 12, 0)));
  }
}

static void test_quiet_hours_never_without_clock() {
  freshPet(P, ClockState::None);
  for (uint32_t h = 0; h < 24; ++h) TEST_ASSERT_FALSE(P.inQuietHours(localAt(0, h, 0)));
}

static void test_quiet_hours_respect_tz_and_non_wrapping_window() {
  freshPet(P);
  P.s.settings.tzOffsetSec = 0;
  TEST_ASSERT_FALSE(P.inQuietHours(localAt(0, 19, 30)));  // 18:30 UTC
  TEST_ASSERT_TRUE(P.inQuietHours(localAt(0, 20, 0)));    // 19:00 UTC
  P.s.settings.tzOffsetSec = 3600;
  P.s.settings.quietStartMin = 13 * 60;
  P.s.settings.quietEndMin = 15 * 60;
  TEST_ASSERT_FALSE(P.inQuietHours(localAt(0, 12, 59)));
  TEST_ASSERT_TRUE(P.inQuietHours(localAt(0, 14, 0)));
  TEST_ASSERT_FALSE(P.inQuietHours(localAt(0, 15, 0)));
  P.s.settings.quietEndMin = 13 * 60;  // empty window
  TEST_ASSERT_FALSE(P.inQuietHours(localAt(0, 13, 0)));
}

static void test_bedtime_follows_clock_state() {
  for (ClockState cs : {ClockState::Known, ClockState::Approx}) {
    freshPet(P, cs);
    P.advanceTo(localAt(0, 19, 1));
    TEST_ASSERT_EQUAL(Sleep::Bedtime, P.s.sleep);
    P.advanceTo(localAt(1, 7, 1));
    TEST_ASSERT_EQUAL(Sleep::Awake, P.s.sleep);
  }
  freshPet(P, ClockState::None);
  P.s.energy = 100;
  P.setScreenOn(true);
  while (P.s.lastSimEpoch < localAt(0, 19, 30)) {
    P.input();
    P.advanceTo(P.s.lastSimEpoch + 60);
  }
  TEST_ASSERT_EQUAL(Sleep::Awake, P.s.sleep);  // no automatic bedtime without a clock
}

static void test_woken_in_quiet_hours_goes_back_after_20_idle_min() {
  freshPet(P);
  P.advanceTo(localAt(0, 21, 0));
  TEST_ASSERT_EQUAL(Sleep::Bedtime, P.s.sleep);
  P.wake();
  TEST_ASSERT_EQUAL(Sleep::Awake, P.s.sleep);
  run(P, 19);
  TEST_ASSERT_EQUAL(Sleep::Awake, P.s.sleep);
  run(P, 1);
  TEST_ASSERT_EQUAL(Sleep::Bedtime, P.s.sleep);
}

// ------------------------------------------------------------------ Sniffles

static void test_sniffles_from_4h_low_clean() {
  freshPet(P);
  P.s.clean = 10;
  P.s.full = P.s.joy = 100;
  P.s.health = 90;
  run(P, 239, true);
  TEST_ASSERT_FALSE(P.s.sick);
  run(P, 1, true);
  TEST_ASSERT_TRUE(P.s.sick);
  TEST_ASSERT_EQUAL(Need::Sick, P.topNeed());
}

static void test_sniffles_low_clean_needs_unbroken_4h() {
  freshPet(P);
  P.s.clean = 10;
  P.s.full = P.s.joy = 100;
  P.s.health = 90;
  run(P, 200, true);
  P.brushSweep();  // 20: the streak breaks
  run(P, 1, true);
  P.s.clean = 10;
  run(P, 239, true);
  TEST_ASSERT_FALSE(P.s.sick);
}

static void test_sniffles_from_low_health() {
  freshPet(P);
  P.s.health = 29;
  run(P, 1, true);
  TEST_ASSERT_TRUE(P.s.sick);
}

static void test_sniffles_not_while_disarmed_or_immune() {
  freshPet(P);
  P.s.armed = false;
  P.s.health = 20;
  run(P, 1, true);
  TEST_ASSERT_FALSE(P.s.sick);

  freshPet(P);
  P.s.immunityMin = 10;
  P.s.health = 20;
  run(P, 9, true);
  TEST_ASSERT_FALSE(P.s.sick);
  run(P, 1, true);
  TEST_ASSERT_TRUE(P.s.sick);
}

static void test_sniffles_hysteresis_rearms_above_45() {
  freshPet(P);
  P.s.armed = false;
  P.s.health = 45;
  run(P, 1, true);
  TEST_ASSERT_FALSE(P.s.armed);
  P.s.health = 46;
  run(P, 1, true);
  TEST_ASSERT_TRUE(P.s.armed);
}

static void test_sniffles_decay_25_percent_faster() {
  freshPet(P);
  P.s.full = 80;
  P.s.immunityMin = 0;
  P.s.sick = true;
  P.s.armed = false;
  run(P, 120, true);
  TEST_ASSERT_EQUAL_UINT8(80 - 15, P.s.full);  // 12 * 1.25
}

static void test_sniffles_cure_needs_tea_and_30_min_rest() {
  // tea but no rest
  freshPet(P);
  P.s.sick = true;
  P.s.armed = false;
  P.s.health = 40;
  P.mend();
  run(P, 120, true);
  TEST_ASSERT_TRUE(P.s.sick);

  // rest but no tea
  freshPet(P);
  P.s.sick = true;
  P.s.armed = false;
  P.s.energy = 10;
  P.tuckIntoBed();
  run(P, 60);
  TEST_ASSERT_TRUE(P.s.sick);

  // tea + 30 min rest
  freshPet(P);
  P.s.sick = true;
  P.s.armed = false;
  P.s.health = 20;
  P.s.energy = 10;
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
  freshPet(P);
  P.s.sick = true;
  P.s.armed = false;
  P.s.energy = 95;
  P.mend();
  P.tuckIntoBed();
  run(P, 30);
  TEST_ASSERT_FALSE(P.s.sick);
}

static void test_immunity_runs_on_lived_time() {
  freshPet(P);
  P.s.immunityMin = 100;
  P.s.settings.paused = true;
  P.advanceTo(kStart + 5 * kHour);
  P.s.settings.paused = false;
  TEST_ASSERT_EQUAL_UINT16(100, P.s.immunityMin);
  run(P, 40, true);
  TEST_ASSERT_EQUAL_UINT16(60, P.s.immunityMin);
}

// ------------------------------------------------------------------ Dormant

static void goDormant(Pet& p) {
  p.s.health = 1;
  p.s.full = 0;
  p.s.accHealth = 14 * 32;
  run(p, 1);
  TEST_ASSERT_TRUE(p.s.dormant);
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
  P.mend();
  P.mend();
  P.mend();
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

// ------------------------------------------------------------------ Bond

static void test_bond_nuzzle_cap_5_per_day() {
  freshPet(P);
  uint8_t joy = P.s.joy = 50;
  for (int i = 0; i < 10; ++i) TEST_ASSERT_EQUAL(Reaction::Ok, P.nuzzle());
  TEST_ASSERT_EQUAL_UINT8(5, P.s.bond);
  TEST_ASSERT_EQUAL_UINT8(joy + 15, P.s.joy);  // Joy +3 only for the first 5 a day (no spamming)
  P.s.energy = 100;
  P.advanceTo(kStart + kDay + kHour);
  P.input();
  P.wake();
  P.nuzzle();
  TEST_ASSERT_EQUAL_UINT8(6, P.s.bond);
}

static void test_bond_daily_cap_15() {
  freshPet(P);
  P.s.energy = 100;
  for (int i = 0; i < 10; ++i) P.gameResult(true);  // +2 each
  TEST_ASSERT_EQUAL_UINT8(15, P.s.bond);
  P.advanceTo(kStart + kDay + kHour);
  P.wake();
  P.gameResult(true);
  TEST_ASSERT_EQUAL_UINT8(17, P.s.bond);
}

static void test_bond_saturates_at_255() {
  freshPet(P);
  P.s.bond = 254;
  P.gameResult(false);
  TEST_ASSERT_EQUAL_UINT8(255, P.s.bond);
}

// ------------------------------------------------------------------ stages and branching

static void test_stage_clock() {
  freshPet(P);
  TEST_ASSERT_EQUAL(Stage::Pebbling, P.s.stage);
  P.s.stageLivedMin = rules::kPebblingMin - 1;
  run(P, 1, true);
  TEST_ASSERT_EQUAL(Stage::Child, P.s.stage);
  TEST_ASSERT_EQUAL_UINT32(0, P.s.stageLivedMin);
  P.s.stageLivedMin = rules::kChildMin - 2;
  run(P, 1, true);
  TEST_ASSERT_EQUAL(Stage::Child, P.s.stage);
  run(P, 1, true);
  TEST_ASSERT_NOT_EQUAL(Stage::Child, P.s.stage);
}

static void test_stage_clock_frozen_while_dormant() {
  freshPet(P);
  P.s.stageLivedMin = rules::kPebblingMin - 10;
  goDormant(P);
  run(P, 600);
  TEST_ASSERT_EQUAL(Stage::Pebbling, P.s.stage);
}

static Stage adultWith(uint16_t answered, uint16_t unanswered, uint32_t mean) {
  freshPet(P);
  P.s.stage = Stage::Child;
  P.s.stageLivedMin = rules::kChildMin - 1;
  P.s.totalLivedMin = 1;  // keep the hourly sample out of this tick
  P.s.ledger.answered = answered;
  P.s.ledger.unanswered = unanswered;
  P.s.ledger.samples = 100;
  P.s.ledger.sampleSum = mean * 100;
  run(P, 1, true);
  return P.s.stage;
}

static void test_branching() {
  TEST_ASSERT_EQUAL(Stage::Brightstone, adultWith(0, 0, 70));   // no calls = ratio 1.0
  TEST_ASSERT_EQUAL(Stage::Brightstone, adultWith(3, 1, 55));   // exactly 0.75 and 55
  TEST_ASSERT_EQUAL(Stage::Cobble, adultWith(2, 1, 80));        // 0.67
  TEST_ASSERT_EQUAL(Stage::Cobble, adultWith(10, 0, 54));       // stats too low
}

static void test_second_axis_skimmer_and_driftle() {
  // Play-heavy attentive -> Skimmer
  freshPet(P);
  P.s.stage = Stage::Child;
  P.s.stageLivedMin = rules::kChildMin - 1;
  P.s.totalLivedMin = 1;
  P.s.traits[int(Trait::Playful)] = 78;
  P.s.traits[int(Trait::Calm)] = 50;
  TEST_ASSERT_EQUAL(Stage::Skimmer, P.leaningAdult());
  run(P, 1, true);
  TEST_ASSERT_EQUAL(Stage::Skimmer, P.s.stage);
  TEST_ASSERT_EQUAL(Stage::Skimmer, P.s.adultForm);
  TEST_ASSERT_TRUE(isAdult(P.s.stage));
  // Skimmer evolves to Elder after 10 days, keeping adultForm
  P.s.stageLivedMin = rules::kElderAfterMin - 1;
  P.s.energy = 100;
  P.tick();
  TEST_ASSERT_EQUAL(Stage::Elder, P.s.stage);
  TEST_ASSERT_EQUAL(Stage::Skimmer, P.s.adultForm);

  // Calm/routine-heavy attentive -> Driftle
  freshPet(P);
  P.s.stage = Stage::Child;
  P.s.stageLivedMin = rules::kChildMin - 1;
  P.s.totalLivedMin = 1;
  P.s.traits[int(Trait::Calm)] = 80;
  P.s.traits[int(Trait::Playful)] = 50;
  TEST_ASSERT_EQUAL(Stage::Driftle, P.leaningAdult());
  run(P, 1, true);
  TEST_ASSERT_EQUAL(Stage::Driftle, P.s.stage);
  TEST_ASSERT_EQUAL(Stage::Driftle, P.s.adultForm);
  // Uneven care still yields Cobble even if Playful or Calm is high
  freshPet(P);
  P.s.stage = Stage::Child;
  P.s.traits[int(Trait::Playful)] = 95;
  P.s.ledger.answered = 1;
  P.s.ledger.unanswered = 3;
  TEST_ASSERT_EQUAL(Stage::Cobble, P.leaningAdult());
}

static void test_dew_earning_daily_cap_and_shop() {
  freshPet(P);
  // Route 1: games earn dew (+3 win, +1 loss)
  P.gameResult(true, Game::Drip);
  TEST_ASSERT_EQUAL_UINT16(3, P.s.dew);
  P.gameResult(false, Game::Drip);
  TEST_ASSERT_EQUAL_UINT16(4, P.s.dew);
  // Route 2: physical motion earns dew (+1)
  P.motionDew();
  TEST_ASSERT_EQUAL_UINT16(5, P.s.dew);
  // Buy & feed River Berry (5 dew)
  TEST_ASSERT_TRUE(P.buyBerry());
  TEST_ASSERT_EQUAL_UINT16(0, P.s.dew);
  TEST_ASSERT_EQUAL_UINT8(1, P.s.riverBerry);
  P.s.full = 50;
  P.s.joy = 50;
  uint8_t b0 = P.s.bond;
  TEST_ASSERT_EQUAL(Reaction::Ok, P.feedBerry());
  TEST_ASSERT_EQUAL_UINT8(0, P.s.riverBerry);
  TEST_ASSERT_EQUAL_UINT8(72, P.s.full);
  TEST_ASSERT_EQUAL_UINT8(70, P.s.joy);
  TEST_ASSERT_EQUAL_UINT8(b0 + 3, P.s.bond);
  TEST_ASSERT_EQUAL(Reaction::Refused, P.feedBerry());  // none left

  // Daily cap (30 dew/day)
  for (int i = 0; i < 40; ++i) P.motionDew();
  TEST_ASSERT_EQUAL_UINT8(rules::kDewDailyCap, P.s.dewToday);
  TEST_ASSERT_EQUAL_UINT16(25, P.s.dew);  // 5 spent + 25 remaining = 30 earned today

  // Themes: Dawn Mist costs 15 dew; switching back to Dusk is free
  TEST_ASSERT_TRUE(P.buyOrSelectTheme(1));
  TEST_ASSERT_EQUAL_UINT8(1, P.s.roomTheme);
  TEST_ASSERT_EQUAL_UINT16(10, P.s.dew);
  TEST_ASSERT_TRUE(P.buyOrSelectTheme(0));
  TEST_ASSERT_EQUAL_UINT8(0, P.s.roomTheme);
  TEST_ASSERT_EQUAL_UINT16(10, P.s.dew);
  TEST_ASSERT_FALSE(P.buyOrSelectTheme(2));  // Autumn Gold costs 20 > 10

  // Mystery Pebble unlocks uncollected souvenirs (15 dew each) until all 8 are owned
  P.s.dew = 200;
  for (int i = 0; i < rules::kSouvenirCount; ++i) {
    int sv = P.buyMysteryPebble();
    TEST_ASSERT_TRUE(sv >= 0 && sv < rules::kSouvenirCount);
  }
  TEST_ASSERT_EQUAL_UINT8(rules::kSouvenirCount, P.souvenirCount());
  TEST_ASSERT_EQUAL(-1, P.buyMysteryPebble());  // all 8 already collected
}

static void test_milestone_souvenirs_on_adult_and_elder() {
  freshPet(P);
  P.s.stage = Stage::Child;
  P.s.stageLivedMin = rules::kChildMin - 1;
  P.s.energy = 100;
  P.tick();
  TEST_ASSERT_TRUE(isAdult(P.s.stage));
  TEST_ASSERT_EQUAL_UINT8(1, P.souvenirCount());
  TEST_ASSERT_TRUE(P.takeSouvenir() >= 0);

  P.s.stageLivedMin = rules::kElderAfterMin - 1;
  P.s.energy = 100;
  P.tick();
  TEST_ASSERT_EQUAL(Stage::Elder, P.s.stage);
  TEST_ASSERT_EQUAL_UINT8(2, P.souvenirCount());
  TEST_ASSERT_TRUE(P.takeSouvenir() >= 0);
}

static void test_read_book() {
  freshPet(P);
  P.s.joy = 50;
  P.s.energy = 50;
  uint8_t cur0 = P.s.traits[int(Trait::Curious)];
  uint8_t calm0 = P.s.traits[int(Trait::Calm)];
  TEST_ASSERT_EQUAL(Reaction::Ok, P.readBook());
  TEST_ASSERT_TRUE(P.s.joy >= 58);
  TEST_ASSERT_EQUAL_UINT8(46, P.s.energy);
  TEST_ASSERT_EQUAL_UINT8(cur0 + 2, P.s.traits[int(Trait::Curious)]);
  TEST_ASSERT_EQUAL_UINT8(calm0 + 1, P.s.traits[int(Trait::Calm)]);
  TEST_ASSERT_EQUAL_UINT16(1, P.s.dew);
  P.s.energy = 9;
  TEST_ASSERT_EQUAL(Reaction::TooSleepy, P.readBook());
}

static void test_hatch_resets_ledger_and_samples_hourly() {
  freshPet(P);
  TEST_ASSERT_EQUAL_UINT16(0, P.s.ledger.samples);
  run(P, 120, true);
  TEST_ASSERT_EQUAL_UINT16(2, P.s.ledger.samples);
}

// ------------------------------------------------------------------ Send-off, routine, glow motif

static void test_adult_becomes_elder_after_10_days() {
  freshPet(P);
  P.s.stage = Stage::Cobble;
  P.s.stageLivedMin = 10 * 1440 - 1;
  P.s.energy = 100;
  P.tick();
  TEST_ASSERT_EQUAL(Stage::Elder, P.s.stage);
  TEST_ASSERT_EQUAL(Stage::Cobble, P.s.adultForm);
  TEST_ASSERT_FALSE(P.sendOffOffered());
}

static void test_graduate_inherits_trait() {
  pet::Pet kid;
  kid.seed(5, 9);
  kid.s.inheritedTrait = uint8_t(pet::Trait::Calm);
  kid.hatch();
  TEST_ASSERT_EQUAL(pet::Trait::Calm, kid.dominant());
}

static void test_sendoff_offered_after_10_adult_days_and_retries_after_3() {
  freshPet(P);
  P.s.stage = Stage::Elder;
  P.s.stageLivedMin = 5 * 1440 - 1;
  TEST_ASSERT_FALSE(P.sendOffOffered());
  P.s.stageLivedMin = 5 * 1440;
  TEST_ASSERT_TRUE(P.sendOffOffered());
  P.sendOffLater();
  TEST_ASSERT_FALSE(P.sendOffOffered());
  P.s.stageLivedMin += 3 * 1440;
  TEST_ASSERT_TRUE(P.sendOffOffered());
  P.s.stage = Stage::Brightstone;
  TEST_ASSERT_FALSE(P.sendOffOffered());
}

static void test_routine_histogram_marks_usual_hours() {
  freshPet(P);
  for (int d = 0; d < 5; ++d) P.noteCheckIn(localAt(d, 7, 30));
  P.noteCheckIn(localAt(0, 13, 0));
  TEST_ASSERT_EQUAL_UINT8(255, P.usualHourScore(localAt(9, 7, 10)));
  TEST_ASSERT_EQUAL_UINT8(51, P.usualHourScore(localAt(9, 13, 59)));
  TEST_ASSERT_EQUAL_UINT8(0, P.usualHourScore(localAt(9, 22, 0)));
}

static void test_glow_motif_deterministic_and_seed_dependent() {
  pet::Pet a, b, c;
  a.seed(11, 22);
  b.seed(11, 22);
  c.seed(12, 22);
  bool differs = false;
  for (int i = 0; i < 5; ++i) {
    auto x = a.motif(i), y = b.motif(i), z = c.motif(i);
    TEST_ASSERT_EQUAL_UINT8(x.colour, y.colour);
    TEST_ASSERT_EQUAL_UINT8(x.len, y.len);
    TEST_ASSERT_TRUE(x.colour < 4 && x.len >= 2 && x.len <= 5);
    differs |= x.colour != z.colour || x.len != z.len;
  }
  TEST_ASSERT_TRUE(differs);
}

static void test_eu_summer_time_boundaries() {
  // 2026: summer time from Sun 29 Mar 01:00 UTC to Sun 25 Oct 01:00 UTC
  TEST_ASSERT_FALSE(pet::Pet::euSummerTime(1774746000u - 1));  // 2026-03-29 00:59:59 UTC
  TEST_ASSERT_TRUE(pet::Pet::euSummerTime(1774746000u));       // 2026-03-29 01:00:00 UTC
  TEST_ASSERT_TRUE(pet::Pet::euSummerTime(1792890000u - 1));   // 2026-10-25 00:59:59 UTC
  TEST_ASSERT_FALSE(pet::Pet::euSummerTime(1792890000u));      // 2026-10-25 01:00:00 UTC
  TEST_ASSERT_FALSE(pet::Pet::euSummerTime(1797062400u));      // December
  pet::Pet p;
  p.updateTz(1780000000u);  // June 2026
  TEST_ASSERT_EQUAL_INT32(7200, p.s.settings.tzOffsetSec);
  p.s.settings.euSummer = false;
  p.updateTz(1780000000u);
  TEST_ASSERT_EQUAL_INT32(3600, p.s.settings.tzOffsetSec);
}

static void test_traits_leaning_favourites_and_decay() {
  freshPet(P);
  int dom = int(P.dominant());
  TEST_ASSERT_TRUE(dom < 5);  // every pet hatches with a leaning
  P.s.traits[0] = P.s.traits[1] = P.s.traits[2] = P.s.traits[3] = P.s.traits[4] = 50;
  TEST_ASSERT_EQUAL(pet::Trait::None, P.dominant());
  P.s.traits[int(pet::Trait::HungryHearted)] = 70;
  TEST_ASSERT_EQUAL(pet::Food::Cracker, P.favouriteFood());
  // Hungry-hearted: Fullness falls 10 % faster
  P.s.full = 90;
  P.s.accFull = 0;
  run(P, 200);
  uint8_t hungry = P.s.full;
  P.s.traits[int(pet::Trait::HungryHearted)] = 50;
  P.s.full = 90;
  P.s.accFull = 0;
  run(P, 200);
  TEST_ASSERT_TRUE(hungry < P.s.full);
  // favourite game gives extra Joy and nudges Playful
  P.s.traits[int(pet::Trait::Calm)] = 70;
  TEST_ASSERT_EQUAL(pet::Game::Echo, P.favouriteGame());
  P.s.joy = 40;
  P.s.energy = 90;
  uint8_t playful = P.s.traits[int(pet::Trait::Playful)];
  P.gameResult(true, pet::Game::Echo);
  TEST_ASSERT_EQUAL_UINT8(60, P.s.joy);
  TEST_ASSERT_EQUAL_UINT8(playful + 2, P.s.traits[int(pet::Trait::Playful)]);
}

static void test_two_pets_can_differ_in_personality() {
  bool different = false;
  pet::Pet a;
  a.seed(1, 1);
  a.hatch();
  for (uint64_t k = 2; k < 40 && !different; ++k) {
    pet::Pet b;
    b.seed(k, 7);
    b.hatch();
    different = b.dominant() != a.dominant() && b.favouriteFood() != a.favouriteFood();
  }
  TEST_ASSERT_TRUE(different);
}

static void test_chronotype_from_routine() {
  freshPet(P);
  TEST_ASSERT_TRUE(P.earlyBird());
  for (int d = 0; d < 5; ++d) P.noteCheckIn(localAt(d, 21, 0));
  TEST_ASSERT_FALSE(P.earlyBird());
}

static void test_wanders_off_after_48h_dormant_and_returns_with_souvenir() {
  freshPet(P);
  goDormant(P);
  run(P, 48 * 60 - 1);
  TEST_ASSERT_FALSE(P.s.wanderedOff);
  run(P, 1);
  TEST_ASSERT_TRUE(P.s.wanderedOff);
  TEST_ASSERT_EQUAL(-1, P.takeSouvenir());
  P.nuzzle();
  P.brushSweep();
  TEST_ASSERT_EQUAL(Reaction::Revived, P.mend());
  TEST_ASSERT_FALSE(P.s.wanderedOff);
  int souv = P.takeSouvenir();
  TEST_ASSERT_TRUE(souv >= 0 && souv < pet::rules::kSouvenirCount);
  TEST_ASSERT_TRUE(P.s.souvenirs & (1u << souv));
  TEST_ASSERT_EQUAL(-1, P.takeSouvenir());  // read once
}

static void test_pause_never_counts_toward_wandering() {
  freshPet(P);
  goDormant(P);
  P.s.settings.paused = true;
  P.advanceTo(P.s.lastSimEpoch + 5 * 86400);
  TEST_ASSERT_FALSE(P.s.wanderedOff);
}

static void test_exercise_costs_and_health_cap() {
  freshPet(P);
  P.s.full = P.s.clean = P.s.energy = 90;
  P.s.health = 70;
  P.gameResult(true, pet::Game::Lift);
  TEST_ASSERT_EQUAL_UINT8(86, P.s.full);
  TEST_ASSERT_EQUAL_UINT8(84, P.s.clean);  // lifting: -6
  TEST_ASSERT_EQUAL_UINT8(75, P.s.energy);  // -10 game, -5 workout
  TEST_ASSERT_EQUAL_UINT8(73, P.s.health);
  P.gameResult(false, pet::Game::Dance);
  P.gameResult(false, pet::Game::Dance);
  TEST_ASSERT_EQUAL_UINT8(76, P.s.health);  // only the first 2 workouts a day help
  TEST_ASSERT_EQUAL_UINT8(64, P.s.clean);  // two dances: -10 each
}

static void test_season_from_calendar_months_and_clockless() {
  freshPet(P);
  P.s.settings.tzOffsetSec = 0;
  // Clockless defaults to Spring + Clear
  P.s.settings.clock = pet::ClockState::None;
  TEST_ASSERT_EQUAL(pet::Season::Spring, P.season());
  TEST_ASSERT_EQUAL(pet::Weather::Clear, P.weather());

  P.s.settings.clock = pet::ClockState::Known;
  // Mid-month UTC epochs for 2026 (Jan 15 .. Dec 15)
  static const uint32_t kMonthEpochs[12] = {
      1768478400u, 1771156800u, 1773576000u, 1776254400u, 1778846400u, 1781524800u,
      1784116800u, 1786795200u, 1789473600u, 1792065600u, 1794744000u, 1797336000u};
  static const pet::Season kExpected[12] = {
      pet::Season::Winter, pet::Season::Winter, pet::Season::Spring, pet::Season::Spring,
      pet::Season::Spring, pet::Season::Summer, pet::Season::Summer, pet::Season::Summer,
      pet::Season::Autumn, pet::Season::Autumn, pet::Season::Autumn, pet::Season::Winter};
  for (int m = 0; m < 12; ++m) {
    P.s.lastSimEpoch = kMonthEpochs[m];
    TEST_ASSERT_EQUAL(kExpected[m], P.season());
  }
}

static void test_weather_deterministic_and_season_weights() {
  freshPet(P);
  P.s.settings.tzOffsetSec = 0;
  P.s.settings.clock = pet::ClockState::Known;
  uint64_t rngBefore = P.s.rngState;

  // Same 4-hour block produces identical weather; querying never mutates s.rngState
  P.s.lastSimEpoch = 1768478400u;  // 2026-01-15 12:00 UTC (Winter)
  pet::Weather w0 = P.weather();
  P.s.lastSimEpoch += 3 * 3600u;   // still in the same 12:00..15:59 block
  TEST_ASSERT_EQUAL(w0, P.weather());
  TEST_ASSERT_EQUAL_UINT64(rngBefore, P.s.rngState);

  // Sample 120 blocks in Winter: Snow occurs, Storm never occurs
  bool sawSnow = false, sawStorm = false, sawClear = false;
  for (uint32_t i = 0; i < 120; ++i) {
    P.s.lastSimEpoch = 1768478400u + i * 4u * 3600u;
    if (P.season() != pet::Season::Winter) break;
    pet::Weather w = P.weather();
    if (w == pet::Weather::Snow) sawSnow = true;
    if (w == pet::Weather::Storm) sawStorm = true;
    if (w == pet::Weather::Clear) sawClear = true;
  }
  TEST_ASSERT_TRUE(sawSnow);
  TEST_ASSERT_TRUE(sawClear);
  TEST_ASSERT_FALSE(sawStorm);

  // Sample 120 blocks in Summer: Storm occurs, Snow never occurs
  sawSnow = sawStorm = false;
  for (uint32_t i = 0; i < 120; ++i) {
    P.s.lastSimEpoch = 1781524800u + i * 4u * 3600u;  // June 2026
    if (P.season() != pet::Season::Summer) break;
    pet::Weather w = P.weather();
    if (w == pet::Weather::Snow) sawSnow = true;
    if (w == pet::Weather::Storm) sawStorm = true;
  }
  TEST_ASSERT_TRUE(sawStorm);
  TEST_ASSERT_FALSE(sawSnow);
}

static void test_weather_and_season_overrides() {
  freshPet(P);
  P.s.settings.clock = pet::ClockState::None;
  TEST_ASSERT_FALSE(P.seasonOverridden());
  TEST_ASSERT_FALSE(P.weatherOverridden());
  P.setSeasonOverride(int8_t(pet::Season::Autumn));
  P.setWeatherOverride(int8_t(pet::Weather::Storm));
  TEST_ASSERT_TRUE(P.seasonOverridden());
  TEST_ASSERT_TRUE(P.weatherOverridden());
  TEST_ASSERT_EQUAL(pet::Season::Autumn, P.season());
  TEST_ASSERT_EQUAL(pet::Weather::Storm, P.weather());
  P.setSeasonOverride(-1);
  P.setWeatherOverride(-1);
  TEST_ASSERT_FALSE(P.seasonOverridden());
  TEST_ASSERT_FALSE(P.weatherOverridden());
  TEST_ASSERT_EQUAL(pet::Season::Spring, P.season());
  TEST_ASSERT_EQUAL(pet::Weather::Clear, P.weather());
}

static void test_weather_gameplay_bonuses() {
  freshPet(P);
  P.s.full = 40;
  P.s.joy = 40;
  P.s.energy = 60;
  P.s.dew = 0;
  P.s.dewToday = 0;
  // Clear: baseline raindrop (+10 joy, 0 dew) and baseline reading (+8 joy, +1 dew)
  for (auto& t : P.s.traits) t = 50;  // neutral dominant trait
  P.setWeatherOverride(int8_t(pet::Weather::Clear));
  TEST_ASSERT_EQUAL(Reaction::Ok, P.feedRaindrop());
  TEST_ASSERT_EQUAL_UINT8(50, P.s.joy);
  TEST_ASSERT_EQUAL_UINT16(0, P.s.dew);
  TEST_ASSERT_EQUAL(Reaction::Ok, P.readBook());
  TEST_ASSERT_EQUAL_UINT8(58, P.s.joy);
  TEST_ASSERT_EQUAL_UINT16(1, P.s.dew);

  // Rain: fresh raindrop (+15 joy, +1 dew) and cozy reading (+12 joy, +1 dew)
  P.s.joy = 40;
  P.setWeatherOverride(int8_t(pet::Weather::Rain));
  TEST_ASSERT_EQUAL(Reaction::Ok, P.feedRaindrop());
  TEST_ASSERT_EQUAL_UINT8(55, P.s.joy);
  TEST_ASSERT_EQUAL_UINT16(2, P.s.dew);
  TEST_ASSERT_EQUAL(Reaction::Ok, P.readBook());
  TEST_ASSERT_EQUAL_UINT8(67, P.s.joy);
  TEST_ASSERT_EQUAL_UINT16(3, P.s.dew);

  // Snow: shakeOffSnow gives +3 joy, +1 dew once per 4-hour block; no-op outside Snow
  TEST_ASSERT_FALSE(P.shakeOffSnow());
  P.setWeatherOverride(int8_t(pet::Weather::Snow));
  uint8_t joyBefore = P.s.joy;
  uint16_t dewBefore = P.s.dew;
  TEST_ASSERT_TRUE(P.shakeOffSnow());
  TEST_ASSERT_EQUAL_UINT8(joyBefore + 3, P.s.joy);
  TEST_ASSERT_EQUAL_UINT16(dewBefore + 1, P.s.dew);
  TEST_ASSERT_FALSE(P.shakeOffSnow());  // capped in the same 4h block
  P.s.lastSimEpoch += 4u * 3600u;       // next 4h block allows it again
  TEST_ASSERT_TRUE(P.shakeOffSnow());
}

static void test_game_result_updates_personal_bests_and_clamps() {
  freshPet(P);
  // Default 2-arg call keeps best at 0 and returns false
  TEST_ASSERT_FALSE(P.gameResult(true, Game::Lift));
  TEST_ASSERT_EQUAL_UINT8(0, P.s.liftBest);

  // Even on a loss (won = false), beating 0 records a new personal best
  TEST_ASSERT_TRUE(P.gameResult(false, Game::Lift, 1));
  TEST_ASSERT_EQUAL_UINT8(1, P.s.liftBest);
  TEST_ASSERT_FALSE(P.gameResult(false, Game::Lift, 1));  // tie is not a new best

  // Dance & Drip bests + >255 saturation clamp
  TEST_ASSERT_TRUE(P.gameResult(true, Game::Dance, 9));
  TEST_ASSERT_EQUAL_UINT8(9, P.s.danceBest);
  TEST_ASSERT_TRUE(P.gameResult(true, Game::Drip, 300));
  TEST_ASSERT_EQUAL_UINT8(255, P.s.dripBest);

  // Unscored games always return false
  TEST_ASSERT_FALSE(P.gameResult(true, Game::Leaves, 3));
  TEST_ASSERT_FALSE(P.gameResult(true, Game::Echo, 7));
}

static void test_roll_day_resets_daily_caps_independently_of_bond() {
  freshPet(P);
  P.s.bondDay = 0;
  P.s.bondToday = 15;
  P.s.nuzzleToday = 5;
  P.s.exerciseToday = 2;
  P.s.dewToday = rules::kDewDailyCap;

  // Advance across day boundary (tick >= 1440) and trigger motionDew() without calling addBond(>0)
  P.s.tick = 1440;
  uint16_t dewBefore = P.s.dew;
  P.motionDew();
  TEST_ASSERT_EQUAL_UINT32(1u, P.s.bondDay);
  TEST_ASSERT_EQUAL_UINT8(0, P.s.bondToday);
  TEST_ASSERT_EQUAL_UINT8(0, P.s.nuzzleToday);
  TEST_ASSERT_EQUAL_UINT8(0, P.s.exerciseToday);
  TEST_ASSERT_EQUAL_UINT8(1, P.s.dewToday);
  TEST_ASSERT_EQUAL_UINT16(dewBefore + 1, P.s.dew);
}

int main(int, char**) {
  UNITY_BEGIN();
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
  RUN_TEST(test_snack_refusal_after_3_in_4h);
  RUN_TEST(test_full_refusal);
  RUN_TEST(test_actions_blocked_while_asleep);
  RUN_TEST(test_auto_nap_starts_after_20_idle_min_below_30);
  RUN_TEST(test_no_auto_nap_while_attended_or_energy_30);
  RUN_TEST(test_auto_nap_ends_at_70_or_on_input);
  RUN_TEST(test_energy_zero_forces_nap_immediately);
  RUN_TEST(test_energy_clamped_at_zero);
  RUN_TEST(test_games_refused_below_15);
  RUN_TEST(test_bed_lasts_until_energy_90);
  RUN_TEST(test_catch_up_10h_equals_600_steps);
  RUN_TEST(test_catch_up_carries_the_seconds_remainder);
  RUN_TEST(test_catch_up_capped_at_72h);
  RUN_TEST(test_unanchored_new_pet_does_not_catch_up);
  RUN_TEST(test_negative_elapsed_never_runs);
  RUN_TEST(test_cold_boot_then_clock_set_5_days_later);
  RUN_TEST(test_clock_stepped_back_1h_changes_nothing);
  RUN_TEST(test_clock_plus_90s_correction_adds_no_ticks);
  RUN_TEST(test_pause_freezes_everything);
  RUN_TEST(test_need_thresholds);
  RUN_TEST(test_need_priority);
  RUN_TEST(test_asleep_only_shows_sick);
  RUN_TEST(test_led_only_or_screen_off_never_counts_as_seen);
  RUN_TEST(test_unanswered_after_90_min_shown);
  RUN_TEST(test_shown_and_answered_counts_and_bonds);
  RUN_TEST(test_screen_on_occasions_counted_once_each);
  RUN_TEST(test_unanswered_clock_paused_while_asleep);
  RUN_TEST(test_unanswered_clock_paused_in_quiet_hours);
  RUN_TEST(test_unanswered_clock_paused_while_paused);
  RUN_TEST(test_tired_never_becomes_unanswered);
  RUN_TEST(test_quiet_hours_across_midnight_known_and_approx);
  RUN_TEST(test_quiet_hours_never_without_clock);
  RUN_TEST(test_quiet_hours_respect_tz_and_non_wrapping_window);
  RUN_TEST(test_bedtime_follows_clock_state);
  RUN_TEST(test_woken_in_quiet_hours_goes_back_after_20_idle_min);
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
  RUN_TEST(test_bond_nuzzle_cap_5_per_day);
  RUN_TEST(test_bond_daily_cap_15);
  RUN_TEST(test_bond_saturates_at_255);
  RUN_TEST(test_stage_clock);
  RUN_TEST(test_stage_clock_frozen_while_dormant);
  RUN_TEST(test_branching);
  RUN_TEST(test_second_axis_skimmer_and_driftle);
  RUN_TEST(test_dew_earning_daily_cap_and_shop);
  RUN_TEST(test_milestone_souvenirs_on_adult_and_elder);
  RUN_TEST(test_read_book);
  RUN_TEST(test_hatch_resets_ledger_and_samples_hourly);
  RUN_TEST(test_sendoff_offered_after_10_adult_days_and_retries_after_3);
  RUN_TEST(test_adult_becomes_elder_after_10_days);
  RUN_TEST(test_graduate_inherits_trait);
  RUN_TEST(test_wanders_off_after_48h_dormant_and_returns_with_souvenir);
  RUN_TEST(test_pause_never_counts_toward_wandering);
  RUN_TEST(test_exercise_costs_and_health_cap);
  RUN_TEST(test_routine_histogram_marks_usual_hours);
  RUN_TEST(test_glow_motif_deterministic_and_seed_dependent);
  RUN_TEST(test_eu_summer_time_boundaries);
  RUN_TEST(test_traits_leaning_favourites_and_decay);
  RUN_TEST(test_two_pets_can_differ_in_personality);
  RUN_TEST(test_chronotype_from_routine);
  RUN_TEST(test_season_from_calendar_months_and_clockless);
  RUN_TEST(test_weather_deterministic_and_season_weights);
  RUN_TEST(test_weather_and_season_overrides);
  RUN_TEST(test_weather_gameplay_bonuses);
  RUN_TEST(test_game_result_updates_personal_bests_and_clamps);
  RUN_TEST(test_roll_day_resets_daily_caps_independently_of_bond);
  return UNITY_END();
}
