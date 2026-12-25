// Feature 7: every line, box and key of a party fits its place, also with the widest names and numbers.
#include <cstdio>
#include <cstring>

#include "../pet_test_helpers.h"
#include "party_page.h"
#include "party_suites.h"
#include "party_text.h"
#include "supper_bench.h"
#include "supper_show.h"

namespace {

using namespace pet;

const char* say(PartyText what, const TextArgs& args = {}) {
  static char line[40];
  partyText(what, args, line, sizeof(line));
  return line;
}

size_t widthOf(TextPlace place) {
  switch (place) {
    case TextPlace::Strip: return 26;
    case TextPlace::Box: return 25;
    default: return 8;
  }
}

bool printable(const char* text) {  // the font has no other letters
  for (; *text; ++text)
    if (*text < ' ' || *text > '~') return false;
  return true;
}

void test_every_text_fits_its_place() {
  for (unsigned i = 0; i < kPartyTexts; ++i) {
    const PartyText what = PartyText(i);
    TextArgs widest{"WWWWWWWW", "WWWWWWWW", 4, 4};
    if (what == PartyText::Invitation) widest.b = "Lamb Crossing";
    if (what == PartyText::GameStarts) widest.b = "Lamb Crossing";
    if (what == PartyText::Together) widest = {"", unitName(Game::Lamb, 240), 240, 0};
    const char* line = say(what, widest);
    TEST_ASSERT_TRUE_MESSAGE(line[0] && printable(line) && !std::strpbrk(line, "{}"), line);
    TEST_ASSERT_LESS_OR_EQUAL_UINT32_MESSAGE(widthOf(placeOf(what)), std::strlen(line), line);
  }
}

void test_names_and_numbers_go_where_they_belong() {
  TEST_ASSERT_EQUAL_STRING("a calm river today", say(PartyText::CalmRiver));
  TEST_ASSERT_EQUAL_STRING("MOSS set a leaf", say(PartyText::SetByFriend, {"MOSS", "", 0, 0}));
  TEST_ASSERT_EQUAL_STRING("3 of 4 here", say(PartyText::HereOf, {"", "", 3, 4}));
  TEST_ASSERT_EQUAL_STRING("PIP feeds MOSS!", say(PartyText::Feeds, {"PIP", "MOSS", 0, 0}));
  TEST_ASSERT_EQUAL_STRING("MOSS: Lamb Crossing?", say(PartyText::Invitation, {"MOSS", "Lamb Crossing", 0, 0}));
  TEST_ASSERT_EQUAL_STRING("together 31 skips", say(PartyText::Together, {"", "skips", 31, 0}));
  TEST_ASSERT_EQUAL_STRING("Set leaf", say(PartyText::KeySetLeaf));
}

void test_the_pages_around_a_leaf_fill_in_their_values() {
  bench::Bench b;
  PartyLobby lobby(b.now);
  const auto read = [&](PartyText PartyPage::*line) {
    const PartyPage page = lobby.page(b.now, RadioState::Ready, b.party);
    return say(page.*line, page.args());
  };
  b.hear(bench::kFern, bench::tableOf({bench::kFern, bench::kPip}));
  TEST_ASSERT_EQUAL_STRING("FERN set a leaf", read(&PartyPage::line1));
  TEST_ASSERT_EQUAL_STRING("2 of 4 here", read(&PartyPage::line2));
  b.host();
  TEST_ASSERT_EQUAL_STRING("FERN has a leaf too", read(&PartyPage::strip));
  TEST_ASSERT_EQUAL_STRING("2 of 4 here", read(&PartyPage::line1));
  b.guest(bench::kOlga, SeatWant::Knock);
  b.run(10);
  TEST_ASSERT_EQUAL_STRING("2 at the leaf", read(&PartyPage::strip));
  b.guest(bench::kOlga, SeatWant::Leave);
  b.run(10);
  TEST_ASSERT_TRUE(b.party.join(b.now, 0));
  TEST_ASSERT_EQUAL_STRING("reaching FERN...", read(&PartyPage::line1));
}

void test_the_pages_of_a_supper_fill_in_their_values() {
  bench::Dinner d;
  SupperShow show;
  const auto strip = [&] {
    show.step(d.now, d.party, d.supper);
    const PartyPage page = show.page(d.party, d.supper);
    return say(page.strip, page.args());
  };
  d.invite({bench::kFern, bench::kPip});
  TEST_ASSERT_TRUE(d.supper.start(d.now));
  TEST_ASSERT_EQUAL_STRING("a supper for 3!", strip());
  d.reach(Course::Card);
  TEST_ASSERT_EQUAL_STRING("one leaf, 3 stones", strip());
}

// Or the player could not tell what happens, or what a key does.
void test_no_two_texts_say_the_same() {
  const TextArgs args{"MOSS", "PIP", 3, 4};
  for (unsigned i = 0; i < kPartyTexts; ++i) {
    char line[40];
    partyText(PartyText(i), args, line, sizeof(line));
    for (unsigned k = 0; k < i; ++k) TEST_ASSERT_TRUE_MESSAGE(std::strcmp(line, say(PartyText(k), args)) != 0, line);
  }
}

void test_a_short_buffer_cuts_the_text() {
  char line[8];
  std::memset(line, '#', sizeof(line));
  partyText(PartyText::SetByFriend, {"MOSS", "", 0, 0}, line, 7);
  TEST_ASSERT_EQUAL_STRING("MOSS s", line);
  TEST_ASSERT_EQUAL_CHAR('#', line[7]);
  partyText(PartyText::HereOf, {"", "", 123, 4}, line, 3);
  TEST_ASSERT_EQUAL_STRING("12", line);
  partyText(PartyText::CalmRiver, {}, line, 0);  // no room at all: nothing is written
  TEST_ASSERT_EQUAL_STRING("12", line);
}

void checkName(const char* name, Stage stage, const char* expected) {
  PartyCard card;
  std::snprintf(card.name, sizeof(card.name), "%s", name);
  card.stage = stage;
  char out[9];
  friendName(card, out);
  TEST_ASSERT_EQUAL_STRING(expected, out);
}

void test_a_friend_without_a_name_goes_by_its_form() {
  checkName("MOSS", Stage::Cobble, "MOSS");
  checkName("WWWWWWWW", Stage::Cobble, "WWWWWWWW");
  checkName("", Stage::Cobble, "Cobble");
  checkName("", Stage::Pebbling, "Pebbling");
  checkName("", Stage::Puddingstone, "a friend");  // 12 letters
}

void checkGainLine(uint8_t joy, uint8_t dew, const char* expected) {
  char line[kBoxChars + 1];
  gainLine({joy, dew}, line, sizeof(line));
  TEST_ASSERT_EQUAL_STRING(expected, line);
}

void test_the_gain_line_leaves_out_what_is_0() {
  checkGainLine(8, 3, "+8 joy  +3 dew");
  checkGainLine(8, 0, "+8 joy");
  checkGainLine(0, 3, "+3 dew");
  checkGainLine(0, 0, "");
}

void checkGoodbye(PartyText words, const SupperGain& gain, const char* expected) {
  char line[kBoxChars + 1] = "#";
  goodbyeLine(words, gain, line, sizeof(line));
  TEST_ASSERT_EQUAL_STRING(expected, line);
}

void test_the_goodbye_names_what_the_supper_gave() {
  checkGoodbye(PartyText::Bye, {8, 3}, "+8 joy, bye for now!");
  checkGoodbye(PartyText::Bye, {0, 3}, "+3 dew, bye for now!");  // Joy was full
  checkGoodbye(PartyText::Bye, {}, "bye for now!");
}

void test_a_gain_goes_before_the_reason_to_go_home() {
  checkGoodbye(PartyText::DriftsOn, {8, 3}, "+8 joy, bye for now!");
  checkGoodbye(PartyText::DriftsOn, {}, "the leaf drifts on");
  checkGoodbye(kNoText, {8, 3}, "+8 joy, bye for now!");
  checkGoodbye(kNoText, {}, "");  // no toast at all
}

void test_the_look_course_counts_the_kinds_of_dishes() {
  TEST_ASSERT_TRUE(lookText(1) == PartyText::LookAlike);
  TEST_ASSERT_TRUE(lookText(2) == PartyText::LookTwo);
  TEST_ASSERT_TRUE(lookText(3) == PartyText::LookThree);
}

void test_each_game_counts_in_its_own_unit() {
  const char* const kUnits[] = {"leaves", "glows", "lifts", "steps", "drips", "skips", "crossings"};
  for (uint8_t g = 0; g < kGameCount; ++g) TEST_ASSERT_EQUAL_STRING(kUnits[g], unitName(Game(g), 0));
  const char* const kOne[] = {"leaf", "glow", "lift", "step", "drip", "skip", "crossing"};
  for (uint8_t g = 0; g < kGameCount; ++g) TEST_ASSERT_EQUAL_STRING(kOne[g], unitName(Game(g), 1));
  TEST_ASSERT_EQUAL_STRING("", unitName(Game(kGameCount), 1));  // of a firmware with more games
}

}  // namespace

void run_text_tests() {
  UnitySetTestFile(__FILE__);
  RUN_TEST(test_every_text_fits_its_place);
  RUN_TEST(test_names_and_numbers_go_where_they_belong);
  RUN_TEST(test_the_pages_around_a_leaf_fill_in_their_values);
  RUN_TEST(test_the_pages_of_a_supper_fill_in_their_values);
  RUN_TEST(test_no_two_texts_say_the_same);
  RUN_TEST(test_a_short_buffer_cuts_the_text);
  RUN_TEST(test_a_friend_without_a_name_goes_by_its_form);
  RUN_TEST(test_the_gain_line_leaves_out_what_is_0);
  RUN_TEST(test_the_goodbye_names_what_the_supper_gave);
  RUN_TEST(test_a_gain_goes_before_the_reason_to_go_home);
  RUN_TEST(test_the_look_course_counts_the_kinds_of_dishes);
  RUN_TEST(test_each_game_counts_in_its_own_unit);
}
