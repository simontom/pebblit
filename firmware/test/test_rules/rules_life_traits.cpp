#include <cstring>

#include "pet_save.h"
#include "rules_suites.h"

using namespace pet;
using namespace th;
using rules_th::goDormant;
using rules_th::run;

static Pet P;

// ------------------------------------------------------------------ lifecycle, branching, Elder & send-off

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
  TEST_ASSERT_EQUAL(Stage::Teen, P.s.stage);
  TEST_ASSERT_EQUAL_UINT32(0, P.s.stageLivedMin);
  TEST_ASSERT_EQUAL_STRING("Shingle", stageName(P.s.stage));

  P.s.stageLivedMin = rules::kTeenMin - 2;
  run(P, 1, true);
  TEST_ASSERT_EQUAL(Stage::Teen, P.s.stage);
  run(P, 1, true);
  TEST_ASSERT_TRUE(isAdult(P.s.stage));
  TEST_ASSERT_EQUAL_UINT32(0, P.s.stageLivedMin);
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
  P.s.stage = Stage::Teen;
  P.s.stageLivedMin = rules::kTeenMin - 1;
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
  TEST_ASSERT_EQUAL(Stage::Brightstone, adultWith(3, 1, 45));   // exactly 0.75 and 45
  TEST_ASSERT_EQUAL(Stage::Cobble, adultWith(2, 1, 80));        // 0.67
  TEST_ASSERT_EQUAL(Stage::Cobble, adultWith(10, 0, 44));       // stats too low
}

static void test_second_axis_skimmer_and_driftle() {
  // Play-heavy attentive -> Skimmer
  freshPet(P);
  P.s.stage = Stage::Teen;
  P.s.stageLivedMin = rules::kTeenMin - 1;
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
  P.s.stage = Stage::Teen;
  P.s.stageLivedMin = rules::kTeenMin - 1;
  P.s.totalLivedMin = 1;
  P.s.traits[int(Trait::Calm)] = 80;
  P.s.traits[int(Trait::Playful)] = 50;
  TEST_ASSERT_EQUAL(Stage::Driftle, P.leaningAdult());
  run(P, 1, true);
  TEST_ASSERT_EQUAL(Stage::Driftle, P.s.stage);
  TEST_ASSERT_EQUAL(Stage::Driftle, P.s.adultForm);
  // Uneven care still yields Cobble even if Playful or Calm is high
  freshPet(P);
  P.s.stage = Stage::Teen;
  P.s.traits[int(Trait::Playful)] = 95;
  P.s.ledger.answered = 1;
  P.s.ledger.unanswered = 3;
  TEST_ASSERT_EQUAL(Stage::Cobble, P.leaningAdult());
}

static void test_milestone_souvenirs_on_adult_and_elder() {
  freshPet(P);
  P.s.stage = Stage::Child;
  P.s.stageLivedMin = rules::kChildMin - 1;
  P.s.energy = 100;
  P.tick();
  TEST_ASSERT_EQUAL(Stage::Teen, P.s.stage);
  TEST_ASSERT_EQUAL_UINT8(0, P.souvenirCount());
  TEST_ASSERT_EQUAL(-1, P.takeSouvenir());

  P.s.stageLivedMin = rules::kTeenMin - 1;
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

static void test_hatch_resets_ledger_and_samples_hourly() {
  freshPet(P);
  TEST_ASSERT_EQUAL_UINT16(0, P.s.ledger.samples);
  run(P, 120, true);
  TEST_ASSERT_EQUAL_UINT16(2, P.s.ledger.samples);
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

static void test_wanders_off_after_48h_dormant_and_returns_with_souvenir() {
  freshPet(P);
  goDormant(P);
  run(P, 16 * 60 - 1);
  TEST_ASSERT_FALSE(P.s.wanderedOff);
  run(P, 1);
  TEST_ASSERT_TRUE(P.s.wanderedOff);
  TEST_ASSERT_EQUAL(-1, P.takeSouvenir());
  P.nuzzle();
  P.brushSweep();
  TEST_ASSERT_EQUAL(Reaction::Revived, P.mend());
  TEST_ASSERT_FALSE(P.s.wanderedOff);
  int souv = P.takeSouvenir();
  TEST_ASSERT_TRUE(souv >= 0 && souv < pet::rules::kFindableSouvenirs);
  TEST_ASSERT_TRUE(P.s.souvenirs & (1u << souv));
  TEST_ASSERT_EQUAL(-1, P.takeSouvenir());  // read once
}

static void test_a_wanderer_never_brings_a_gift_of_the_visitors() {
  constexpr uint16_t kAllFindables = (1u << pet::rules::kFindableSouvenirs) - 1u;
  freshPet(P);
  for (int trip = 0; trip < 100; ++trip) {
    P.s.souvenirs = kAllFindables;
    P.s.dormant = P.s.wanderedOff = true;
    P.nuzzle();
    P.brushSweep();
    TEST_ASSERT_EQUAL(Reaction::Revived, P.mend());
    const int souv = P.takeSouvenir();  // one it has already
    TEST_ASSERT_TRUE(souv >= 0 && souv < pet::rules::kFindableSouvenirs);
    TEST_ASSERT_EQUAL_HEX16(kAllFindables, P.s.souvenirs);
  }
}

static void test_pause_never_counts_toward_wandering() {
  freshPet(P);
  goDormant(P);
  P.s.settings.paused = true;
  P.advanceTo(P.s.lastSimEpoch + 5 * 86400);
  TEST_ASSERT_FALSE(P.s.wanderedOff);
}

// ------------------------------------------------------------------ routine, motif & personality traits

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

// Visitors: daytime only, one visitor per 30-minute slot for its first 12 minutes, the same every time;
// over a few weeks both come; a greeting gives Joy/Curious and the first one a gift.
static void test_visitors_schedule_and_greeting() {
  const int32_t tz = 3600;  // CET
  const uint32_t day = 20000u * 86400u;  // a midnight UTC
  TEST_ASSERT_EQUAL(Visitor::None, visitAt(day + 3 * 3600 - tz, tz).who);    // 03:00 local: night
  TEST_ASSERT_EQUAL(Visitor::None, visitAt(day + 21 * 3600 - tz, tz).who);   // 21:00 local
  int sheep = 0, dino = 0;
  for (uint32_t t = day; t < day + 28u * 86400u; t += 60) {
    Visit v = visitAt(t, tz);
    if (v.who == Visitor::None) continue;
    int32_t local = int32_t((int64_t(t) + tz) % 86400);
    TEST_ASSERT_TRUE(local >= 8 * 3600 && local < 20 * 3600);
    TEST_ASSERT_TRUE((int64_t(t) + tz) % kVisitSlotSec < kVisitMin * 60);
    TEST_ASSERT_EQUAL(v.who, visitAt(t, tz).who);  // deterministic
    TEST_ASSERT_EQUAL(v.slot, visitAt(t + 59, tz).slot);
    (v.who == Visitor::Sheep ? sheep : dino)++;
  }
  TEST_ASSERT_TRUE(sheep > dino && dino > 0);
  TEST_ASSERT_EQUAL_STRING("sheep", visitorName(Visitor::Sheep));

  freshPet(P);
  P.s.joy = 50;
  uint8_t cur = P.s.traits[int(Trait::Curious)];
  TEST_ASSERT_EQUAL(rules::kSouvenirWool, P.greetVisitor(Visitor::Sheep));
  TEST_ASSERT_EQUAL_UINT8(52, P.s.joy);
  TEST_ASSERT_TRUE(P.s.traits[int(Trait::Curious)] >= cur);
  TEST_ASSERT_EQUAL(-1, P.greetVisitor(Visitor::Sheep));  // the wool only once
  TEST_ASSERT_EQUAL(rules::kSouvenirFossil, P.greetVisitor(Visitor::Dino));
  TEST_ASSERT_EQUAL_STRING("fossil track", souvenirName(rules::kSouvenirFossil));
  TEST_ASSERT_EQUAL(-1, P.greetVisitor(Visitor::None));
}

// A pet is named once: from its hatch on, for as long as it takes, and never again.
static void test_name_is_given_once() {
  pet::Pet p;
  p.seed(7, 9);
  TEST_ASSERT_FALSE(p.needsName());
  TEST_ASSERT_FALSE(p.giveName("Moss"));  // still a Dewstone
  TEST_ASSERT_EQUAL_STRING("", p.s.name);
  p.hatch();
  TEST_ASSERT_TRUE(p.needsName());
  TEST_ASSERT_FALSE(p.giveName(nullptr));
  TEST_ASSERT_FALSE(p.giveName("  "));
  TEST_ASSERT_FALSE(p.giveName("R2D2"));
  TEST_ASSERT_TRUE(p.needsName());  // a refused name does not use up the chance
  TEST_ASSERT_TRUE(p.giveName(" Moss "));
  TEST_ASSERT_EQUAL_STRING("Moss", p.s.name);
  TEST_ASSERT_FALSE(p.needsName());
  TEST_ASSERT_FALSE(p.giveName("Fern"));
  TEST_ASSERT_EQUAL_STRING("Moss", p.s.name);
}

static void test_unnamed_pet_waits_through_a_reboot_and_growing_up() {
  pet::Pet p;
  p.seed(7, 9);
  p.hatch();
  uint8_t buf[pet::kSaveMaxBytes] = {};
  const size_t len = pet::encodeSave(p.s, 1, buf, sizeof(buf));
  pet::Pet after;
  TEST_ASSERT_TRUE(pet::decodeSave(buf, len, after.s));
  TEST_ASSERT_TRUE(after.needsName());
  after.s.stage = pet::Stage::Cobble;
  TEST_ASSERT_TRUE(after.needsName());
  std::memcpy(after.s.name, "   ", 4);  // what is left of an unreadable name
  TEST_ASSERT_TRUE(after.needsName());
  TEST_ASSERT_TRUE(after.giveName("Fern"));
  after.s = pet::graduatedState(after.s, 0, pet::Trait::Calm);  // the next generation gets its own name
  TEST_ASSERT_FALSE(after.needsName());
  after.hatch();
  TEST_ASSERT_TRUE(after.needsName());
}

void run_rules_life_traits_tests() {
  RUN_TEST(test_visitors_schedule_and_greeting);
  UnitySetTestFile(__FILE__);
  RUN_TEST(test_name_is_given_once);
  RUN_TEST(test_unnamed_pet_waits_through_a_reboot_and_growing_up);
  RUN_TEST(test_stage_clock);
  RUN_TEST(test_stage_clock_frozen_while_dormant);
  RUN_TEST(test_branching);
  RUN_TEST(test_second_axis_skimmer_and_driftle);
  RUN_TEST(test_milestone_souvenirs_on_adult_and_elder);
  RUN_TEST(test_hatch_resets_ledger_and_samples_hourly);
  RUN_TEST(test_sendoff_offered_after_10_adult_days_and_retries_after_3);
  RUN_TEST(test_adult_becomes_elder_after_10_days);
  RUN_TEST(test_graduate_inherits_trait);
  RUN_TEST(test_wanders_off_after_48h_dormant_and_returns_with_souvenir);
  RUN_TEST(test_a_wanderer_never_brings_a_gift_of_the_visitors);
  RUN_TEST(test_pause_never_counts_toward_wandering);
  RUN_TEST(test_routine_histogram_marks_usual_hours);
  RUN_TEST(test_glow_motif_deterministic_and_seed_dependent);
  RUN_TEST(test_traits_leaning_favourites_and_decay);
  RUN_TEST(test_two_pets_can_differ_in_personality);
  RUN_TEST(test_chronotype_from_routine);
}
