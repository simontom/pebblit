// Feature 7: every text of a party can be brought to the screen of a single board. The table says how, and the test
// does it.
#include <optional>

#include "friends_scene.h"
#include "party_suites.h"

namespace {

using namespace pet;
using T = PartyText;

// Console lines in order; `wait <s>` is the patience of the tester, `tap <s>` presses in my own game meanwhile, and
// `game <points>` is how it ended, or `best <points>` when that was a new best.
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
constexpr char kAsked[] = "party sim 1; party open; party set; wait 5; party friend 1 offer lift; wait 4";
// My game runs: Play opens the list, Play again asks for the marked game.
constexpr char kGame[] = "party sim 1; party open; party set; wait 5; btn r; btn m; wait 9";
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
    {T::SupperDew, kServe, "set joy 100; wait 5; party skip; wait 3; party skip; wait 7; party skip; btn m; wait 6"},
    {T::NewFriend, kMyLeaf, "party supper; wait 60"},

    {T::LeaveAsk, kMyLeaf, "btn m long"},
    {T::Bye, kMyLeaf, "btn m long; btn m"},
    {T::ByeWithJoy, kMyLeaf, "party supper; wait 25; btn m long; btn m"},
    {T::ByeWithDew, kMyLeaf, "set joy 100; party supper; wait 25; btn m long; btn m"},
    {T::CalmRiver, kOpen, "wait 61"},
    {T::DriftsOn, kMyLeaf, "wait 301"},

    {T::AskingFriends, kItsLeaf, "btn r; btn m"},
    {T::Invitation, kAsked, ""},
    {T::WaitingFor, "party sim 2; party open; party set; wait 7", "party friend 1 offer lift; wait 1; party yes"},
    {T::MaybeLater, kMyLeaf, "party friend 1 watch; btn r; btn m; wait 20"},
    {T::GameStarts, kMyLeaf, "btn r; btn m; wait 5"},
    {T::TooSleepy, kMyLeaf, "set energy 10; btn r"},
    {T::GamesUpdate, kMyLeaf, "party friend 1 rules; wait 1; btn r"},
    {T::Together, kGame, "game 1"},
    {T::WhatATeam, kGame, "game 50; wait 90"},
    {T::LovelyRound, kGame, "game 0; wait 90"},
    {T::StillPlaying, kGame, "game 1"},
    {T::Rested, kGame, "party friend 1 leave; game 1; wait 2"},
    {T::InTheMist, kGame, "party friend 1 mute 20; wait 4; game 1"},
    {T::YouMade, kGame, "tap 100; game 8; wait 1"},  // the card was up while I still played
    {T::YouMadeBest, kGame, "tap 100; best 8; wait 1"},
    // MOSS keeps the leaf and closes the offer while I cannot hear it. My yes comes after that.
    {T::NextGame, "party sim 2; party open; wait 12; party join; wait 2",
     "party friend 2 offer lift; wait 13; party friend 1 mute 4; party yes; wait 9"},

    {T::KeyBack, kOpen, ""},
    {T::KeyRetry, "party radio fail", "party open"},
    {T::KeySetLeaf, kOpen, ""},
    {T::KeyJoin, kListed, ""},
    {T::KeyNext, kListed, ""},
    {T::KeyHome, kOpen, "party set"},
    {T::KeyStay, kMyLeaf, "btn m long"},
    {T::KeyWave, kMyLeaf, ""},
    {T::KeyGlow, kItsLeaf, ""},
    {T::KeySupper, kMyLeaf, ""},
    {T::KeyPlay, kMyLeaf, ""},
    {T::KeyCracker, kBring, ""},
    {T::KeyDrop, kBring, ""},
    {T::KeyBerry, kBring, ""},
    {T::KeyLeft, kFour, "party skip; party skip"},
    {T::KeyServe, kServe, ""},
    {T::KeyRight, kFour, "party skip; party skip"},
    {T::KeySplash, kServe, "party skip"},
    {T::KeyHop, kServe, "party skip"},
    {T::KeyOk, kServe, "party skip; party skip; party skip"},
    {T::KeyUp, kMyLeaf, "btn r"},
    {T::KeyDown, kMyLeaf, "btn r"},
    {T::KeyWatch, kAsked, ""},
    {T::KeyPlayToo, kAsked, ""},
    {T::KeyAgain, kGame, "game 1; wait 90"},
    {T::KeyLeaf, kGame, "game 1; wait 90"},
};
constexpr size_t kWayCount = sizeof(kWays) / sizeof(kWays[0]);

void test_every_text_has_its_line_in_the_table() {
  for (unsigned i = 0; i < kPartyTexts; ++i) {
    char text[40];
    partyText(T(i), {}, text, sizeof(text));
    TEST_ASSERT_TRUE_MESSAGE(i < kWayCount && kWays[i].what == T(i), text);
  }
  TEST_ASSERT_EQUAL_UINT32(kPartyTexts, kWayCount);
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
      s->play(way.start);
      s->play(way.how);
    } while (!s->shown(way.what));
  }
}

// My game goes on after the others have stopped waiting for it, and the river feeds my pet meanwhile.
void test_a_reward_that_came_during_my_game_is_told_after_it() {
  scene::FriendsScene s(1);
  s.play(kGame);
  s.play("tap 100; party supper; tap 60");
  TEST_ASSERT_FALSE(s.shown(T::SupperJoy) || s.cardNamedGain());
  s.play("game 3; wait 1");
  TEST_ASSERT_TRUE(s.shown(T::SupperJoy));
}

void test_a_game_without_a_press_ends_and_says_why() {
  scene::FriendsScene s(1);
  s.play(kGame);
  s.play("tap 40");
  TEST_ASSERT_FALSE(s.shown(T::Rested));
  s.play("wait 31");
  TEST_ASSERT_TRUE(s.shown(T::Rested));
}

void test_news_is_read_while_the_box_asks() {
  scene::FriendsScene s(1);
  s.play(kMyLeaf);
  s.play("btn m long; party friend 1 leave; wait 5");
  TEST_ASSERT_TRUE(s.shown(T::WavesGoodbye));
}

}  // namespace

void run_shown_tests() {
  UnitySetTestFile(__FILE__);
  RUN_TEST(test_every_text_has_its_line_in_the_table);
  RUN_TEST(test_the_way_in_the_table_shows_the_text);
  RUN_TEST(test_a_reward_that_came_during_my_game_is_told_after_it);
  RUN_TEST(test_a_game_without_a_press_ends_and_says_why);
  RUN_TEST(test_news_is_read_while_the_box_asks);
}
