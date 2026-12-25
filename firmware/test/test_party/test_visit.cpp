// Feature 7: a whole visit, from the menu item until the way home, and what it asks of the board around it.
#include "friends_scene.h"
#include "party_suites.h"

namespace {

using namespace pet;
using T = PartyText;
using scene::Place;
using Screen = scene::Board::Screen;

constexpr char kMyLeaf[] = "party sim 1; party open; party set; wait 5";  // MOSS is at mine
constexpr char kGame[] = "party sim 1; party open; party set; wait 5; btn r; btn m; wait 9";
constexpr uint32_t kBedtime = 1767639600;  // 19:00

int petsOf(const scene::FriendsScene& s, ShownPet (&out)[kShownPets]) { return s.visit.pets(s.now, out); }

ShownPet petOn(const scene::FriendsScene& s, uint8_t seat) {
  ShownPet pets[kShownPets];
  const int n = petsOf(s, pets);
  const ShownPet* const pet = std::find_if(pets, pets + n, [seat](const ShownPet& p) { return p.seat == seat; });
  TEST_ASSERT_TRUE_MESSAGE(pet != pets + n, "no pet on that seat");
  return *pet;
}

// --- the radio

// Its start may hold the loop up, and nobody should look at the menu meanwhile. The same on the second visit.
void test_the_radio_starts_after_the_first_picture() {
  scene::FriendsScene s(1);
  for (int visit = 0; visit < 2; ++visit) {
    s.visit.open(s.now, scene::kRev);
    s.visit.step(s.now += scene::kLoopMs);
    TEST_ASSERT_FALSE(s.radio.on());
    s.visit.drawn();
    s.visit.step(s.now += scene::kLoopMs);
    TEST_ASSERT_TRUE(s.radio.on());
    s.play("party leave; wait 1");
    TEST_ASSERT_FALSE(s.radio.on());
  }
}

void test_the_radio_stays_until_the_goodbye_is_out() {
  scene::FriendsScene s(1);
  s.play(kMyLeaf);
  s.hold();
  s.press(T::KeyHome);
  TEST_ASSERT_FALSE(s.visit.isOpen());
  TEST_ASSERT_TRUE(s.radio.on());
  const uint32_t before = s.radio.sent;
  s.run(1000);
  TEST_ASSERT_TRUE(s.radio.sent > before);
  TEST_ASSERT_FALSE(s.radio.on());
}

void test_retry_starts_a_broken_radio_again() {
  scene::FriendsScene s(1);
  s.play("party radio fail; party open; wait 1");
  TEST_ASSERT_TRUE(s.shown(T::RadioFailed));
  s.play("party radio ok");
  s.press(T::KeyRetry);
  s.forgetShown();
  s.run(3000);
  TEST_ASSERT_FALSE(s.shown(T::RadioFailed));
  TEST_ASSERT_TRUE(s.shown(T::NoLeafYet));
}

// My pet listens only from then on.
void test_a_radio_may_need_a_while() {
  scene::FriendsScene s(1);
  s.radio.slow = true;
  s.play("party open; wait 5");
  TEST_ASSERT_TRUE(s.radio.on());
  TEST_ASSERT_EQUAL_INT(int(PartyState::Off), int(s.visit.party().state()));
  s.radio.state = RadioState::Ready;
  s.run(1000);
  TEST_ASSERT_EQUAL_INT(int(PartyState::Looking), int(s.visit.party().state()));
  TEST_ASSERT_FALSE(s.shown(T::NoLeafYet));
  s.run(2000);
  TEST_ASSERT_TRUE(s.shown(T::NoLeafYet));
}

void test_a_radio_may_fail_after_a_while() {
  scene::FriendsScene s(1);
  s.radio.slow = true;
  s.play("party open; wait 5");
  TEST_ASSERT_FALSE(s.shown(T::RadioFailed));
  s.radio.state = RadioState::Failed;
  s.run(100);
  TEST_ASSERT_TRUE(s.shown(T::RadioFailed));
}

// --- the second visit

// The first one ends in the middle of a supper, while the box asks. After 20 minutes at home nothing of it is left.
void test_a_second_visit_begins_like_the_first() {
  scene::FriendsScene s(1);
  s.play(kMyLeaf);
  s.play("party supper; wait 3; btn m long; party leave; wait 1200");
  s.forgetShown();
  s.visit.open(s.now, scene::kRev);
  const VisitWords words = s.visit.words(s.now);
  TEST_ASSERT_EQUAL_INT(int(T::Listening), int(words.box[0].what));
  TEST_ASSERT_EQUAL_INT(int(kNoText), int(words.strip.what));
  TEST_ASSERT_EQUAL_INT(int(PartyScreen::Table), int(s.visit.screen()));
  s.run(3000);
  TEST_ASSERT_TRUE(s.visit.isOpen());
  TEST_ASSERT_TRUE(s.shown(T::NoLeafYet));
  TEST_ASSERT_FALSE(s.shown(T::LeaveAsk));
}

void test_old_news_is_not_told_on_the_next_visit() {
  scene::FriendsScene s(1);
  s.play(kMyLeaf);
  s.play("set energy 10; btn r");
  TEST_ASSERT_TRUE(s.shownIn(Place::Strip, T::TooSleepy));
  s.play("party leave; wait 1");
  s.forgetShown();
  s.play("party open; wait 1");
  TEST_ASSERT_FALSE(s.shown(T::TooSleepy));
}

void test_the_keys_wait_a_moment_on_every_visit() {
  scene::FriendsScene s(1);
  s.play("party radio busy");
  for (int visit = 0; visit < 2; ++visit) {
    s.play("party open");
    TEST_ASSERT_FALSE(s.visit.key(s.now, Button::Left, Press::Down));
    s.run(1000);
    TEST_ASSERT_TRUE(s.visit.isOpen());
    s.play("party leave; wait 1");
  }
}

// The goodbye of the last visit is still going out.
void test_a_visit_right_after_the_last_one() {
  scene::FriendsScene s(1);
  s.play(kMyLeaf);
  s.hold();
  s.press(T::KeyHome);
  TEST_ASSERT_TRUE(s.radio.on());
  s.forgetShown();
  s.visit.open(s.now, scene::kRev);
  TEST_ASSERT_EQUAL_INT(int(T::Listening), int(s.visit.words(s.now).box[0].what));
  s.run(9000);
  TEST_ASSERT_TRUE(s.shown(T::SetByFriend));
  TEST_ASSERT_FALSE(s.shown(T::WifiBusy));
}

// --- the pet keeps company

void test_the_pet_keeps_company_until_the_way_home() {
  scene::FriendsScene s(1);
  s.visit.open(s.now, scene::kRev);
  TEST_ASSERT_TRUE(s.board.own.keepingCompany());  // before the first loop: the next minute may be bedtime
  s.run(1000);
  TEST_ASSERT_TRUE(s.board.own.keepingCompany());
  s.play("party leave");
  TEST_ASSERT_FALSE(s.board.own.keepingCompany());
}

void test_it_says_once_a_visit_that_the_pet_stays_up() {
  scene::FriendsScene s(1);
  s.board.clock = kBedtime;
  for (int visit = 0; visit < 2; ++visit) {
    s.play("party open; party set; wait 10");
    TEST_ASSERT_TRUE(s.shown(T::StayingUp));
    s.forgetShown();
    s.play("wait 20");
    TEST_ASSERT_FALSE(s.shown(T::StayingUp));
    s.play("party leave; wait 1");
  }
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

void test_the_friends_see_that_my_pet_is_sick() {
  scene::FriendsScene s(1);
  s.play(kMyLeaf);
  const Party& moss = s.radio.crowd->who(1)->party();
  TEST_ASSERT_FALSE(moss.seat(0)->card.sick);
  s.board.own.s.sick = true;
  s.run(1000);
  TEST_ASSERT_TRUE(moss.seat(0)->card.sick);
}

// --- leaving in another way than by the keys

void test_the_console_ends_a_visit_without_a_word() {
  scene::FriendsScene s(1);
  s.play(kMyLeaf);
  s.play("party leave");
  TEST_ASSERT_FALSE(s.visit.isOpen());
  s.run(1000);
  TEST_ASSERT_EQUAL_INT(0, s.board.waysHome);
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
  for (int loops = 0; loops < 1000 && !s.visit.playing(); ++loops) s.visit.step(s.now += scene::kLoopMs);
  TEST_ASSERT_TRUE(s.visit.playing());
  TEST_ASSERT_FALSE(s.visit.gameKey(s.now));
  TEST_ASSERT_TRUE(s.visit.gameKey(s.now + 1));
}

void test_the_friends_see_my_points_while_i_play() {
  scene::FriendsScene s(1);
  s.play(kGame);
  s.board.points = 5;
  s.run(1000);
  TEST_ASSERT_EQUAL_UINT8(5, s.radio.crowd->who(1)->party().seat(0)->live.score);
  s.board.points = 6;
  s.visit.gameLeft(s.now);
  TEST_ASSERT_EQUAL_UINT8(6, s.visit.party().live().score);
  TEST_ASSERT_TRUE(s.visit.party().live().roundState() == RoundState::Left);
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
  TEST_ASSERT_TRUE(s.cardNamedGain());
  s.forgetShown();
  s.play("party supper; wait 60");
  TEST_ASSERT_EQUAL_INT(1, s.board.saves);
  TEST_ASSERT_TRUE(s.shown(T::HappyAgain));
  TEST_ASSERT_FALSE(s.cardNamedGain());
}

void test_the_console_can_make_the_pet_hungry_for_a_reward_again() {
  scene::FriendsScene s(1);
  s.play(kMyLeaf);
  s.play("party supper; wait 60");
  TEST_ASSERT_TRUE(s.visit.forgetSupper());
  TEST_ASSERT_FALSE(fedToday(s.board.own, s.board.stored));  // or the next visit knows it again
  s.play("party supper; wait 60");
  TEST_ASSERT_EQUAL_INT(2, s.board.saves);
}

void test_without_a_stored_stamp_there_is_no_reward() {
  scene::FriendsScene s(1);
  s.board.storeWorks = false;
  s.play(kMyLeaf);
  s.play("party supper; wait 60");
  TEST_ASSERT_EQUAL_INT(0, s.board.saves);
  TEST_ASSERT_FALSE(s.cardNamedGain());
  TEST_ASSERT_TRUE(s.shown(T::LovelyEvening));
  TEST_ASSERT_FALSE(s.visit.forgetSupper());
}

void test_a_pet_that_got_tea_is_saved() {
  scene::FriendsScene s(1);
  s.board.own.s.sick = true;
  s.play(kMyLeaf);
  TEST_ASSERT_EQUAL_INT(0, s.board.changes);
  s.play("party supper; wait 60");
  TEST_ASSERT_TRUE(s.board.own.s.teaGiven);
  TEST_ASSERT_EQUAL_INT(1, s.board.changes);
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
    TEST_ASSERT_EQUAL(i == 0, pets[i].own);  // I have set the leaf
  }
}

void test_a_friend_out_of_range_stands_in_the_mist() {
  scene::FriendsScene s(1);
  s.play(kMyLeaf);
  TEST_ASSERT_EQUAL_UINT8(0, petOn(s, 1).mist);
  s.play("party friend 1 mute 9; wait 7");
  TEST_ASSERT_TRUE(petOn(s, 1).mist > 0);
}

}  // namespace

void run_visit_tests() {
  UnitySetTestFile(__FILE__);
  RUN_TEST(test_the_radio_starts_after_the_first_picture);
  RUN_TEST(test_the_radio_stays_until_the_goodbye_is_out);
  RUN_TEST(test_retry_starts_a_broken_radio_again);
  RUN_TEST(test_a_radio_may_need_a_while);
  RUN_TEST(test_a_radio_may_fail_after_a_while);
  RUN_TEST(test_a_second_visit_begins_like_the_first);
  RUN_TEST(test_old_news_is_not_told_on_the_next_visit);
  RUN_TEST(test_the_keys_wait_a_moment_on_every_visit);
  RUN_TEST(test_a_visit_right_after_the_last_one);
  RUN_TEST(test_the_pet_keeps_company_until_the_way_home);
  RUN_TEST(test_it_says_once_a_visit_that_the_pet_stays_up);
  RUN_TEST(test_a_pet_that_falls_into_its_deep_sleep_goes_home);
  RUN_TEST(test_the_friends_see_that_my_pet_is_sick);
  RUN_TEST(test_the_console_ends_a_visit_without_a_word);
  RUN_TEST(test_a_game_that_the_board_has_left_is_over);
  RUN_TEST(test_a_press_in_the_loop_that_starts_the_game_is_none_of_it);
  RUN_TEST(test_the_friends_see_my_points_while_i_play);
  RUN_TEST(test_a_left_game_shows_the_leaf_and_no_card);
  RUN_TEST(test_a_paid_supper_is_saved_at_once);
  RUN_TEST(test_the_console_can_make_the_pet_hungry_for_a_reward_again);
  RUN_TEST(test_without_a_stored_stamp_there_is_no_reward);
  RUN_TEST(test_a_pet_that_got_tea_is_saved);
  RUN_TEST(test_my_pet_is_alone_before_it_finds_a_leaf);
  RUN_TEST(test_every_pet_at_the_leaf_is_shown_and_one_is_mine);
  RUN_TEST(test_a_friend_out_of_range_stands_in_the_mist);
}
