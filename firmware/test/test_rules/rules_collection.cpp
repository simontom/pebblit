// Forms collection (schema 14): every adult form ever raised, kept across lives; the game names.
#include "rules_suites.h"

using namespace pet;
using namespace th;
using rules_th::run;

static Pet P;

static void test_growing_up_records_the_adult_form() {
  freshPet(P);
  P.s.stage = Stage::Teen;
  P.s.stageLivedMin = rules::kTeenMin - 1;
  P.s.ledger.answered = 10;
  P.s.traits[int(Trait::Playful)] = 80;
  run(P, 1, true);
  TEST_ASSERT_EQUAL(Stage::Skimmer, P.s.stage);
  TEST_ASSERT_EQUAL_UINT8(1u << 1, P.s.formsRaised);
  P.s.stageLivedMin = rules::kElderAfterMin - 1;  // becoming an Elder keeps it, adds nothing
  run(P, 1, true);
  TEST_ASSERT_EQUAL(Stage::Elder, P.s.stage);
  TEST_ASSERT_EQUAL_UINT8(1u << 1, P.s.formsRaised);
  TEST_ASSERT_EQUAL_UINT8(1, P.formsRaisedCount());
}

static void test_raise_form_ignores_non_adults_and_repeats() {
  freshPet(P);
  for (Stage st : {Stage::Dewstone, Stage::Pebbling, Stage::Child, Stage::Teen, Stage::Elder})
    TEST_ASSERT_FALSE(P.raiseForm(st));
  TEST_ASSERT_EQUAL_UINT8(0, P.s.formsRaised);
  TEST_ASSERT_TRUE(P.raiseForm(Stage::Cobble));
  TEST_ASSERT_FALSE(P.raiseForm(Stage::Cobble));
  TEST_ASSERT_EQUAL_UINT8(1u << 5, P.s.formsRaised);
  for (int i = 0; i < rules::kAdultFormCount; ++i) TEST_ASSERT_EQUAL(i, adultFormIndex(kAdultForms[i]));
  TEST_ASSERT_EQUAL(-1, adultFormIndex(Stage::Elder));
  TEST_ASSERT_EQUAL_STRING("lots of play", formHint(1));
  TEST_ASSERT_EQUAL_STRING("", formHint(6));
}

static void test_all_six_forms_give_dew_once() {
  freshPet(P);
  P.s.dew = 10;
  P.s.dewToday = rules::kDewDailyCap;  // the gift ignores the daily cap
  for (int i = 0; i < 5; ++i) P.raiseForm(kAdultForms[i]);
  TEST_ASSERT_EQUAL_UINT16(10, P.s.dew);
  TEST_ASSERT_TRUE(P.raiseForm(kAdultForms[5]));
  TEST_ASSERT_EQUAL_UINT16(10 + rules::kAllFormsDew, P.s.dew);
  TEST_ASSERT_FALSE(P.raiseForm(kAdultForms[5]));
  TEST_ASSERT_EQUAL_UINT16(10 + rules::kAllFormsDew, P.s.dew);
  TEST_ASSERT_TRUE(P.s.formsRaised & rules::kFormsGiftPaid);
  P.s.formsRaised = uint8_t(0x1F | rules::kFormsGiftPaid);  // a bit lost and found again: never paid twice
  P.raiseForm(Stage::Cobble);
  TEST_ASSERT_EQUAL_UINT16(10 + rules::kAllFormsDew, P.s.dew);
  TEST_ASSERT_FALSE(P.giveAllFormsGift());
  freshPet(P);  // a collection completed by the Journal or the seed pays once too, and the Dew cap holds
  P.s.formsRaised = rules::kFormsMask;
  P.s.dew = 9990;
  TEST_ASSERT_TRUE(P.giveAllFormsGift());
  TEST_ASSERT_EQUAL_UINT16(rules::kDewMax, P.s.dew);
  TEST_ASSERT_FALSE(P.giveAllFormsGift());
  P.s.formsRaised = 0x1F;  // five: nothing yet
  P.s.dew = 0;
  TEST_ASSERT_FALSE(P.giveAllFormsGift());
  TEST_ASSERT_EQUAL_UINT16(0, P.s.dew);
}

static void test_sanitize_seeds_without_paying_and_keeps_the_flag() {
  PetState s;
  s.stage = Stage::Cobble;
  s.formsRaised = 0x1F;
  s.dew = 5;
  sanitize(s);
  TEST_ASSERT_EQUAL_HEX8(rules::kFormsMask, s.formsRaised);  // the current adult joins, nothing paid
  TEST_ASSERT_EQUAL_UINT16(5, s.dew);
  s.formsRaised = 0xFF;
  sanitize(s);
  TEST_ASSERT_EQUAL_HEX8(rules::kFormsMask | rules::kFormsGiftPaid, s.formsRaised);
}

static void test_restore_only_adds_to_the_board_collection() {
  freshPet(P);
  P.s.stage = Stage::Glint;
  P.s.formsRaised = uint8_t((1u << 3) | (1u << 0) | rules::kFormsGiftPaid);
  P.s.settings.momentYear = 2026;
  P.s.settings.momentMask = 0x01;
  PetState backup;  // an older backup: a Teen with only Skimmer in its collection, no moments
  backup.stage = Stage::Teen;
  backup.formsRaised = 1u << 1;
  TEST_ASSERT_TRUE(P.restoreState(backup, kStart + kDay));
  TEST_ASSERT_EQUAL(Stage::Teen, P.s.stage);
  TEST_ASSERT_EQUAL_HEX8((1u << 0) | (1u << 1) | (1u << 3) | rules::kFormsGiftPaid, P.s.formsRaised);
  TEST_ASSERT_EQUAL_UINT16(2026, P.s.settings.momentYear);  // the board's moments stay too
  TEST_ASSERT_EQUAL_HEX8(0x01, P.s.settings.momentMask);
}

static void test_journal_lines_seed_forms() {
  TEST_ASSERT_EQUAL_UINT8((1u << 3) | (1u << 5), formsInJournal("Ada Glint 30d\nBo Bo Cobble 21d\nCobble Elder 3d\nxx\n"));
  TEST_ASSERT_EQUAL_UINT8(1u << 4, formsInJournal("Mo Puddingstone 25d"));  // no trailing newline
  TEST_ASSERT_EQUAL_UINT8(0, formsInJournal("Glint 3d\n"));                // a name only, no form word
  TEST_ASSERT_EQUAL_UINT8(1u << 2, formsInJournal("Ada  Driftle 12d \r\n"));  // extra spaces, CR line end
  TEST_ASSERT_EQUAL_UINT8(0, formsInJournal(""));
  TEST_ASSERT_EQUAL_UINT8(0, formsInJournal(nullptr));
}

static void test_graduation_keeps_collections_and_forms() {
  freshPet(P);
  P.s.stage = Stage::Elder;
  P.s.adultForm = Stage::Driftle;
  P.s.formsRaised = 0x05;
  P.s.dew = 77;
  P.s.souvenirs = 0x103;
  P.s.riverBerry = 4;
  P.s.ownedThemes = 0x0B;
  P.s.roomTheme = 3;
  P.s.ownedBeds = 0x05;
  P.s.bedStyle = 2;
  P.s.weatherSeenMask = 0x13;
  P.s.seasonSeenMask = 0x09;
  P.s.skipBest = 9;
  P.s.settings.momentYear = 2026;
  P.s.settings.momentMask = 0x04;
  P.s.settings.quietStartMin = 20 * 60;
  PetState n = graduatedState(P.s, 0x1234, Trait::Calm);
  TEST_ASSERT_EQUAL(Stage::Dewstone, n.stage);
  TEST_ASSERT_EQUAL_UINT8(0x05, n.formsRaised);
  TEST_ASSERT_EQUAL_UINT16(77, n.dew);
  TEST_ASSERT_EQUAL_UINT16(0x103, n.souvenirs);
  TEST_ASSERT_EQUAL_UINT8(4, n.riverBerry);
  TEST_ASSERT_EQUAL_UINT8(0x0B, n.ownedThemes);
  TEST_ASSERT_EQUAL_UINT8(3, n.roomTheme);
  TEST_ASSERT_EQUAL_UINT8(0x05, n.ownedBeds);
  TEST_ASSERT_EQUAL_UINT8(2, n.bedStyle);
  TEST_ASSERT_EQUAL_UINT8(0x13, n.weatherSeenMask);
  TEST_ASSERT_EQUAL_UINT8(0x09, n.seasonSeenMask);
  TEST_ASSERT_EQUAL_UINT16(2026, n.settings.momentYear);
  TEST_ASSERT_EQUAL_UINT8(0x04, n.settings.momentMask);
  TEST_ASSERT_EQUAL_UINT16(20 * 60, n.settings.quietStartMin);
  TEST_ASSERT_EQUAL_UINT16(0x1234, n.inheritedMotif);
  TEST_ASSERT_EQUAL_UINT8(uint8_t(Trait::Calm), n.inheritedTrait);
  TEST_ASSERT_EQUAL_UINT8(0, n.skipBest);  // game bests start over
}

static void test_favourite_game_has_a_name() {
  TEST_ASSERT_EQUAL_STRING("Three Leaves", gameName(Game::Leaves));
  TEST_ASSERT_EQUAL_STRING("Lamb Crossing", gameName(Game::Lamb));
  TEST_ASSERT_EQUAL_STRING("?", gameName(Game(7)));
  freshPet(P);
  P.s.stage = Stage::Skimmer;
  TEST_ASSERT_EQUAL_STRING("Stone Skip", gameName(P.favouriteGame()));
}

void run_rules_collection_tests() {
  UnitySetTestFile(__FILE__);
  RUN_TEST(test_growing_up_records_the_adult_form);
  RUN_TEST(test_raise_form_ignores_non_adults_and_repeats);
  RUN_TEST(test_all_six_forms_give_dew_once);
  RUN_TEST(test_sanitize_seeds_without_paying_and_keeps_the_flag);
  RUN_TEST(test_restore_only_adds_to_the_board_collection);
  RUN_TEST(test_journal_lines_seed_forms);
  RUN_TEST(test_graduation_keeps_collections_and_forms);
  RUN_TEST(test_favourite_game_has_a_name);
}
