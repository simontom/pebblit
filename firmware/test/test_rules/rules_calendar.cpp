// Calendar moments: six fixed local dates, exact clock only, each gift once a year.
#include "rules_suites.h"
#include "pet_save.h"
#include "time_math.h"

using namespace pet;
using namespace th;

static Pet P;

// UTC epoch of a local date and time at the given offset.
static uint32_t at(int y, unsigned mo, unsigned d, unsigned hh, unsigned mm, int32_t tz = 3600) {
  return uint32_t(int64_t(daysFromCivil(y, mo, d)) * 86400 + hh * 3600 + mm * 60 - tz);
}

static void petOn(uint32_t epoch, ClockState cs = ClockState::Known) {
  freshPet(P, cs, epoch);
  P.s.stage = Stage::Brightstone;
  P.s.joy = 50;
}

static void test_moment_fixed_dates() {
  TEST_ASSERT_EQUAL(Moment::WinterSolstice, momentOn(12, 21));
  TEST_ASSERT_EQUAL(Moment::WinterFeast, momentOn(12, 24));
  TEST_ASSERT_EQUAL(Moment::YearsEnd, momentOn(12, 31));
  TEST_ASSERT_EQUAL(Moment::SpringEquinox, momentOn(3, 20));
  TEST_ASSERT_EQUAL(Moment::Midsummer, momentOn(6, 21));
  TEST_ASSERT_EQUAL(Moment::AutumnEquinox, momentOn(9, 23));
  TEST_ASSERT_EQUAL(Moment::None, momentOn(12, 22));
  TEST_ASSERT_EQUAL(Moment::None, momentOn(2, 29));
  TEST_ASSERT_EQUAL(Moment::None, momentOn(7, 1));
  TEST_ASSERT_EQUAL_STRING("Year's End", momentName(Moment::YearsEnd));
  TEST_ASSERT_EQUAL_STRING("", momentName(Moment::None));
  for (int i = 1; i <= kMomentCount; ++i) TEST_ASSERT_TRUE(strlen(momentToast(Moment(i))) <= 24);
}

static void test_moment_day_starts_at_six() {
  petOn(at(2027, 1, 1, 0, 30));  // New Year's night still belongs to Year's End
  TEST_ASSERT_EQUAL(Moment::YearsEnd, P.moment());
  petOn(at(2027, 1, 1, 6, 0));
  TEST_ASSERT_EQUAL(Moment::None, P.moment());
  petOn(at(2026, 12, 22, 5, 59));
  TEST_ASSERT_EQUAL(Moment::WinterSolstice, P.moment());
  petOn(at(2026, 12, 21, 5, 59));
  TEST_ASSERT_EQUAL(Moment::None, P.moment());
  // summer time (CEST, +2 h): 21.6. 05:30 local is still the 20th's moment day
  freshPet(P, ClockState::Known, at(2027, 6, 21, 5, 30, 7200));
  P.s.settings.tzOffsetSec = 7200;
  TEST_ASSERT_EQUAL(Moment::None, P.moment());
  P.s.lastSimEpoch = at(2027, 6, 21, 6, 30, 7200);
  TEST_ASSERT_EQUAL(Moment::Midsummer, P.moment());
}

static void test_celebrate_needs_known_clock() {
  for (ClockState cs : {ClockState::None, ClockState::Approx}) {
    petOn(at(2026, 12, 21, 18, 0), cs);
    PetState before = P.s;
    TEST_ASSERT_EQUAL(Moment::None, P.moment());
    TEST_ASSERT_EQUAL(Moment::None, P.celebrateMoment());
    TEST_ASSERT_TRUE(sameState(before, P.s));
  }
}

static void test_celebrate_once_per_year_and_after_reboot() {
  petOn(at(2026, 12, 21, 18, 0));
  uint16_t dew = P.s.dew;
  uint8_t bond = P.s.bond;
  uint64_t rng = P.s.rngState;
  TEST_ASSERT_EQUAL(Moment::WinterSolstice, P.celebrateMoment());
  TEST_ASSERT_EQUAL_UINT8(55, P.s.joy);
  TEST_ASSERT_EQUAL_UINT8(bond + 2, P.s.bond);
  TEST_ASSERT_EQUAL_UINT16(dew + 3, P.s.dew);
  TEST_ASSERT_EQUAL_UINT16(2026, P.s.settings.momentYear);
  TEST_ASSERT_TRUE(P.s.rngState == rng);
  TEST_ASSERT_EQUAL(Moment::None, P.celebrateMoment());
  TEST_ASSERT_EQUAL_UINT8(55, P.s.joy);
  // through a save and load (a reboot), still nothing twice
  uint8_t buf[kSaveMaxBytes] = {};
  size_t len = encodeSave(P.s, 1u, buf, sizeof(buf));
  Pet Q;
  TEST_ASSERT_TRUE(decodeSave(buf, len, Q.s, nullptr));
  TEST_ASSERT_EQUAL(Moment::None, Q.celebrateMoment());
  // a different moment the same year is its own gift
  P.s.lastSimEpoch = at(2026, 12, 31, 21, 0);
  TEST_ASSERT_EQUAL(Moment::YearsEnd, P.celebrateMoment());
  TEST_ASSERT_EQUAL_UINT8(0x05, P.s.settings.momentMask);
}

static void test_celebrate_next_year_again_and_never_backwards() {
  petOn(at(2026, 12, 21, 18, 0));
  P.celebrateMoment();
  P.s.lastSimEpoch = at(2027, 12, 21, 18, 0);
  TEST_ASSERT_EQUAL(Moment::WinterSolstice, P.celebrateMoment());
  TEST_ASSERT_EQUAL_UINT16(2027, P.s.settings.momentYear);
  TEST_ASSERT_EQUAL_UINT8(0x01, P.s.settings.momentMask);
  P.s.lastSimEpoch = at(2026, 12, 31, 21, 0);  // the clock set back a year
  TEST_ASSERT_EQUAL(Moment::None, P.celebrateMoment());
  TEST_ASSERT_EQUAL_UINT16(2027, P.s.settings.momentYear);
}

static void test_celebrate_gifts_and_limits() {
  petOn(at(2026, 12, 24, 16, 0));  // the feast: a River Berry
  P.s.riverBerry = 2;
  TEST_ASSERT_EQUAL(Moment::WinterFeast, P.celebrateMoment());
  TEST_ASSERT_EQUAL_UINT8(3, P.s.riverBerry);
  petOn(at(2026, 12, 24, 16, 0));  // a full jar gives Dew instead
  P.s.riverBerry = rules::kBerryMax;
  uint16_t dew = P.s.dew;
  P.celebrateMoment();
  TEST_ASSERT_EQUAL_UINT8(rules::kBerryMax, P.s.riverBerry);
  TEST_ASSERT_EQUAL_UINT16(dew + 3, P.s.dew);
  petOn(at(2027, 3, 20, 12, 0));  // the daily Dew cap still holds; the moment is still marked
  P.s.dewToday = rules::kDewDailyCap;
  P.s.bondDay = P.s.tick / 1440;
  dew = P.s.dew;
  TEST_ASSERT_EQUAL(Moment::SpringEquinox, P.celebrateMoment());
  TEST_ASSERT_EQUAL_UINT16(dew, P.s.dew);
  TEST_ASSERT_EQUAL_UINT8(53, P.s.joy);
}

static void test_each_moment_gift() {
  struct Case { int y; unsigned mo, d; Moment m; uint8_t joy, bond, dew; };
  const Case kCases[] = {{2026, 12, 21, Moment::WinterSolstice, 5, 2, 3}, {2026, 12, 31, Moment::YearsEnd, 5, 2, 3},
                         {2027, 3, 20, Moment::SpringEquinox, 3, 0, 3},    {2027, 6, 21, Moment::Midsummer, 5, 0, 3},
                         {2027, 9, 23, Moment::AutumnEquinox, 3, 0, 3}};
  for (const Case& k : kCases) {
    petOn(at(k.y, k.mo, k.d, 12, 0));
    uint8_t bond = P.s.bond;
    uint16_t dew = P.s.dew;
    TEST_ASSERT_EQUAL(k.m, P.celebrateMoment());
    TEST_ASSERT_EQUAL_UINT8(50 + k.joy, P.s.joy);
    TEST_ASSERT_EQUAL_UINT8(bond + k.bond, P.s.bond);
    TEST_ASSERT_EQUAL_UINT16(dew + k.dew, P.s.dew);
  }
}

static void test_clock_corrected_back_frees_the_year() {
  petOn(at(2027, 12, 21, 18, 0));  // the clock set a year ahead by mistake
  TEST_ASSERT_EQUAL(Moment::WinterSolstice, P.celebrateMoment());
  uint32_t wrong = P.s.lastSimEpoch, right = at(2026, 12, 21, 18, 5);
  P.onClockStepped(wrong, right);
  TEST_ASSERT_EQUAL_UINT32(right, P.s.lastSimEpoch);
  TEST_ASSERT_EQUAL_UINT16(0, P.s.settings.momentYear);
  TEST_ASSERT_EQUAL(Moment::WinterSolstice, P.celebrateMoment());  // this year's solstice still counts
  P.onClockStepped(right, right + kHour);  // a small step within the year changes nothing
  TEST_ASSERT_EQUAL_UINT16(2026, P.s.settings.momentYear);
  TEST_ASSERT_EQUAL_HEX8(0x01, P.s.settings.momentMask);
}

static void test_celebrate_skips_dewstone_dormant_paused() {
  petOn(at(2026, 12, 21, 18, 0));
  P.s.stage = Stage::Dewstone;
  TEST_ASSERT_EQUAL(Moment::None, P.celebrateMoment());
  petOn(at(2026, 12, 21, 18, 0));
  P.s.dormant = true;
  TEST_ASSERT_EQUAL(Moment::None, P.celebrateMoment());
  petOn(at(2026, 12, 21, 18, 0));
  P.s.settings.paused = true;
  TEST_ASSERT_EQUAL(Moment::None, P.celebrateMoment());
  TEST_ASSERT_EQUAL_UINT8(0, P.s.settings.momentMask);
}

static void test_celebrate_keeps_sleep() {
  petOn(at(2026, 12, 21, 22, 0));
  P.s.sleep = Sleep::Bedtime;
  P.s.idleMin = 40;
  TEST_ASSERT_EQUAL(Moment::WinterSolstice, P.celebrateMoment());
  TEST_ASSERT_EQUAL(Sleep::Bedtime, P.s.sleep);
  TEST_ASSERT_EQUAL_UINT16(40, P.s.idleMin);
}

static void test_override_is_visual_only() {
  petOn(at(2026, 7, 1, 12, 0));
  P.setMomentOverride(int8_t(Moment::YearsEnd));
  TEST_ASSERT_TRUE(P.momentOverridden());
  TEST_ASSERT_EQUAL(Moment::YearsEnd, P.moment());
  TEST_ASSERT_EQUAL(Moment::None, P.celebrateMoment());
  P.setMomentOverride(0);
  TEST_ASSERT_EQUAL(Moment::None, P.moment());
  P.setMomentOverride(-1);
  TEST_ASSERT_FALSE(P.momentOverridden());
  P.setMomentOverride(9);
  TEST_ASSERT_FALSE(P.momentOverridden());
}

void run_rules_calendar_tests() {
  UnitySetTestFile(__FILE__);
  RUN_TEST(test_moment_fixed_dates);
  RUN_TEST(test_moment_day_starts_at_six);
  RUN_TEST(test_celebrate_needs_known_clock);
  RUN_TEST(test_celebrate_once_per_year_and_after_reboot);
  RUN_TEST(test_celebrate_next_year_again_and_never_backwards);
  RUN_TEST(test_celebrate_gifts_and_limits);
  RUN_TEST(test_each_moment_gift);
  RUN_TEST(test_clock_corrected_back_frees_the_year);
  RUN_TEST(test_celebrate_skips_dewstone_dormant_paused);
  RUN_TEST(test_celebrate_keeps_sleep);
  RUN_TEST(test_override_is_visual_only);
}
