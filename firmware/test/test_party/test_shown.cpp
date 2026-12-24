// Feature 7: every text of a party can be brought to the screen of a single board. The table says how, and the test
// does it.
#include <cstdio>
#include <cstring>
#include <optional>

#include "friends_scene.h"
#include "party_suites.h"

namespace {

using namespace pet;
using T = PartyText;

// Console lines in order; `wait <s>` is the patience of the tester.
struct Way {
  T what;
  const char* start;
  const char* how;
};

constexpr char kOpen[] = "party open";
constexpr char kFriend[] = "party sim 1; party open";
constexpr char kListed[] = "party sim 1; party open; wait 7";                        // MOSS has set a leaf
constexpr char kMyLeaf[] = "party sim 1; party open; party set; wait 5";             // MOSS is at mine
constexpr char kItsLeaf[] = "party sim 1; party open; wait 7; party join; wait 1";   // I am at the leaf of MOSS
constexpr char kBring[] = "party sim 1; party open; party set; wait 5; party supper; party skip";
constexpr char kServe[] =
    "party sim 1; party open; party set; wait 5; party supper; party skip; party skip; party skip";
constexpr char kFour[] = "party sim 3; party open; party set; wait 9; party supper; party skip";  // Bring, all here

// In the order of PartyText.
constexpr Way kWays[] = {
    {T::WifiBusy, "party radio busy", "party open"},
    {T::WifiStillBusy, "party radio busy", "party open; wait 26"},
    {T::RadioFailed, "party radio fail", "party open"},
    {T::TryAgain, "party radio fail", "party open"},
    {T::Listening, kOpen, ""},
    {T::NoLeafYet, kOpen, "wait 2"},
    {T::SetOne, kOpen, "wait 2"},
    {T::LeafNear, "party sim 2", "party open; wait 12; party hostgone; wait 5"},
    {T::OneMoment, "party sim 2", "party open; wait 12; party hostgone; wait 5"},
    {T::SetByFriend, kListed, ""},
    {T::HereOf, kListed, ""},
    {T::OrOwnLeaf, kListed, "btn r"},
    {T::LeafFull, kFriend, "party table full; wait 1"},
    {T::OtherTime, "party sim 1", "party friend 1 old; party open; wait 7"},
    {T::NeedsVersion, "party sim 1", "party friend 1 old; party open; wait 7"},
    {T::Reaching, kFriend, "party table two; wait 1; party join"},
    {T::NoAnswer, kFriend, "party table two; wait 1; party join; wait 6"},

    {T::LeafIsSet, kOpen, "party set"},
    {T::HowToJoin, kOpen, "party set"},
    {T::OtherLeaf, kFriend, "party table two; party set; wait 1"},
    {T::AtTheLeaf, kMyLeaf, ""},
    {T::HoldHome, kItsLeaf, "wait 10"},
    {T::StayingUp, "time 1767639600", "party open; party set; wait 1"},  // 19:00, bedtime

    {T::Joins, kMyLeaf, ""},
    {T::WavesGoodbye, kMyLeaf, "party friend 1 leave; wait 5"},
    {T::MistHides, kMyLeaf, "party friend 1 mute 5; wait 5"},
    {T::IsBack, kMyLeaf, "party friend 1 mute 5; wait 10"},
    {T::LostSight, kMyLeaf, "party friend 1 mute 20; wait 15"},
    {T::GrewUp, kMyLeaf, "party friend 1 grow; wait 5"},
    {T::KeepsLeaf, "party sim 2", "party open; wait 12; party join; wait 2; party hostgone; wait 15"},
    {T::YouKeepLeaf, kItsLeaf, "party hostgone; wait 15"},

    {T::Hello, kMyLeaf, "party supper"},
    {T::Bring, kBring, ""},
    {T::LookAlike, kBring, "wait 4; btn l; party skip"},  // the dish that MOSS has brought
    {T::LookTwo, kBring, "wait 4; btn l; party skip"},    // another one
    {T::LookThree, kFour, "wait 4; btn l; party skip"},   // the one that is missing
    {T::Serve, kServe, ""},
    {T::Feeds, kServe, "btn m"},
    {T::RiverServes, kServe, "party skip"},
    {T::FavouriteDish, kBring, "btn l; party skip; party skip; btn m; wait 3"},
    {T::BerryTreat, kBring, "btn r; party skip; party skip; btn m; wait 3"},
    {T::TeaFor, kServe, "party friend 1 sick; btn m; wait 3"},
    {T::Thanks, kServe, "party skip; wait 5"},
    {T::Finale, kServe, "party skip; party skip"},
    {T::CardTitle, kServe, "party skip; party skip; party skip"},
    {T::CardAlone, kServe, "party skip; party skip; party skip; party friend 1 leave; wait 5"},
    {T::LovelyEvening, kMyLeaf, "party pay off; party supper; wait 60"},
    {T::HappyAgain, kMyLeaf, "party supper; wait 60; party supper; wait 60"},
    {T::NextIsYours, "party sim 2", "party open; wait 38; party join; wait 35"},  // they are serving by then
    {T::StillHungry, kMyLeaf, "set full 10; party supper; wait 60"},
    // OK comes before the 20 s are full.
    {T::SupperJoy, kServe, "wait 5; party skip; wait 3; party skip; wait 7; party skip; btn m; wait 6"},

    {T::LeaveAsk, kMyLeaf, "btn m long"},
    {T::Bye, kMyLeaf, "btn m long; btn m"},
    {T::ByeWithJoy, kMyLeaf, "party supper; wait 25; btn m long; btn m"},
    {T::CalmRiver, kOpen, "wait 61"},
    {T::DriftsOn, kMyLeaf, "wait 301"},

    {T::KeyBack, kOpen, ""},
    {T::KeyRetry, "party radio fail", "party open"},
    {T::KeySetLeaf, kOpen, ""},
    {T::KeyJoin, kListed, ""},
    {T::KeyNext, kListed, ""},
    {T::KeyHome, kOpen, "party set"},
    {T::KeyStay, kMyLeaf, "btn m long"},
    {T::KeyWave, kMyLeaf, ""},
    {T::KeyGlow, kMyLeaf, ""},
    {T::KeySupper, kMyLeaf, ""},
    {T::KeyCracker, kBring, ""},
    {T::KeyDrop, kBring, ""},
    {T::KeyBerry, kBring, ""},
    {T::KeyLeft, kFour, "party skip; party skip"},
    {T::KeyServe, kServe, ""},
    {T::KeyRight, kFour, "party skip; party skip"},
    {T::KeySplash, kServe, "party skip"},
    {T::KeyHop, kServe, "party skip"},
    {T::KeyOk, kServe, "party skip; party skip; party skip"},
};
constexpr size_t kWayCount = sizeof(kWays) / sizeof(kWays[0]);

// The games of Part B bring these, and the commands for them.
bool ofTheGames(T what) {
  if (what >= T::AskingFriends && what <= T::InTheMist) return true;
  return what == T::KeyPlay || what >= T::KeyUp;
}

void test_every_text_has_its_line_in_the_table() {
  size_t line = 0;
  for (unsigned i = 0; i < kPartyTexts; ++i) {
    char text[40];
    partyText(T(i), {}, text, sizeof(text));
    if (ofTheGames(T(i))) continue;
    TEST_ASSERT_TRUE_MESSAGE(line < kWayCount && kWays[line].what == T(i), text);
    ++line;
  }
  TEST_ASSERT_EQUAL_UINT32(kWayCount, line);
}

void follow(const char* how, scene::FriendsScene& s) {
  char line[80];
  while (*how != '\0') {
    const size_t length = std::strcspn(how, ";");
    std::snprintf(line, sizeof(line), "%.*s", int(length), how);
    s.say(line);
    how += length;
    how += std::strspn(how, "; ");
  }
}

constexpr uint32_t kEvenings = 10;

// What the friends bring is their own choice, and nobody knows it beforehand: a tester may need another evening.
void test_the_way_in_the_table_shows_the_text() {
  static std::optional<scene::FriendsScene> s;
  char text[40];
  for (const Way& way : kWays) {
    uint32_t evenings = 0;
    do {
      partyText(way.what, {}, text, sizeof(text));
      TEST_ASSERT_TRUE_MESSAGE(++evenings <= kEvenings, text);
      s.emplace(evenings);
      follow(way.start, *s);
      follow(way.how, *s);
    } while (!s->shown(way.what));
  }
}

}  // namespace

void run_shown_tests() {
  UnitySetTestFile(__FILE__);
  RUN_TEST(test_every_text_has_its_line_in_the_table);
  RUN_TEST(test_the_way_in_the_table_shows_the_text);
}
