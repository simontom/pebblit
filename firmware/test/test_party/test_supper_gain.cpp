// Feature 7: the player reads once what a supper gave: on the card, in the goodbye, or else in the strip as news.
#include <unity.h>

#include <optional>

#include "friends_scene.h"
#include "party_suites.h"

namespace {

using namespace pet;
using T = PartyText;

// MOSS sits at my leaf.
constexpr char kMyLeaf[] = "party sim 1; party open; party set; wait 5";
constexpr char kGoHome[] = "btn m long; btn m";
// The host skips to the card, and the supper counts only after 4 s of it.
constexpr char kShortSupper[] =
    "party supper; party skip; party skip; party skip; wait 5; party skip; wait 3; party skip; wait 7; party skip";

scene::FriendsScene& visit(const char* lines) {
  static std::optional<scene::FriendsScene> s;  // too big for the stack of the board
  s.emplace(1);
  s->play(kMyLeaf);
  s->play(lines);
  return *s;
}

void test_the_card_names_the_gain_and_nobody_else_does() {
  scene::FriendsScene& s = visit("party supper; wait 60");
  s.play(kGoHome);
  TEST_ASSERT_TRUE(s.cardNamedGain());
  TEST_ASSERT_FALSE(s.shown(T::SupperJoy));
  TEST_ASSERT_TRUE(s.shown(T::Bye) && !s.shown(T::ByeWithJoy));
}

void test_the_goodbye_names_the_gain_and_nobody_else_does() {
  scene::FriendsScene& s = visit("party supper; wait 25");
  s.play(kGoHome);
  TEST_ASSERT_TRUE(s.shown(T::ByeWithJoy));
  TEST_ASSERT_FALSE(s.shown(T::SupperJoy) || s.cardNamedGain());
}

void test_the_strip_names_the_gain_when_the_card_says_that_i_am_hungry() {
  scene::FriendsScene& s = visit("set full 10");
  s.play(kShortSupper);
  s.play("wait 7");
  TEST_ASSERT_TRUE(s.shown(T::StillHungry));
  TEST_ASSERT_FALSE(s.cardNamedGain());
  TEST_ASSERT_TRUE(s.shown(T::SupperJoy));
}

}  // namespace

void run_supper_gain_tests() {
  UnitySetTestFile(__FILE__);
  RUN_TEST(test_the_card_names_the_gain_and_nobody_else_does);
  RUN_TEST(test_the_goodbye_names_the_gain_and_nobody_else_does);
  RUN_TEST(test_the_strip_names_the_gain_when_the_card_says_that_i_am_hungry);
}
