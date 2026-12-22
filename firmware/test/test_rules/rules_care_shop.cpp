#include "rules_suites.h"

using namespace pet;
using namespace th;
using rules_th::run;

static Pet P;

// ------------------------------------------------------------------ refusals & blocks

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

static void test_games_refused_below_15() {
  freshPet(P);
  P.s.energy = 14;
  TEST_ASSERT_EQUAL(Reaction::TooSleepy, P.canPlay());
  P.s.energy = 15;
  TEST_ASSERT_EQUAL(Reaction::Ok, P.canPlay());
}

// ------------------------------------------------------------------ Bond, rollDay, Dew/shop, book & workouts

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
  TEST_ASSERT_TRUE(P.motionDew());
  TEST_ASSERT_EQUAL_UINT32(1u, P.s.bondDay);
  TEST_ASSERT_EQUAL_UINT8(0, P.s.bondToday);
  TEST_ASSERT_EQUAL_UINT8(0, P.s.nuzzleToday);
  TEST_ASSERT_EQUAL_UINT8(0, P.s.exerciseToday);
  TEST_ASSERT_EQUAL_UINT8(1, P.s.dewToday);
  TEST_ASSERT_EQUAL_UINT16(dewBefore + 1, P.s.dew);
  P.s.tick += 1440;  // one yesterday, one today: the count looks unchanged across midnight
  TEST_ASSERT_TRUE(P.motionDew());
}

static void test_motion_dew_reports_only_real_gains() {
  freshPet(P);
  for (int i = 0; i < rules::kDewDailyCap; ++i) TEST_ASSERT_TRUE(P.motionDew());
  TEST_ASSERT_FALSE(P.motionDew());  // capped: the UI must not save for it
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
  // Buy & feed River Berry (6 dew)
  P.motionDew();
  TEST_ASSERT_EQUAL_UINT16(6, P.s.dew);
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

  // Daily cap (16 dew/day)
  for (int i = 0; i < 40; ++i) P.motionDew();
  TEST_ASSERT_EQUAL_UINT8(rules::kDewDailyCap, P.s.dewToday);
  TEST_ASSERT_EQUAL_UINT16(10, P.s.dew);  // 6 spent + 10 remaining = 16 earned today

  // Themes: Dawn Mist costs 25 dew; switching back to Dusk is free
  P.s.dew = 30;
  TEST_ASSERT_TRUE(P.buyOrSelectTheme(1));
  TEST_ASSERT_EQUAL_UINT8(1, P.s.roomTheme);
  TEST_ASSERT_EQUAL_UINT16(5, P.s.dew);
  TEST_ASSERT_TRUE(P.buyOrSelectTheme(0));
  TEST_ASSERT_EQUAL_UINT8(0, P.s.roomTheme);
  TEST_ASSERT_EQUAL_UINT16(5, P.s.dew);
  TEST_ASSERT_FALSE(P.buyOrSelectTheme(2));  // Autumn Gold costs 35 > 5

  // Mystery Pebble unlocks uncollected souvenirs (25 dew each) until all of them are owned
  P.s.dew = uint16_t((rules::kFindableSouvenirs + 1) * rules::kMysteryCost);
  for (int i = 0; i < rules::kFindableSouvenirs; ++i) {
    int sv = P.buyMysteryPebble();
    TEST_ASSERT_TRUE(sv >= 0 && sv < rules::kFindableSouvenirs);  // never a visitor's gift
  }
  TEST_ASSERT_EQUAL_UINT8(rules::kFindableSouvenirs, P.souvenirCount());
  TEST_ASSERT_TRUE(P.allFindablesOwned());
  TEST_ASSERT_EQUAL(-1, P.buyMysteryPebble());  // all already collected
  TEST_ASSERT_EQUAL_STRING("wool tuft", pet::souvenirName(rules::kSouvenirCount - 1));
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

static void test_game_result_updates_personal_bests_and_clamps() {
  freshPet(P);
  // Default 2-arg call keeps best at 0 and returns false
  TEST_ASSERT_FALSE(P.gameResult(true, Game::Lift));
  TEST_ASSERT_EQUAL_UINT8(0, P.s.liftBest);

  // Even on a loss (won = false), beating 0 records a new personal best
  TEST_ASSERT_TRUE(P.gameResult(false, Game::Lift, 1));
  TEST_ASSERT_EQUAL_UINT8(1, P.s.liftBest);
  TEST_ASSERT_FALSE(P.gameResult(false, Game::Lift, 1));  // tie is not a new best

  // Dance, Drip & Skip bests + >255 saturation clamp
  TEST_ASSERT_TRUE(P.gameResult(true, Game::Dance, 9));
  TEST_ASSERT_EQUAL_UINT8(9, P.s.danceBest);
  TEST_ASSERT_TRUE(P.gameResult(true, Game::Drip, 300));
  TEST_ASSERT_EQUAL_UINT8(255, P.s.dripBest);
  uint8_t calmBefore = P.s.traits[int(Trait::Calm)];
  TEST_ASSERT_TRUE(P.gameResult(true, Game::Skip, 11));
  TEST_ASSERT_EQUAL_UINT8(11, P.s.skipBest);
  TEST_ASSERT_EQUAL_UINT8(calmBefore + 1, P.s.traits[int(Trait::Calm)]);
  TEST_ASSERT_FALSE(P.gameResult(true, Game::Skip, 11));  // tie is not a new best

  // Unscored games always return false
  TEST_ASSERT_FALSE(P.gameResult(true, Game::Leaves, 3));
  TEST_ASSERT_FALSE(P.gameResult(true, Game::Echo, 7));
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

static void test_rock_to_sleep_bonus_once_per_day() {
  freshPet(P);
  P.s.traits[int(Trait::Calm)] = 50;
  P.s.bond = 10;
  P.s.dew = 0;
  TEST_ASSERT_EQUAL(Reaction::Ok, P.rockToSleep());
  TEST_ASSERT_EQUAL(Sleep::Bed, P.s.sleep);
  TEST_ASSERT_EQUAL_UINT8(55, P.s.traits[int(Trait::Calm)]);  // +4 first bedtime of the day +1 cozy bonus
  TEST_ASSERT_EQUAL_UINT8(12, P.s.bond);                      // +2 bond
  TEST_ASSERT_EQUAL_UINT16(1, P.s.dew);                       // +1 dew

  // Waking and rocking again on the same day gives only Calm +1 (no Bond/Dew spam).
  P.wake();
  TEST_ASSERT_EQUAL(Reaction::Ok, P.rockToSleep());
  TEST_ASSERT_EQUAL_UINT8(56, P.s.traits[int(Trait::Calm)]);
  TEST_ASSERT_EQUAL_UINT8(12, P.s.bond);
  TEST_ASSERT_EQUAL_UINT16(1, P.s.dew);

  // Next day resets the once-per-day bonus.
  P.wake();
  P.s.tick += 1440;
  TEST_ASSERT_EQUAL(Reaction::Ok, P.rockToSleep());
  TEST_ASSERT_EQUAL_UINT8(61, P.s.traits[int(Trait::Calm)]);  // +4 first bedtime +1 cozy bonus
  TEST_ASSERT_EQUAL_UINT8(14, P.s.bond);
  TEST_ASSERT_EQUAL_UINT16(2, P.s.dew);

  // Dormant pet cannot be rocked to sleep.
  P.s.dormant = true;
  TEST_ASSERT_EQUAL(Reaction::Dormant, P.rockToSleep());
}

static void test_toss_catch_daily_cap_and_kindness() {
  freshPet(P);
  P.s.joy = 50;
  P.s.full = 60;
  P.s.clean = 70;
  P.s.energy = 80;
  P.s.health = 80;
  P.s.traits[int(Trait::Playful)] = 50;

  // First 5 toss-catches each day: +2 Joy, +1 Playful, never lowers any stat.
  for (int i = 0; i < 5; ++i) {
    TEST_ASSERT_EQUAL(Reaction::Ok, P.tossCatch());
  }
  TEST_ASSERT_EQUAL_UINT8(60, P.s.joy);
  TEST_ASSERT_EQUAL_UINT8(55, P.s.traits[int(Trait::Playful)]);
  TEST_ASSERT_EQUAL_UINT8(60, P.s.full);
  TEST_ASSERT_EQUAL_UINT8(70, P.s.clean);
  TEST_ASSERT_EQUAL_UINT8(80, P.s.energy);
  TEST_ASSERT_EQUAL_UINT8(80, P.s.health);

  // 6th toss on same day: capped on Joy/Playful, still returns Ok so splash stays fun.
  TEST_ASSERT_EQUAL(Reaction::Ok, P.tossCatch());
  TEST_ASSERT_EQUAL_UINT8(60, P.s.joy);
  TEST_ASSERT_EQUAL_UINT8(55, P.s.traits[int(Trait::Playful)]);

  // Next day (rollDay) resets the 5/day cap.
  P.s.tick += 1440;
  TEST_ASSERT_EQUAL(Reaction::Ok, P.tossCatch());
  TEST_ASSERT_EQUAL_UINT8(62, P.s.joy);
  TEST_ASSERT_EQUAL_UINT8(56, P.s.traits[int(Trait::Playful)]);

  // Asleep / Dormant / Dewstone guards.
  P.tuckIntoBed();
  TEST_ASSERT_EQUAL(Reaction::Asleep, P.tossCatch());
  P.wake();
  P.s.dormant = true;
  TEST_ASSERT_EQUAL(Reaction::Dormant, P.tossCatch());
  P.s.dormant = false;
  P.s.stage = Stage::Dewstone;
  TEST_ASSERT_EQUAL(Reaction::Refused, P.tossCatch());
}

static void test_bed_shop_buy_equip_and_bounds() {
  freshPet(P);
  TEST_ASSERT_EQUAL_UINT8(0, P.s.bedStyle);
  TEST_ASSERT_EQUAL_UINT8(1, P.s.ownedBeds);
  TEST_ASSERT_EQUAL_STRING("Moss Bed", bedName(0));
  TEST_ASSERT_EQUAL_STRING("Driftwood", bedName(1));
  TEST_ASSERT_EQUAL_STRING("Flat Fern", bedName(2));
  TEST_ASSERT_EQUAL_STRING("Wool", bedName(3));
  TEST_ASSERT_EQUAL_STRING("?", bedName(4));
  TEST_ASSERT_EQUAL_UINT8(0, bedCost(0));
  TEST_ASSERT_EQUAL_UINT8(20, bedCost(1));
  TEST_ASSERT_EQUAL_UINT8(30, bedCost(2));
  TEST_ASSERT_EQUAL_UINT8(40, bedCost(3));
  TEST_ASSERT_EQUAL_UINT8(255, bedCost(4));

  P.s.dew = 100;  // out-of-bounds rejected
  TEST_ASSERT_FALSE(P.buyOrSelectBed(rules::kBedCount));
  TEST_ASSERT_EQUAL_UINT16(100, P.s.dew);

  P.s.dew = 19;  // insufficient dew rejected
  TEST_ASSERT_FALSE(P.buyOrSelectBed(1));
  TEST_ASSERT_EQUAL_UINT8(0, P.s.bedStyle);
  TEST_ASSERT_EQUAL_UINT8(1, P.s.ownedBeds);

  P.s.dew = 25;  // buy Driftwood (20 dew), then re-equip free
  TEST_ASSERT_TRUE(P.buyOrSelectBed(1));
  TEST_ASSERT_EQUAL_UINT8(1, P.s.bedStyle);
  TEST_ASSERT_EQUAL_UINT8(0x03, P.s.ownedBeds);
  TEST_ASSERT_EQUAL_UINT16(5, P.s.dew);
  TEST_ASSERT_TRUE(P.buyOrSelectBed(0));
  TEST_ASSERT_EQUAL_UINT8(0, P.s.bedStyle);
  TEST_ASSERT_TRUE(P.buyOrSelectBed(1));
  TEST_ASSERT_EQUAL_UINT16(5, P.s.dew);

  TEST_ASSERT_FALSE(P.buyOrSelectBed(2));  // Flat Fern costs 30 dew
  P.s.dew = 30;
  TEST_ASSERT_TRUE(P.buyOrSelectBed(2));
  TEST_ASSERT_EQUAL_UINT8(2, P.s.bedStyle);
  TEST_ASSERT_EQUAL_UINT8(0x07, P.s.ownedBeds);
  TEST_ASSERT_EQUAL_UINT16(0, P.s.dew);
}

static void test_weather_and_season_observation_recording() {
  freshPet(P);
  P.setScreenOn(false);  // screen off
  TEST_ASSERT_FALSE(P.recordObservation());
  P.s.stage = Stage::Dewstone;
  P.setScreenOn(true);  // Dewstone
  TEST_ASSERT_FALSE(P.recordObservation());
  P.s.stage = Stage::Pebbling;
  P.s.settings.clock = ClockState::None;  // no clock
  TEST_ASSERT_FALSE(P.recordObservation());
  TEST_ASSERT_EQUAL_UINT8(0, P.s.weatherSeenMask);
  TEST_ASSERT_EQUAL_UINT8(0, P.s.seasonSeenMask);

  // Natural screen-on records weather & season; second call returns false
  P.s.settings.clock = ClockState::Known;
  P.setScreenOn(false);
  P.setScreenOn(true);
  uint8_t expectedW = uint8_t(1u << int(P.weather()));
  uint8_t expectedS = uint8_t(1u << int(P.season()));
  TEST_ASSERT_EQUAL_UINT8(expectedW, P.s.weatherSeenMask);
  TEST_ASSERT_EQUAL_UINT8(expectedS, P.s.seasonSeenMask);
  TEST_ASSERT_EQUAL_UINT8(1, P.weatherSeenCount());
  TEST_ASSERT_EQUAL_UINT8(1, P.seasonSeenCount());
  TEST_ASSERT_FALSE(P.recordObservation());

  // Overrides ignored independently
  P.s.weatherSeenMask = P.s.seasonSeenMask = 0;
  P.setWeatherOverride(int8_t(Weather::Storm));
  TEST_ASSERT_TRUE(P.recordObservation());
  TEST_ASSERT_EQUAL_UINT8(0, P.s.weatherSeenMask);
  TEST_ASSERT_EQUAL_UINT8(expectedS, P.s.seasonSeenMask);

  P.setWeatherOverride(-1);
  P.setSeasonOverride(int8_t(Season::Summer));
  P.s.weatherSeenMask = P.s.seasonSeenMask = 0;
  TEST_ASSERT_TRUE(P.recordObservation());
  TEST_ASSERT_EQUAL_UINT8(uint8_t(1u << int(P.weather())), P.s.weatherSeenMask);
  TEST_ASSERT_EQUAL_UINT8(0, P.s.seasonSeenMask);
  P.setSeasonOverride(-1);

  // Tick with screen on records new season when calendar advances into Spring
  P.s.lastSimEpoch += 70u * kDay;
  P.tick();
  TEST_ASSERT_TRUE((P.s.seasonSeenMask & uint8_t(1u << int(Season::Spring))) != 0);
  TEST_ASSERT_EQUAL_UINT8(1, P.seasonSeenCount());
}

void run_rules_care_shop_tests() {
  UnitySetTestFile(__FILE__);
  RUN_TEST(test_snack_refusal_after_3_in_4h);
  RUN_TEST(test_full_refusal);
  RUN_TEST(test_actions_blocked_while_asleep);
  RUN_TEST(test_games_refused_below_15);
  RUN_TEST(test_bond_nuzzle_cap_5_per_day);
  RUN_TEST(test_bond_daily_cap_15);
  RUN_TEST(test_bond_saturates_at_255);
  RUN_TEST(test_roll_day_resets_daily_caps_independently_of_bond);
  RUN_TEST(test_motion_dew_reports_only_real_gains);
  RUN_TEST(test_dew_earning_daily_cap_and_shop);
  RUN_TEST(test_read_book);
  RUN_TEST(test_exercise_costs_and_health_cap);
  RUN_TEST(test_game_result_updates_personal_bests_and_clamps);
  RUN_TEST(test_weather_gameplay_bonuses);
  RUN_TEST(test_rock_to_sleep_bonus_once_per_day);
  RUN_TEST(test_toss_catch_daily_cap_and_kindness);
  RUN_TEST(test_bed_shop_buy_equip_and_bounds);
  RUN_TEST(test_weather_and_season_observation_recording);
}
