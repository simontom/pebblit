// Feature 7: what a visit means for the pet itself. Spec: Rules and rewards, Quiet hours, Persistence.
#include "../pet_test_helpers.h"
#include "pals.h"
#include "party_suites.h"

namespace {

using namespace th;

Pet g_pet;  // static: the loop stack of the board is small

// --- who may come

void test_who_may_visit() {
  freshPet(g_pet);
  TEST_ASSERT_TRUE(g_pet.canVisit() == Reaction::Ok);
  g_pet.s.energy = 0;  // the supper costs nothing, so a tired, hungry or sick pet is welcome
  g_pet.s.full = 0;
  g_pet.s.sick = true;
  TEST_ASSERT_TRUE(g_pet.canVisit() == Reaction::Ok);
  g_pet.s.sleep = Sleep::Bedtime;
  TEST_ASSERT_TRUE(g_pet.canVisit() == Reaction::Asleep);
  g_pet.s.sleep = Sleep::Awake;
  g_pet.s.dormant = true;
  TEST_ASSERT_TRUE(g_pet.canVisit() == Reaction::Dormant);
  g_pet = Pet();  // still a Dewstone
  TEST_ASSERT_TRUE(g_pet.canVisit() == Reaction::Refused);
}

// --- the pet's own day

void test_the_day_key_follows_the_life_of_the_pet() {
  freshPet(g_pet);
  g_pet.s.motifSeed = 0x12345678u;
  g_pet.s.tick = 1439;
  TEST_ASSERT_EQUAL_HEX32(0x12345678u, g_pet.dayKey());
  g_pet.s.tick = 1440;
  TEST_ASSERT_EQUAL_HEX32(0x12345679u, g_pet.dayKey());
  g_pet.s.tick = 2 * 1440;
  TEST_ASSERT_EQUAL_HEX32(0x1234567Au, g_pet.dayKey());
  g_pet.s.lastSimEpoch += 30 * kDay;  // a wrong clock changes nothing
  TEST_ASSERT_EQUAL_HEX32(0x1234567Au, g_pet.dayKey());
}

void test_the_day_key_is_never_0() {  // in the stored stamp 0 means "no supper yet"
  freshPet(g_pet);
  g_pet.s.motifSeed = 5;
  g_pet.s.tick = 5 * 1440;
  TEST_ASSERT_EQUAL_HEX32(0xFFFFFFFFu, g_pet.dayKey());
  g_pet.s.tick = 4 * 1440;  // the key of the day before is 1
  TEST_ASSERT_EQUAL_HEX32(1u, g_pet.dayKey());
}

void test_minutes_to_the_next_day() {
  freshPet(g_pet);
  TEST_ASSERT_EQUAL_UINT16(1440, g_pet.minutesToNextDay());
  g_pet.s.tick = 1500;
  TEST_ASSERT_EQUAL_UINT16(1380, g_pet.minutesToNextDay());
  g_pet.s.tick = 2879;
  TEST_ASSERT_EQUAL_UINT16(1, g_pet.minutesToNextDay());
  const uint32_t today = g_pet.dayKey();
  g_pet.advanceTo(kStart + kMin);
  TEST_ASSERT_TRUE(g_pet.dayKey() != today);
}

// --- the reward

void checkGain(uint8_t joy, uint8_t dew) {
  const SupperGain gain = g_pet.supper();
  TEST_ASSERT_EQUAL_UINT8(joy, gain.joy);
  TEST_ASSERT_EQUAL_UINT8(dew, gain.dew);
}

void test_a_supper_cheers_the_pet() {
  freshPet(g_pet);
  g_pet.s.joy = 50;
  g_pet.s.traits[int(Trait::Shy)] = 50;
  PetState expected = g_pet.s;
  const SupperGain gain = g_pet.supper();
  TEST_ASSERT_EQUAL_UINT8(8, gain.joy);
  TEST_ASSERT_EQUAL_UINT8(3, gain.dew);
  expected.joy = 58;
  expected.bond = expected.bondToday = 2;
  expected.dew = expected.dewToday = 3;
  expected.traits[int(Trait::Shy)] = 49;
  TEST_ASSERT_TRUE(sameState(expected, g_pet.s));  // no food, no energy, no random number
}

void test_the_gain_near_full_joy_is_what_was_missing() {
  freshPet(g_pet);
  g_pet.s.joy = 97;
  checkGain(3, 3);
  TEST_ASSERT_EQUAL_UINT8(100, g_pet.s.joy);
  checkGain(0, 3);
  TEST_ASSERT_EQUAL_UINT8(100, g_pet.s.joy);
}

void test_the_gain_stays_inside_the_dew_limits() {
  freshPet(g_pet);
  g_pet.s.joy = 50;
  g_pet.addDew(14);  // 16 a day
  checkGain(8, 2);
  checkGain(8, 0);
  TEST_ASSERT_EQUAL_UINT16(16, g_pet.s.dew);

  freshPet(g_pet);
  g_pet.s.joy = 50;
  g_pet.s.dew = 9998;  // no purse holds more than 9999
  checkGain(8, 1);
}

void test_a_pet_in_deep_sleep_earns_nothing() {
  freshPet(g_pet);
  g_pet.s.joy = 50;
  g_pet.s.dormant = true;
  const PetState before = g_pet.s;
  checkGain(0, 0);
  TEST_ASSERT_TRUE(sameState(before, g_pet.s));
}

void test_a_dewstone_earns_nothing() {
  g_pet = Pet();
  const PetState before = g_pet.s;
  checkGain(0, 0);
  TEST_ASSERT_TRUE(sameState(before, g_pet.s));
}

void test_the_bond_of_a_supper_stays_inside_the_daily_limit() {
  freshPet(g_pet);
  g_pet.s.bond = g_pet.s.bondToday = 14;  // 15 a day
  g_pet.supper();
  TEST_ASSERT_EQUAL_UINT8(15, g_pet.s.bond);
}

// --- tea from a friend

void test_a_friend_brings_tea_once_to_a_sick_pet() {
  freshPet(g_pet);
  TEST_ASSERT_FALSE(g_pet.friendTea());  // it is well
  TEST_ASSERT_FALSE(g_pet.s.teaGiven);
  g_pet.s.sick = true;
  TEST_ASSERT_TRUE(g_pet.friendTea());
  TEST_ASSERT_TRUE(g_pet.s.teaGiven);
  TEST_ASSERT_TRUE(g_pet.s.sick);  // it still needs its rest
  TEST_ASSERT_FALSE(g_pet.friendTea());
}

void test_a_friends_tea_never_helps_to_wake_a_pet_from_deep_sleep() {
  freshPet(g_pet);
  g_pet.s.sick = true;  // it fell asleep with the Sniffles
  g_pet.s.dormant = true;
  g_pet.nuzzle();
  g_pet.brushSweep();  // a third gentle action would wake it
  const PetState before = g_pet.s;
  TEST_ASSERT_FALSE(g_pet.friendTea());
  TEST_ASSERT_TRUE(sameState(before, g_pet.s));
}

// --- keeping company: quiet hours start at 19:00

void test_it_stays_up_past_19_while_it_keeps_company() {
  freshPet(g_pet);
  g_pet.advanceTo(localAt(0, 18, 50));
  TEST_ASSERT_FALSE(g_pet.keepingCompany());
  g_pet.keepCompany(true);
  TEST_ASSERT_TRUE(g_pet.keepingCompany());
  g_pet.advanceTo(localAt(0, 19, 30));  // nobody pressed anything for 40 minutes
  TEST_ASSERT_TRUE(g_pet.s.sleep == Sleep::Awake);
}

void test_after_a_late_visit_it_goes_to_bed_20_minutes_after_the_last_press() {
  freshPet(g_pet);
  g_pet.advanceTo(localAt(0, 18, 50));
  g_pet.keepCompany(true);
  g_pet.advanceTo(localAt(0, 19, 30));
  g_pet.input();
  g_pet.keepCompany(false);
  g_pet.advanceTo(localAt(0, 19, 49));
  TEST_ASSERT_TRUE(g_pet.s.sleep == Sleep::Awake);
  g_pet.advanceTo(localAt(0, 19, 50));
  TEST_ASSERT_TRUE(g_pet.s.sleep == Sleep::Bedtime);
}

void test_a_visit_that_ends_before_19_does_not_move_bedtime() {
  freshPet(g_pet);
  g_pet.advanceTo(localAt(0, 18, 50));
  g_pet.keepCompany(true);
  g_pet.advanceTo(localAt(0, 18, 58));
  g_pet.input();
  g_pet.keepCompany(false);
  g_pet.advanceTo(localAt(0, 19, 0));
  TEST_ASSERT_TRUE(g_pet.s.sleep == Sleep::Bedtime);
}

// The simulated minute runs up to 59 s behind the clock: at 19:00:30 it may still be 18:59.
void test_leaving_right_at_19_leaves_the_20_minutes_too() {
  freshPet(g_pet);
  g_pet.advanceTo(localAt(0, 18, 50));
  g_pet.keepCompany(true);
  g_pet.advanceTo(localAt(0, 18, 59));
  g_pet.input();
  g_pet.keepCompany(false);
  g_pet.advanceTo(localAt(0, 19, 18));
  TEST_ASSERT_TRUE(g_pet.s.sleep == Sleep::Awake);
  g_pet.advanceTo(localAt(0, 19, 19));
  TEST_ASSERT_TRUE(g_pet.s.sleep == Sleep::Bedtime);
}

void test_a_visit_past_7_in_the_morning_leaves_the_next_bedtime_alone() {
  freshPet(g_pet, ClockState::Known, localAt(1, 6, 50));
  g_pet.keepCompany(true);
  g_pet.advanceTo(localAt(1, 7, 10));
  g_pet.keepCompany(false);
  g_pet.advanceTo(localAt(1, 18, 59));
  g_pet.s.sleep = Sleep::Awake;
  g_pet.s.energy = 100;  // or it would nap
  g_pet.input();         // or it would go to bed for being idle
  g_pet.advanceTo(localAt(1, 19, 0));
  TEST_ASSERT_TRUE(g_pet.s.sleep == Sleep::Bedtime);
}

void test_company_does_not_keep_a_pet_in_bed() {
  freshPet(g_pet);
  g_pet.advanceTo(localAt(0, 12, 0));
  g_pet.s.energy = 89;
  g_pet.tuckIntoBed();
  g_pet.keepCompany(true);
  g_pet.advanceTo(localAt(0, 14, 0));
  TEST_ASSERT_TRUE(g_pet.s.sleep == Sleep::Awake);
}

void test_time_with_friends_is_no_rest() {  // tea cures only with 30 minutes of rest
  freshPet(g_pet);
  g_pet.s.restMin = 29;
  g_pet.keepCompany(true);
  g_pet.advanceTo(kStart + kMin);
  TEST_ASSERT_EQUAL_UINT16(0, g_pet.s.restMin);
}

void test_a_restored_pet_keeps_nobody_company() {
  freshPet(g_pet);
  const PetState backup = g_pet.s;
  g_pet.keepCompany(true);
  TEST_ASSERT_TRUE(g_pet.restoreState(backup, kStart));
  TEST_ASSERT_FALSE(g_pet.keepingCompany());
}

void test_a_restored_pet_has_no_late_evening_behind_it() {
  freshPet(g_pet);
  g_pet.advanceTo(localAt(0, 18, 59));
  const PetState backup = g_pet.s;
  g_pet.keepCompany(true);
  g_pet.keepCompany(false);  // now it may stay up
  TEST_ASSERT_TRUE(g_pet.restoreState(backup, localAt(0, 18, 59)));
  g_pet.input();
  g_pet.advanceTo(localAt(0, 19, 0));
  TEST_ASSERT_TRUE(g_pet.s.sleep == Sleep::Bedtime);
}

void test_without_a_visit_there_is_nothing_to_stay_up_for() {
  const uint32_t evening = localAt(0, 20, 0);
  freshPet(g_pet, ClockState::Known, evening);
  g_pet.keepCompany(false);
  g_pet.advanceTo(evening + kMin);
  TEST_ASSERT_TRUE(g_pet.s.sleep == Sleep::Bedtime);
}

void test_it_naps_only_after_the_visit_when_it_is_worn_out() {
  freshPet(g_pet);
  g_pet.keepCompany(true);
  g_pet.s.energy = 1;
  g_pet.advanceTo(kStart + 30 * kMin);  // reaches Energy 0 on the way
  TEST_ASSERT_EQUAL_UINT8(0, g_pet.s.energy);
  TEST_ASSERT_TRUE(g_pet.s.sleep == Sleep::Awake);
  g_pet.keepCompany(false);
  g_pet.advanceTo(kStart + 31 * kMin);
  TEST_ASSERT_TRUE(g_pet.s.sleep == Sleep::Nap);
}

void test_a_call_does_not_age_while_it_keeps_company() {
  freshPet(g_pet);
  g_pet.s.full = 10;
  g_pet.advanceTo(kStart + kMin);
  g_pet.setScreenOn(true);
  g_pet.markShown(Need::Hungry);
  g_pet.keepCompany(true);
  g_pet.advanceTo(kStart + 121 * kMin);  // 90 minutes count as unanswered
  TEST_ASSERT_EQUAL_UINT16(0, g_pet.s.ledger.unanswered);
  g_pet.keepCompany(false);
  g_pet.advanceTo(kStart + 210 * kMin);
  TEST_ASSERT_EQUAL_UINT16(0, g_pet.s.ledger.unanswered);
  g_pet.advanceTo(kStart + 211 * kMin);
  TEST_ASSERT_EQUAL_UINT16(1, g_pet.s.ledger.unanswered);
}

// The need icon beside the leaf is a look like any other: what the supper cures counts as answered.
void test_a_bored_call_seen_at_the_leaf_is_answered_by_the_supper() {
  freshPet(g_pet);
  g_pet.s.joy = 19;
  g_pet.advanceTo(kStart + kMin);
  g_pet.setScreenOn(true);
  g_pet.keepCompany(true);
  TEST_ASSERT_TRUE(g_pet.topNeed() == Need::Bored);
  g_pet.markShown(Need::Bored);
  g_pet.supper();
  g_pet.advanceTo(kStart + 2 * kMin);
  TEST_ASSERT_EQUAL_UINT16(1, g_pet.s.ledger.answered);
}

// --- the stored day of the last supper

constexpr uint8_t kStoredPals[6] = {1, 0, 0x78, 0x56, 0x34, 0x12};

void test_the_stamp_is_six_bytes() {
  uint8_t stored[8] = {};
  const Pals pals = {0x12345678u};
  TEST_ASSERT_EQUAL_UINT32(6, encodePals(pals, stored, sizeof(stored)));
  TEST_ASSERT_EQUAL_HEX8_ARRAY(kStoredPals, stored, 6);
  TEST_ASSERT_EQUAL_UINT32(6, encodePals(pals, stored, 6));
  TEST_ASSERT_EQUAL_UINT32(0, encodePals(pals, stored, 5));
}

void test_the_stamp_is_read_back() {
  Pals pals;
  TEST_ASSERT_TRUE(decodePals(kStoredPals, 6, pals));
  TEST_ASSERT_EQUAL_HEX32(0x12345678u, pals.supperKey);
  const uint8_t ofALaterFirmware[8] = {1, 0, 0xFF, 0xEE, 0xDD, 0xCC, 9, 9};
  TEST_ASSERT_TRUE(decodePals(ofALaterFirmware, 8, pals));
  TEST_ASSERT_EQUAL_HEX32(0xCCDDEEFFu, pals.supperKey);
}

void checkUnreadable(const uint8_t* data, size_t len) {
  Pals pals = {7};
  TEST_ASSERT_FALSE(decodePals(data, len, pals));
  TEST_ASSERT_EQUAL_HEX32(0, pals.supperKey);  // no supper yet
}

void test_a_damaged_stamp_means_no_supper_yet() {
  checkUnreadable(nullptr, 0);
  checkUnreadable(kStoredPals, 0);
  checkUnreadable(kStoredPals, 5);
  const uint8_t ofAnotherVersion[6] = {2, 0, 0x78, 0x56, 0x34, 0x12};
  checkUnreadable(ofAnotherVersion, 6);
  const uint8_t erasedFlash[6] = {0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF};
  checkUnreadable(erasedFlash, 6);
}

}  // namespace

void run_pet_rule_tests() {
  UnitySetTestFile(__FILE__);
  RUN_TEST(test_who_may_visit);
  RUN_TEST(test_the_day_key_follows_the_life_of_the_pet);
  RUN_TEST(test_the_day_key_is_never_0);
  RUN_TEST(test_minutes_to_the_next_day);
  RUN_TEST(test_a_supper_cheers_the_pet);
  RUN_TEST(test_the_gain_near_full_joy_is_what_was_missing);
  RUN_TEST(test_the_gain_stays_inside_the_dew_limits);
  RUN_TEST(test_a_pet_in_deep_sleep_earns_nothing);
  RUN_TEST(test_a_dewstone_earns_nothing);
  RUN_TEST(test_the_bond_of_a_supper_stays_inside_the_daily_limit);
  RUN_TEST(test_a_friend_brings_tea_once_to_a_sick_pet);
  RUN_TEST(test_a_friends_tea_never_helps_to_wake_a_pet_from_deep_sleep);
  RUN_TEST(test_it_stays_up_past_19_while_it_keeps_company);
  RUN_TEST(test_after_a_late_visit_it_goes_to_bed_20_minutes_after_the_last_press);
  RUN_TEST(test_a_visit_that_ends_before_19_does_not_move_bedtime);
  RUN_TEST(test_leaving_right_at_19_leaves_the_20_minutes_too);
  RUN_TEST(test_a_visit_past_7_in_the_morning_leaves_the_next_bedtime_alone);
  RUN_TEST(test_company_does_not_keep_a_pet_in_bed);
  RUN_TEST(test_time_with_friends_is_no_rest);
  RUN_TEST(test_a_restored_pet_keeps_nobody_company);
  RUN_TEST(test_a_restored_pet_has_no_late_evening_behind_it);
  RUN_TEST(test_without_a_visit_there_is_nothing_to_stay_up_for);
  RUN_TEST(test_it_naps_only_after_the_visit_when_it_is_worn_out);
  RUN_TEST(test_a_call_does_not_age_while_it_keeps_company);
  RUN_TEST(test_a_bored_call_seen_at_the_leaf_is_answered_by_the_supper);
  RUN_TEST(test_the_stamp_is_six_bytes);
  RUN_TEST(test_the_stamp_is_read_back);
  RUN_TEST(test_a_damaged_stamp_means_no_supper_yet);
}
