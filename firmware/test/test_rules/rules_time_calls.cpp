#include "rules_suites.h"

using namespace pet;
using namespace th;
using rules_th::run;

static Pet P;

// ------------------------------------------------------------------ catch-up, clock & pause

static void careAtStart(Pet& p) {
  p.s.full = 40;
  p.feedCracker();  // uses the RNG and schedules a burr event
  p.feedRaindrop();
}

static void test_catch_up_10h_equals_600_steps() {
  Pet a, b, c;
  freshPet(a); freshPet(b); freshPet(c);
  careAtStart(a); careAtStart(b); careAtStart(c);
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
  P = Pet(); P.seed(1, 2); P.hatch();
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

static void test_cold_boot_then_clock_set_5_days_later() {
  freshPet(P);
  run(P, 120, true);
  PetState saved = P.s;  // what NVS holds
  Pet boot; boot.s = saved;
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

// ------------------------------------------------------------------ needs & calls

static void test_need_thresholds() {
  freshPet(P);
  P.s.full = 25; TEST_ASSERT_FALSE(P.needActive(Need::Hungry));
  P.s.full = 24; TEST_ASSERT_TRUE(P.needActive(Need::Hungry));
  P.s.clean = 25; TEST_ASSERT_FALSE(P.needActive(Need::Mossy));
  P.s.clean = 24; TEST_ASSERT_TRUE(P.needActive(Need::Mossy));
  P.s.joy = 25; TEST_ASSERT_FALSE(P.needActive(Need::Bored));
  P.s.joy = 24; TEST_ASSERT_TRUE(P.needActive(Need::Bored));
  P.s.energy = 20; TEST_ASSERT_FALSE(P.needActive(Need::Tired));
  P.s.energy = 19; TEST_ASSERT_TRUE(P.needActive(Need::Tired));
  P.s.sick = true; TEST_ASSERT_TRUE(P.needActive(Need::Sick));
}

static void test_need_priority() {
  freshPet(P);
  P.s.sick = true; P.s.full = P.s.energy = P.s.clean = P.s.joy = 10;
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
  freshPet(P); P.s.full = P.s.energy = 10;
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
  freshPet(P); makeHungry(P); P.setScreenOn(false);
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
  freshPet(P); makeHungry(P);
  P.setScreenOn(true); P.markShown(Need::Hungry); P.setScreenOn(false);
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
  freshPet(P); makeHungry(P);
  P.setScreenOn(true); P.markShown(Need::Hungry);
  uint8_t bond = P.s.bond;
  P.feedCracker();
  run(P, 1);
  TEST_ASSERT_EQUAL_UINT16(1, P.s.ledger.answered);
  TEST_ASSERT_EQUAL_UINT8(bond + 2, P.s.bond);
  TEST_ASSERT_FALSE(P.s.calls[int(Need::Hungry)].active);
}

static void test_screen_on_occasions_counted_once_each() {
  freshPet(P); makeHungry(P); P.setScreenOn(true);
  P.markShown(Need::Hungry);
  P.markShown(Need::Hungry);
  TEST_ASSERT_EQUAL_UINT8(1, P.s.calls[int(Need::Hungry)].occasions);
  P.setScreenOn(false); P.setScreenOn(true); P.markShown(Need::Hungry);
  TEST_ASSERT_EQUAL_UINT8(2, P.s.calls[int(Need::Hungry)].occasions);
}

static void test_unanswered_clock_paused_while_asleep() {
  freshPet(P); makeHungry(P);
  P.setScreenOn(true); P.markShown(Need::Hungry); P.setScreenOn(false);
  run(P, 30);
  P.s.energy = 10; P.tuckIntoBed();
  run(P, 120);  // asleep: the clock does not run
  TEST_ASSERT_EQUAL(Sleep::Bed, P.s.sleep);
  TEST_ASSERT_EQUAL_UINT16(30, P.s.calls[int(Need::Hungry)].ageMin);
  TEST_ASSERT_EQUAL_UINT16(0, P.s.ledger.unanswered);
}

static void test_unanswered_clock_paused_in_quiet_hours() {
  freshPet(P);
  P.advanceTo(localAt(0, 18, 0));
  P.s.full = 10; P.s.energy = 90; P.setScreenOn(true);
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
  freshPet(P); makeHungry(P);
  P.setScreenOn(true); P.markShown(Need::Hungry); P.setScreenOn(false);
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
  freshPet(P); P.s.energy = 19; P.setScreenOn(true);
  run(P, 1, true);
  P.markShown(Need::Tired);
  run(P, 150, true);  // input every minute keeps it from napping... until Energy 0
  TEST_ASSERT_EQUAL_UINT16(0, P.s.ledger.unanswered);
}

// ------------------------------------------------------------------ quiet hours, EU DST, seasons & weather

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
  P.s.settings.quietStartMin = 13 * 60; P.s.settings.quietEndMin = 15 * 60;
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
  freshPet(P, ClockState::None); P.s.energy = 100; P.setScreenOn(true);
  while (P.s.lastSimEpoch < localAt(0, 19, 30)) {
    P.input();
    P.advanceTo(P.s.lastSimEpoch + 60);
  }
  TEST_ASSERT_EQUAL(Sleep::Awake, P.s.sleep);  // no automatic bedtime without a clock
}

static void test_woken_in_quiet_hours_goes_back_after_20_idle_min() {
  freshPet(P); P.advanceTo(localAt(0, 21, 0));
  TEST_ASSERT_EQUAL(Sleep::Bedtime, P.s.sleep);
  P.wake();
  TEST_ASSERT_EQUAL(Sleep::Awake, P.s.sleep);
  run(P, 19);
  TEST_ASSERT_EQUAL(Sleep::Awake, P.s.sleep);
  run(P, 1);
  TEST_ASSERT_EQUAL(Sleep::Bedtime, P.s.sleep);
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

static void test_season_from_calendar_months_and_clockless() {
  freshPet(P); P.s.settings.tzOffsetSec = 0; P.s.settings.clock = pet::ClockState::None;
  // Clockless defaults to Spring + Clear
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
  freshPet(P); P.s.settings.tzOffsetSec = 0; P.s.settings.clock = pet::ClockState::Known;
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
  freshPet(P); P.s.settings.clock = pet::ClockState::None;
  TEST_ASSERT_FALSE(P.seasonOverridden());
  TEST_ASSERT_FALSE(P.weatherOverridden());
  P.setSeasonOverride(int8_t(pet::Season::Autumn)); P.setWeatherOverride(int8_t(pet::Weather::Storm));
  TEST_ASSERT_TRUE(P.seasonOverridden());
  TEST_ASSERT_TRUE(P.weatherOverridden());
  TEST_ASSERT_EQUAL(pet::Season::Autumn, P.season());
  TEST_ASSERT_EQUAL(pet::Weather::Storm, P.weather());
  P.setSeasonOverride(-1); P.setWeatherOverride(-1);
  TEST_ASSERT_FALSE(P.seasonOverridden());
  TEST_ASSERT_FALSE(P.weatherOverridden());
  TEST_ASSERT_EQUAL(pet::Season::Spring, P.season());
  TEST_ASSERT_EQUAL(pet::Weather::Clear, P.weather());
}

void run_rules_time_calls_tests() {
  UnitySetTestFile(__FILE__);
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
  RUN_TEST(test_eu_summer_time_boundaries);
  RUN_TEST(test_season_from_calendar_months_and_clockless);
  RUN_TEST(test_weather_deterministic_and_season_weights);
  RUN_TEST(test_weather_and_season_overrides);
}
