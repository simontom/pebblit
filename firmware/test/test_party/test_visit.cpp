// Feature 7: a whole visit, from the menu item until the way home, and what it asks of the board around it.
#include "friends_scene.h"
#include "party_suites.h"

namespace {

using namespace pet;
using T = PartyText;
using Screen = scene::Board::Screen;

constexpr char kMyLeaf[] = "party sim 1; party open; party set; wait 5";  // MOSS is at mine
constexpr char kGame[] = "party sim 1; party open; party set; wait 5; btn r; btn m; wait 9";

int petsOf(const scene::FriendsScene& s, ShownPet (&out)[kShownPets]) { return s.visit.pets(s.now, out); }

// --- the radio

// Its start may hold the loop up, and nobody should look at the menu meanwhile.
void test_the_radio_starts_after_the_first_picture() {
  scene::FriendsScene s(1);
  s.visit.open(s.now, 0);
  s.visit.step(s.now += scene::kLoopMs);
  TEST_ASSERT_FALSE(s.radio.on());
  s.visit.drawn();
  s.visit.step(s.now += scene::kLoopMs);
  TEST_ASSERT_TRUE(s.radio.on());
}

void test_the_radio_stays_until_the_goodbye_is_out() {
  scene::FriendsScene s(1);
  s.play(kMyLeaf);
  s.play("btn m long");
  const uint32_t before = s.radio.sent;
  s.play("btn m");
  TEST_ASSERT_FALSE(s.visit.isOpen());
  s.run(1000);
  TEST_ASSERT_TRUE(s.radio.sent > before);
  TEST_ASSERT_FALSE(s.radio.on());
}

void test_retry_starts_a_broken_radio_again() {
  scene::FriendsScene s(1);
  s.play("party radio fail; party open; wait 1");
  TEST_ASSERT_TRUE(s.shown(T::RadioFailed));
  s.play("party radio ok; btn m; wait 1");
  TEST_ASSERT_TRUE(s.shown(T::Listening));
}

// --- the pet keeps company

void test_it_says_once_that_the_pet_stays_up() {
  scene::FriendsScene s(1);
  s.play("time 1767639600; party open; party set; wait 10");  // 19:00, bedtime
  TEST_ASSERT_TRUE(s.shown(T::StayingUp));
  s.forgetShown();
  s.play("wait 20");
  TEST_ASSERT_FALSE(s.shown(T::StayingUp));
}

void test_a_pet_that_falls_into_its_deep_sleep_goes_home() {
  scene::FriendsScene s(1);
  s.play(kMyLeaf);
  s.board.own.s.dormant = true;
  s.run(100);
  TEST_ASSERT_FALSE(s.visit.isOpen());
  TEST_ASSERT_EQUAL_INT(int(Screen::Home), int(s.board.screen));
  TEST_ASSERT_TRUE(s.shown(T::Bye));
}

// --- leaving in another way than by the keys

void test_the_console_ends_a_visit_without_a_word() {
  scene::FriendsScene s(1);
  s.play(kMyLeaf);
  s.play("party leave");
  TEST_ASSERT_FALSE(s.visit.isOpen());
  TEST_ASSERT_FALSE(s.shown(T::Bye));
  s.run(1000);
  TEST_ASSERT_FALSE(s.radio.on());
}

void test_a_game_that_the_board_has_left_is_over() {
  scene::FriendsScene s(1);
  s.play(kGame);
  TEST_ASSERT_TRUE(s.visit.playing());
  s.board.screen = Screen::Home;
  s.run(100);
  TEST_ASSERT_FALSE(s.visit.isOpen());
  TEST_ASSERT_EQUAL_INT(1, s.board.gamesOver);
  TEST_ASSERT_TRUE(s.visit.party().live().roundState() != RoundState::Playing);
}

// --- my game

void test_a_press_in_the_loop_that_starts_the_game_is_none_of_it() {
  scene::FriendsScene s(1);
  s.play("party sim 1; party open; party set; wait 5; btn r; btn m");
  while (!s.visit.playing()) s.visit.step(s.now += scene::kLoopMs);
  TEST_ASSERT_FALSE(s.visit.gameKey(s.now));
  TEST_ASSERT_TRUE(s.visit.gameKey(s.now + 1));
}

void test_a_left_game_shows_the_leaf_and_no_card() {
  scene::FriendsScene s(1);
  s.play(kGame);
  s.visit.gameLeft(s.now);
  s.run(200);
  TEST_ASSERT_EQUAL_INT(int(Screen::Leaf), int(s.board.screen));
  TEST_ASSERT_EQUAL_INT(int(PartyScreen::Table), int(s.visit.screen()));
}

// --- the supper pays

void test_a_paid_supper_is_saved_at_once() {
  scene::FriendsScene s(1);
  s.play(kMyLeaf);
  s.play("party supper; wait 60");
  TEST_ASSERT_EQUAL_INT(1, s.board.saves);
  TEST_ASSERT_TRUE(fedToday(s.board.own, s.board.stored));
  s.play("party supper; wait 60");
  TEST_ASSERT_EQUAL_INT(1, s.board.saves);
  TEST_ASSERT_TRUE(s.shown(T::HappyAgain));
}

void test_the_console_can_make_the_pet_hungry_for_a_reward_again() {
  scene::FriendsScene s(1);
  s.play(kMyLeaf);
  s.play("party supper; wait 60");
  TEST_ASSERT_TRUE(s.visit.forgetSupper());
  s.play("party supper; wait 60");
  TEST_ASSERT_EQUAL_INT(2, s.board.saves);
}

// The next supper must not begin with the reward line of the last one.
void test_the_card_forgets_what_the_last_supper_gave() {
  scene::FriendsScene s(1);
  s.play(kMyLeaf);
  s.play("party supper; wait 60");
  TEST_ASSERT_TRUE(s.cardNamedGain());
  s.forgetShown();
  s.play("party supper; wait 60");
  TEST_ASSERT_FALSE(s.cardNamedGain());
}

// --- the pets

void test_my_pet_is_alone_before_it_finds_a_leaf() {
  scene::FriendsScene s(1);
  s.play("party open; wait 1");
  ShownPet pets[kShownPets];
  TEST_ASSERT_EQUAL_INT(1, petsOf(s, pets));
  TEST_ASSERT_TRUE(pets[0].own);
}

void test_every_pet_at_the_leaf_is_shown_and_one_is_mine() {
  scene::FriendsScene s(1);
  s.play("party sim 3; party open; party set; wait 9");
  ShownPet pets[kShownPets];
  TEST_ASSERT_EQUAL_INT(4, petsOf(s, pets));
  for (int i = 0; i < 4; ++i) {
    TEST_ASSERT_EQUAL_UINT8(i, pets[i].seat);
    TEST_ASSERT_EQUAL(i == s.visit.party().mySeat(), pets[i].own);
  }
}

// While I play, all seats go to others: a friend at my table has no record of me any more.
void test_the_card_never_shows_my_name_on_the_row_of_a_friend() {
  scene::FriendsScene s(1);
  s.play(kGame);
  s.play("game 3; wait 1");
  TEST_ASSERT_EQUAL_INT(int(PartyScreen::Round), int(s.visit.screen()));
  ShownPet pets[kShownPets];
  const int n = petsOf(s, pets);
  int own = 0;
  for (int i = 0; i < n; ++i) {
    own += pets[i].own;
    if (pets[i].own) TEST_ASSERT_EQUAL_UINT8(s.visit.party().seatOfMine(), pets[i].seat);
  }
  TEST_ASSERT_TRUE(own <= 1);
}

void test_a_wave_is_seen_on_my_own_pet() {
  scene::FriendsScene s(1);
  s.play(kMyLeaf);
  s.play("btn l");
  ShownPet pets[kShownPets];
  const int n = petsOf(s, pets);
  for (int i = 0; i < n; ++i) {
    if (pets[i].own) TEST_ASSERT_TRUE(pets[i].waveAt != 0);
  }
}

}  // namespace

void run_visit_tests() {
  UnitySetTestFile(__FILE__);
  RUN_TEST(test_the_radio_starts_after_the_first_picture);
  RUN_TEST(test_the_radio_stays_until_the_goodbye_is_out);
  RUN_TEST(test_retry_starts_a_broken_radio_again);
  RUN_TEST(test_it_says_once_that_the_pet_stays_up);
  RUN_TEST(test_a_pet_that_falls_into_its_deep_sleep_goes_home);
  RUN_TEST(test_the_console_ends_a_visit_without_a_word);
  RUN_TEST(test_a_game_that_the_board_has_left_is_over);
  RUN_TEST(test_a_press_in_the_loop_that_starts_the_game_is_none_of_it);
  RUN_TEST(test_a_left_game_shows_the_leaf_and_no_card);
  RUN_TEST(test_a_paid_supper_is_saved_at_once);
  RUN_TEST(test_the_console_can_make_the_pet_hungry_for_a_reward_again);
  RUN_TEST(test_the_card_forgets_what_the_last_supper_gave);
  RUN_TEST(test_my_pet_is_alone_before_it_finds_a_leaf);
  RUN_TEST(test_every_pet_at_the_leaf_is_shown_and_one_is_mine);
  RUN_TEST(test_the_card_never_shows_my_name_on_the_row_of_a_friend);
  RUN_TEST(test_a_wave_is_seen_on_my_own_pet);
}
