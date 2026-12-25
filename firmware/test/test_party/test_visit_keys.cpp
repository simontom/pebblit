// Feature 7: what each key of a visit does, and where its words stand.
#include "friends_scene.h"
#include "party_suites.h"

namespace {

using namespace pet;
using T = PartyText;
using scene::Place;

constexpr char kMyLeaf[] = "party sim 1; party open; party set; wait 5";            // MOSS is at mine
constexpr char kItsLeaf[] = "party sim 1; party open; wait 7; party join; wait 1";  // I am at the leaf of MOSS
constexpr char kGame[] = "party sim 1; party open; party set; wait 5; btn r; btn m; wait 9";

// A visit after these lines.
struct Visit : scene::FriendsScene {
  explicit Visit(const char* lines) : scene::FriendsScene(1) { play(lines); }
  const Party& party() const { return visit.party(); }
  PartyLive live() const { return party().live(); }
  void expectState(PartyState state) const { TEST_ASSERT_EQUAL_INT(int(state), int(party().state())); }
  void expectBox(T what) const { TEST_ASSERT_EQUAL_INT(int(what), int(visit.words(now).box[0].what)); }
  uint32_t myGlowAt() const { return visit.myGlowAt(); }
};

// --- on the way to a leaf

void test_join_and_back() {
  Visit v("party sim 1; party open; party table two; wait 1");
  v.press(T::KeyJoin);
  v.expectState(PartyState::Joining);
  v.press(T::KeyBack);  // no longer to that leaf
  v.expectState(PartyState::Looking);
  v.press(T::KeyBack);  // home
  TEST_ASSERT_FALSE(v.visit.isOpen());
  TEST_ASSERT_EQUAL_INT(1, v.board.waysHome);
  TEST_ASSERT_EQUAL_STRING("", v.board.goodbye);
}

void test_next_shows_another_leaf() {
  Visit v("party sim 1; party open; party table two; wait 1");
  const LeafKey first = v.visit.page().key;
  v.press(T::KeyNext);
  TEST_ASSERT_TRUE(v.visit.page().key != first);
}

void test_set_leaf() {
  Visit v("party open; wait 2");
  v.press(T::KeySetLeaf);
  v.expectState(PartyState::Hosting);
}

// --- a held MIDDLE

void test_holding_middle_without_a_leaf_goes_home() {
  Visit v("party open; wait 2");
  v.hold();
  TEST_ASSERT_FALSE(v.visit.isOpen());
  TEST_ASSERT_EQUAL_INT(1, v.board.waysHome);
  TEST_ASSERT_EQUAL_STRING("", v.board.goodbye);
}

void test_holding_middle_at_the_leaf_asks_first() {
  Visit v(kMyLeaf);
  v.hold();
  v.expectBox(T::LeaveAsk);
  v.press(T::KeyStay);
  v.expectBox(kNoText);
  TEST_ASSERT_TRUE(v.visit.isOpen());
}

void test_holding_middle_closes_the_list_of_games() {
  Visit v(kMyLeaf);
  v.press(T::KeyPlay);
  v.run(100);
  TEST_ASSERT_TRUE(v.visit.roundShow().listOpen());
  v.hold();
  v.run(100);
  TEST_ASSERT_FALSE(v.visit.roundShow().listOpen());
  v.expectBox(kNoText);
  TEST_ASSERT_TRUE(v.visit.isOpen());
}

// --- around the leaf

void test_wave_and_glow() {
  Visit v(kItsLeaf);
  const uint8_t waves = v.live().wave(), glows = v.live().glow();
  v.press(T::KeyWave);
  TEST_ASSERT_EQUAL_UINT8(waves + 1, v.live().wave());
  v.press(T::KeyGlow);
  TEST_ASSERT_EQUAL_UINT8(glows + 1, v.live().glow());
  v.run(100);
  ShownPet pets[kShownPets];
  const int n = v.visit.pets(v.now, pets);
  const ShownPet* const own = std::find_if(pets, pets + n, [](const ShownPet& p) { return p.own; });
  TEST_ASSERT_TRUE(own != pets + n);
  TEST_ASSERT_TRUE(own->waveAt != 0 && own->glowAt != 0);
}

void test_supper_begins_the_supper() {
  Visit v(kMyLeaf);
  v.press(T::KeySupper);
  TEST_ASSERT_TRUE(v.party().table().phase == PartyPhase::Supper);
}

// --- at the supper

void test_what_each_dish_key_brings() {
  constexpr struct {
    T key;
    Dish dish;
  } kKeys[] = {{T::KeyCracker, Dish::Cracker}, {T::KeyDrop, Dish::Raindrop}, {T::KeyBerry, Dish::Berry}};
  for (const auto& k : kKeys) {
    Visit v(kMyLeaf);
    v.play("party supper; party skip");
    v.press(k.key);
    TEST_ASSERT_EQUAL_INT(int(k.dish), int(v.live().brought()));
  }
}

void test_the_serving_keys() {
  Visit v("party sim 3; party open; party set; wait 9; party supper; party skip; party skip; party skip");
  const uint8_t first = v.visit.supperShow().picked();
  v.press(T::KeyRight);
  const uint8_t second = v.visit.supperShow().picked();
  TEST_ASSERT_TRUE(first != second);
  v.press(T::KeyLeft);
  TEST_ASSERT_EQUAL_UINT8(first, v.visit.supperShow().picked());
  v.press(T::KeyServe);
  TEST_ASSERT_TRUE(v.visit.supper().served(first));
}

// A thank-you glow is seen on my pet like the one at the leaf before it.
void test_what_each_thank_you_key_does() {
  constexpr struct {
    T key;
    ThankYou thanks;
  } kKeys[] = {{T::KeySplash, ThankYou::Splash}, {T::KeyGlow, ThankYou::Glow}, {T::KeyHop, ThankYou::Hop}};
  for (const auto& k : kKeys) {
    Visit v(kItsLeaf);
    v.press(T::KeyGlow);
    v.run(100);
    const uint32_t greetedAt = v.myGlowAt();
    TEST_ASSERT_TRUE(greetedAt != 0);
    for (int i = 0; i < 400 && v.visit.page().keys[0] != T::KeySplash; ++i) v.run(500);
    v.press(k.key);
    TEST_ASSERT_EQUAL_INT(int(k.thanks), int(v.live().thanks()));
    v.run(100);
    TEST_ASSERT_EQUAL(k.key == T::KeyGlow, v.myGlowAt() != greetedAt);
  }
}

void test_ok_closes_the_card_of_the_supper() {
  Visit v(kMyLeaf);
  v.play("party supper; party skip; party skip; party skip; party skip; party skip; party skip");
  TEST_ASSERT_TRUE(v.visit.screen() == PartyScreen::Supper);
  v.press(T::KeyOk);
  v.run(100);
  TEST_ASSERT_TRUE(v.visit.screen() == PartyScreen::Table);
}

// --- where the words stand

void test_the_place_of_the_words() {
  Visit news("party sim 1; party open; party set; wait 9");
  TEST_ASSERT_TRUE(news.shownIn(Place::Strip, T::Joins));
  TEST_ASSERT_FALSE(news.shownIn(Place::Box, T::Joins));

  Visit card(kGame);
  card.play("game 1; wait 1");
  TEST_ASSERT_TRUE(card.shownIn(Place::Card, T::Together));
  TEST_ASSERT_FALSE(card.shownIn(Place::Box, T::Together));
}

// How a knock ended stands in the box, over the leaf that the page shows. But a question goes first.
void test_the_box_asks_and_says_no_old_news() {
  Visit v("party sim 1; party open; party table two; wait 1; party join");
  for (int i = 0; i < 100 && !v.shown(T::NoAnswer); ++i) v.run(100);
  TEST_ASSERT_TRUE(v.shownIn(Place::Box, T::NoAnswer));
  TEST_ASSERT_FALSE(v.shownIn(Place::Strip, T::NoAnswer));
  v.play("party set");
  v.expectBox(T::NoAnswer);
  v.hold();
  v.expectBox(T::LeaveAsk);
}

// The board may draw between the key and the next loop.
void test_the_box_over_the_card_asks_at_once() {
  Visit v(kGame);
  v.play("game 1; wait 1");
  TEST_ASSERT_TRUE(v.visit.screen() == PartyScreen::Round);
  v.hold();
  v.expectBox(T::LeaveAsk);
  TEST_ASSERT_EQUAL_INT(int(T::KeyHome), int(v.visit.page().keys[1]));
}

// A button that is down when the keys get another meaning must not press the new one.
void test_new_keys_let_go_of_the_buttons() {
  Visit v(kMyLeaf);
  const int before = v.board.letGo;
  v.run(1000);
  TEST_ASSERT_EQUAL_INT(before, v.board.letGo);
  v.play("party friend 1 offer lift; wait 4");
  TEST_ASSERT_TRUE(v.shown(T::Invitation));
  TEST_ASSERT_TRUE(v.board.letGo > before);
}

}  // namespace

void run_visit_key_tests() {
  UnitySetTestFile(__FILE__);
  RUN_TEST(test_join_and_back);
  RUN_TEST(test_next_shows_another_leaf);
  RUN_TEST(test_set_leaf);
  RUN_TEST(test_holding_middle_without_a_leaf_goes_home);
  RUN_TEST(test_holding_middle_at_the_leaf_asks_first);
  RUN_TEST(test_holding_middle_closes_the_list_of_games);
  RUN_TEST(test_wave_and_glow);
  RUN_TEST(test_supper_begins_the_supper);
  RUN_TEST(test_what_each_dish_key_brings);
  RUN_TEST(test_the_serving_keys);
  RUN_TEST(test_what_each_thank_you_key_does);
  RUN_TEST(test_ok_closes_the_card_of_the_supper);
  RUN_TEST(test_the_place_of_the_words);
  RUN_TEST(test_the_box_asks_and_says_no_old_news);
  RUN_TEST(test_the_box_over_the_card_asks_at_once);
  RUN_TEST(test_new_keys_let_go_of_the_buttons);
}
