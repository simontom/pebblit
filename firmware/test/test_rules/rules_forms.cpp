// Adult forms: which form care grows (tuned 2026-12-19) and each form's small perk (an Elder keeps its adult's).
#include "rules_suites.h"

using namespace pet;
using namespace th;
using rules_th::run;

static Pet P;

// ------------------------------------------------------------------ branching by the leading trait

static void teenWith(uint8_t curious, uint8_t playful, uint8_t foodie, uint8_t calm) {
  freshPet(P);
  P.s.stage = Stage::Teen;
  P.s.stageLivedMin = rules::kTeenMin - 1;
  P.s.totalLivedMin = 1;
  P.s.traits[int(Trait::Curious)] = curious;
  P.s.traits[int(Trait::Playful)] = playful;
  P.s.traits[int(Trait::Shy)] = 40;
  P.s.traits[int(Trait::HungryHearted)] = foodie;
  P.s.traits[int(Trait::Calm)] = calm;
}

static void test_forms_follow_the_leading_trait() {
  teenWith(76, 60, 62, 58);
  TEST_ASSERT_EQUAL(Stage::Glint, P.leaningAdult());
  run(P, 1, true);
  TEST_ASSERT_EQUAL(Stage::Glint, P.s.stage);
  TEST_ASSERT_EQUAL(Stage::Glint, P.s.adultForm);
  TEST_ASSERT_TRUE(isAdult(P.s.stage));
  TEST_ASSERT_EQUAL_STRING("Glint", stageName(P.s.stage));

  teenWith(60, 58, 80, 62);
  TEST_ASSERT_EQUAL(Stage::Puddingstone, P.leaningAdult());
  run(P, 1, true);
  TEST_ASSERT_EQUAL(Stage::Puddingstone, P.s.stage);
  TEST_ASSERT_EQUAL_STRING("Puddingstone", stageName(P.s.stage));

  teenWith(60, 62, 61, 60);  // attentive, nothing stands out
  TEST_ASSERT_EQUAL(Stage::Brightstone, P.leaningAdult());
}

static void test_forms_need_70_and_a_6_point_lead() {
  teenWith(50, 70, 60, 64);  // Playful 70, 6 ahead of Calm 64
  TEST_ASSERT_EQUAL(Stage::Skimmer, P.leaningAdult());
  teenWith(50, 70, 60, 65);  // only 5 ahead
  TEST_ASSERT_EQUAL(Stage::Brightstone, P.leaningAdult());
  teenWith(50, 69, 50, 50);  // far ahead but below 70
  TEST_ASSERT_EQUAL(Stage::Brightstone, P.leaningAdult());
  teenWith(50, 50, 50, 80);  // Calm leads
  TEST_ASSERT_EQUAL(Stage::Driftle, P.leaningAdult());
  teenWith(80, 80, 50, 50);  // a tie never picks a form
  TEST_ASSERT_EQUAL(Stage::Brightstone, P.leaningAdult());
  // Shy is not a form: a shy-leaning pet with attentive care is a Brightstone
  teenWith(50, 50, 50, 50);
  P.s.traits[int(Trait::Shy)] = 90;
  TEST_ASSERT_EQUAL(Stage::Brightstone, P.leaningAdult());
  // Missed wishes still make a Cobble, whatever leads
  teenWith(90, 50, 50, 50);
  P.s.ledger.answered = 1;
  P.s.ledger.unanswered = 3;
  TEST_ASSERT_EQUAL(Stage::Cobble, P.leaningAdult());
}

// ------------------------------------------------------------------ what grows Foodie and Calm

static void test_only_an_unneeded_meal_makes_a_foodie() {
  freshPet(P);
  P.s.traits[int(Trait::HungryHearted)] = 50;
  P.s.full = rules::kFoodieMealFull - 1;  // it needed that meal
  TEST_ASSERT_EQUAL(Reaction::Ok, P.feedCracker());
  TEST_ASSERT_EQUAL_UINT8(50, P.s.traits[int(Trait::HungryHearted)]);
  P.s.full = rules::kFoodieMealFull;  // eating for the joy of it
  TEST_ASSERT_EQUAL(Reaction::Ok, P.feedCracker());
  TEST_ASSERT_EQUAL_UINT8(51, P.s.traits[int(Trait::HungryHearted)]);
  P.s.full = 10;  // treats always count
  TEST_ASSERT_EQUAL(Reaction::Ok, P.feedRaindrop());
  TEST_ASSERT_EQUAL_UINT8(52, P.s.traits[int(Trait::HungryHearted)]);
}

static void test_first_bedtime_of_the_day_calms_most() {
  freshPet(P);
  P.s.traits[int(Trait::Calm)] = 50;
  TEST_ASSERT_EQUAL(Reaction::Ok, P.tuckIntoBed());
  TEST_ASSERT_EQUAL_UINT8(54, P.s.traits[int(Trait::Calm)]);
  P.wake();
  TEST_ASSERT_EQUAL(Reaction::Ok, P.tuckIntoBed());  // a second bed the same day
  TEST_ASSERT_EQUAL_UINT8(55, P.s.traits[int(Trait::Calm)]);
  P.wake();
  P.s.tick += 1440;  // next day: rocking to sleep counts as the first bedtime (+4, plus its daily +1)
  TEST_ASSERT_EQUAL(Reaction::Ok, P.rockToSleep());
  TEST_ASSERT_EQUAL_UINT8(60, P.s.traits[int(Trait::Calm)]);
}

// ------------------------------------------------------------------ perks

static void adultAs(Stage form, bool elder = false) {
  freshPet(P);
  P.s.stage = elder ? Stage::Elder : form;
  P.s.adultForm = form;
  P.s.full = 70;
  P.s.joy = 50;
  P.s.energy = 80;
  P.s.dewToday = 0;
  P.s.dew = 0;
}

static uint16_t dewFromReading(Stage form, bool elder = false) {
  adultAs(form, elder);
  P.readBook();
  return P.s.dew;
}

static uint16_t dewFromAGame(Stage form) {
  adultAs(form);
  P.gameResult(true, Game::Leaves);
  return P.s.dew;
}

static uint16_t dewFromAnsweredWish(Stage form) {
  adultAs(form);
  P.s.full = 10;
  run(P, 1);
  TEST_ASSERT_TRUE(P.needActive(Need::Hungry));
  P.setScreenOn(true);
  P.markShown(Need::Hungry);
  const uint16_t before = P.s.dew;
  P.feedCracker();
  P.feedCracker();
  run(P, 1);
  TEST_ASSERT_FALSE(P.needActive(Need::Hungry));
  return uint16_t(P.s.dew - before);
}

static void test_each_form_has_a_small_perk() {
  // Brightstone: +1 Dew for an answered wish
  TEST_ASSERT_EQUAL_UINT16(dewFromAnsweredWish(Stage::Cobble) + 1u, dewFromAnsweredWish(Stage::Brightstone));
  // Skimmer: +1 Dew per game, and Stone Skip is its favourite game
  TEST_ASSERT_EQUAL_UINT16(dewFromAGame(Stage::Brightstone) + 1u, dewFromAGame(Stage::Skimmer));
  adultAs(Stage::Skimmer);
  TEST_ASSERT_EQUAL(Game::Skip, P.favouriteGame());
  // Glint: reading finds one more Dew (an Elder keeps its adult's perk)
  TEST_ASSERT_EQUAL_UINT16(dewFromReading(Stage::Brightstone) + 1u, dewFromReading(Stage::Glint));
  TEST_ASSERT_EQUAL_UINT16(dewFromReading(Stage::Brightstone) + 1u, dewFromReading(Stage::Glint, true));
  // Puddingstone: a meal gives +4 Joy more
  adultAs(Stage::Brightstone);
  P.feedCracker();
  const uint8_t joyBright = P.s.joy;
  adultAs(Stage::Puddingstone);
  P.feedCracker();
  TEST_ASSERT_EQUAL_UINT8(joyBright + 4, P.s.joy);
  // Cobble: a burr event costs Clean 18 instead of 20
  for (Stage f : {Stage::Brightstone, Stage::Cobble}) {
    adultAs(f);
    P.s.clean = 80;
    P.s.mossTimer[0] = 1;
    P.s.mossTimer[1] = 0;
    run(P, 1);
    TEST_ASSERT_EQUAL_UINT8(f == Stage::Cobble ? 62 : 60, P.s.clean);
  }
  // Driftle: rests a quarter faster in bed
  uint8_t gained[2] = {};
  int i = 0;
  for (Stage f : {Stage::Brightstone, Stage::Driftle}) {
    adultAs(f);
    P.s.energy = 20;
    P.tuckIntoBed();
    run(P, 80);
    gained[i++] = uint8_t(P.s.energy - 20);
  }
  TEST_ASSERT_EQUAL_UINT8(40, gained[0]);  // +1 per 2 min
  TEST_ASSERT_EQUAL_UINT8(50, gained[1]);
  // Before adulthood nothing applies, nor for an Elder without a valid adult form
  freshPet(P);
  for (Stage st : {Stage::Pebbling, Stage::Child, Stage::Teen}) {
    P.s.stage = st;
    TEST_ASSERT_EQUAL(Stage::Dewstone, P.perkForm());
  }
  P.s.stage = Stage::Elder;
  P.s.adultForm = Stage::Child;
  TEST_ASSERT_EQUAL(Stage::Dewstone, P.perkForm());
}

// ------------------------------------------------------------------ attentive: rarely low or sick

static Stage adultWithLow(uint16_t samples, uint16_t low) {
  teenWith(50, 50, 50, 50);
  P.s.ledger.answered = 10;
  P.s.ledger.samples = samples;
  P.s.ledger.sampleSum = 70u * samples;
  P.s.ledger.lowSamples = low;
  return P.leaningAdult();
}

static void test_attentive_means_rarely_low_or_sick() {
  TEST_ASSERT_EQUAL(Stage::Brightstone, adultWithLow(20, 2));  // 1 in 10
  TEST_ASSERT_EQUAL(Stage::Cobble, adultWithLow(20, 3));
  // the hourly sample counts a sick hour and an hour with the mean below 25, not one at 25
  freshPet(P);
  P.s.full = P.s.joy = P.s.clean = P.s.energy = 80;
  P.s.sick = true;
  P.s.totalLivedMin = 59;
  run(P, 1);
  TEST_ASSERT_EQUAL_UINT16(1, P.s.ledger.lowSamples);
  P.s.sick = false;
  P.s.full = P.s.joy = 26;  // mean 25 even if one meter ticks down this minute
  P.s.clean = P.s.energy = 25;
  P.s.totalLivedMin = 119;
  run(P, 1);
  TEST_ASSERT_EQUAL_UINT16(1, P.s.ledger.lowSamples);
  P.s.full = P.s.joy = P.s.clean = P.s.energy = 23;
  P.s.totalLivedMin = 179;
  run(P, 1);
  TEST_ASSERT_EQUAL_UINT16(2, P.s.ledger.lowSamples);
}

void run_rules_forms_tests() {
  UnitySetTestFile(__FILE__);
  RUN_TEST(test_forms_follow_the_leading_trait);
  RUN_TEST(test_forms_need_70_and_a_6_point_lead);
  RUN_TEST(test_only_an_unneeded_meal_makes_a_foodie);
  RUN_TEST(test_first_bedtime_of_the_day_calms_most);
  RUN_TEST(test_each_form_has_a_small_perk);
  RUN_TEST(test_attentive_means_rarely_low_or_sick);
}
