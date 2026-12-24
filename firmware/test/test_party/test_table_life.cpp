// Feature 7: when a press counts, when the board goes home by itself, and how news are read.
#include "../pet_test_helpers.h"
#include "party_bench.h"
#include "party_life.h"
#include "party_suites.h"

namespace {

using namespace pet;
using namespace bench;
using T = PartyText;

PartyPage withKeys(T left, T middle, T right) {
  PartyPage page;
  page.keys[0] = left;
  page.keys[1] = middle;
  page.keys[2] = right;
  return page;
}

void test_presses_wait_until_new_labels_have_been_read() {
  KeyGuard guard;
  const PartyPage looking = withKeys(T::KeyBack, T::KeySetLeaf, kNoText);
  const PartyPage listed = withKeys(T::KeyBack, T::KeyJoin, T::KeyNext);
  for (uint32_t start : {1000u, 0xFFFFFF00u}) {
    TEST_ASSERT_TRUE(guard.follow(start, looking));
    TEST_ASSERT_FALSE(guard.open(start));
    TEST_ASSERT_FALSE(guard.follow(start + 399, looking));
    TEST_ASSERT_FALSE(guard.open(start + 399));
    TEST_ASSERT_TRUE(guard.open(start + 400));
    TEST_ASSERT_TRUE(guard.follow(start + 500, listed));  // one other label is enough
    TEST_ASSERT_FALSE(guard.open(start + 500));
    TEST_ASSERT_TRUE(guard.open(start + 900));
  }
}

void test_a_guard_that_has_seen_no_page_is_closed() {
  KeyGuard guard;
  TEST_ASSERT_FALSE(guard.open(5000));
  TEST_ASSERT_TRUE(guard.follow(5000, withKeys(kNoText, kNoText, kNoText)));
  TEST_ASSERT_FALSE(guard.open(5399));
  TEST_ASSERT_TRUE(guard.open(5400));
}

void test_a_press_that_began_too_early_does_not_count() {
  KeyGuard guard;
  guard.follow(1000, withKeys(T::KeyBack, T::KeyJoin, T::KeyNext));
  TEST_ASSERT_FALSE(guard.takes(1250, Button::Mid, true));
  TEST_ASSERT_TRUE(guard.takes(1405, Button::Right, true));  // only the finger that was too early
  TEST_ASSERT_FALSE(guard.takes(1410, Button::Mid, false));
  TEST_ASSERT_TRUE(guard.takes(1500, Button::Mid, true));
  TEST_ASSERT_TRUE(guard.takes(1600, Button::Mid, false));
  TEST_ASSERT_TRUE(guard.takes(1700, Button::Mid, false));  // the console sends only the release
}

// The buttons that are down at a change are let go of, so no release of theirs comes any more.
void test_a_change_forgets_the_presses_before_it() {
  KeyGuard guard;
  guard.follow(1000, withKeys(T::KeyBack, T::KeyJoin, T::KeyNext));
  TEST_ASSERT_FALSE(guard.takes(1250, Button::Mid, true));
  guard.follow(1300, withKeys(T::KeyBack, T::KeySetLeaf, kNoText));
  TEST_ASSERT_TRUE(guard.takes(1700, Button::Mid, false));
}

struct Player : Bench {
  // Runs until the board wants to go home, for at most `ms`. Returns when that was.
  uint32_t waitsFor(uint32_t ms, uint8_t neighbour = 0, const TableFrame* says = nullptr) {
    const uint32_t start = now;
    while (now - start < ms) {
      if (says && (now - start) % 500 == 0) hear(neighbour, *says);
      run(100, 100);
      words = patience.step(now, radio, party);
      if (words != kNoText) break;
    }
    return now - start;
  }
  PartyPatience patience{now};
  RadioState radio = RadioState::Ready;
  T words = kNoText;
};

void test_nobody_heard_for_a_minute_means_a_calm_river() {
  Player p;
  TEST_ASSERT_UINT32_WITHIN(200, 60000, p.waitsFor(100000));
  TEST_ASSERT_TRUE(p.words == T::CalmRiver);
}

void test_a_press_starts_the_minute_again() {
  Player p;
  p.waitsFor(40000);
  p.patience.pressed(p.now);
  TEST_ASSERT_UINT32_WITHIN(200, 60000, p.waitsFor(100000));
}

void test_the_minute_begins_when_the_board_can_listen() {
  Player p;
  p.radio = RadioState::Busy;
  p.waitsFor(25000);
  p.radio = RadioState::Ready;
  TEST_ASSERT_UINT32_WITHIN(200, 60000, p.waitsFor(100000));
  TEST_ASSERT_TRUE(p.words == T::CalmRiver);
}

void checkWithoutRadio(RadioState radio, T words) {
  Player p;
  p.radio = radio;
  TEST_ASSERT_UINT32_WITHIN(200, 60000, p.waitsFor(100000));
  TEST_ASSERT_EQUAL_INT(int(words), int(p.words));
}

// It never listened, so it cannot call the river calm.
void test_a_board_without_radio_goes_home_and_says_why() {
  checkWithoutRadio(RadioState::StillBusy, T::WifiStillBusy);
  checkWithoutRadio(RadioState::Failed, T::RadioFailed);
}

void test_a_listed_leaf_gives_five_minutes() {
  Player p;
  const TableFrame fern = tableOf({kFern});
  TEST_ASSERT_UINT32_WITHIN(200, 300000, p.waitsFor(400000, kFern, &fern));
  TEST_ASSERT_TRUE(p.words == T::DriftsOn);
}

void test_a_host_waits_three_minutes_for_the_first_guest() {
  Player p;
  p.host();
  p.waitsFor(100000);
  TEST_ASSERT_TRUE(p.words == kNoText);
  p.patience.pressed(p.now);  // a wave does not bring anybody
  TEST_ASSERT_UINT32_WITHIN(300, 80000, p.waitsFor(200000));
  TEST_ASSERT_TRUE(p.words == T::CalmRiver);
}

void test_the_three_minutes_begin_when_the_leaf_is_set() {
  Player p;
  for (int i = 0; i < 4; ++i) {  // it looked for longer than that before
    p.waitsFor(50000);
    p.patience.pressed(p.now);
  }
  p.host();
  TEST_ASSERT_UINT32_WITHIN(300, 180000, p.waitsFor(250000));
  TEST_ASSERT_TRUE(p.words == T::CalmRiver);
}

void test_a_guest_that_does_nothing_drifts_home_after_five_minutes() {
  Player p;
  const TableFrame ours = tableOf({kFern, kMe});
  p.sitWithFern(ours);
  TEST_ASSERT_UINT32_WITHIN(200, 300000, p.waitsFor(400000, kFern, &ours));
  TEST_ASSERT_TRUE(p.words == T::DriftsOn);
}

void test_the_host_waits_again_from_when_the_last_friend_left() {
  Player p;
  p.host({kFern});
  p.guest(kFern, SeatWant::Sit);
  p.waitsFor(5000);
  p.guest(kFern, SeatWant::Leave);
  TEST_ASSERT_UINT32_WITHIN(3000, 180000, p.waitsFor(250000));
  TEST_ASSERT_TRUE(p.words == T::CalmRiver);
}

void expectHomeNews(HomeNews expected, HomeView view, bool grew, bool found) {
  TEST_ASSERT_EQUAL_INT(int(expected), int(nextHomeNews(view, grew, found)));
}

constexpr HomeView kHome = {false, false, false, true};
constexpr HomeView kReading = {true, false, false, true};
constexpr HomeView kVisiting = {false, true, false, false};
constexpr HomeView kDormant = {false, false, true, true};
constexpr HomeView kInAMenu = {false, false, false, false};

void test_growing_up_is_shown_before_a_find() {
  expectHomeNews(HomeNews::Growth, kHome, true, true);
  expectHomeNews(HomeNews::Find, kHome, false, true);
  expectHomeNews(HomeNews::None, kHome, false, false);
}

void test_growing_up_waits_for_the_way_home_and_its_goodbye() {
  expectHomeNews(HomeNews::None, kVisiting, true, false);
  expectHomeNews(HomeNews::None, kReading, true, true);
  expectHomeNews(HomeNews::Growth, kInAMenu, true, false);
}

void test_growing_up_is_not_shown_over_a_deep_sleep() {
  expectHomeNews(HomeNews::None, kDormant, true, false);
}

void test_a_find_waits_for_home() {
  expectHomeNews(HomeNews::None, kInAMenu, false, true);
  expectHomeNews(HomeNews::None, kReading, false, true);
}

struct Reader : Bench {
  void step(uint32_t ms) {
    run(ms);
    news.step(now, party, lobby.page(now, RadioState::Ready, party));
  }
  // I knock at the leaf of FERN in vain. She is heard until then, but she never speaks to me.
  void knockInVain() {
    const TableFrame leaf = tableOf({kFern});
    joinFern(leaf);
    while (party.state() == PartyState::Joining) {
      hear(kFern, leaf);
      step(100);
    }
  }
  void expectLine(const char* line) {
    char text[kStripChars + 1] = "";
    TEST_ASSERT_TRUE_MESSAGE(news.showing(), line);
    news.text(text, sizeof(text));
    TEST_ASSERT_EQUAL_STRING(line, text);
  }
  NewsLine news;
  PartyLobby lobby{now};
};

void test_news_are_read_one_after_the_other() {
  Reader r;
  r.host({kFern, kPip});
  r.step(10);
  r.expectLine("FERN joins the leaf!");
  r.step(2400);
  r.expectLine("FERN joins the leaf!");
  r.step(110);
  r.expectLine("PIP joins the leaf!");
}

void test_news_of_my_own_pet_take_their_turn() {
  Reader r;
  r.news.say(T::StayingUp);
  r.step(10);
  r.expectLine("staying up for friends");
  TEST_ASSERT_FALSE(r.news.aboutMyKnock());
  r.step(2510);
  TEST_ASSERT_FALSE(r.news.showing());
}

void test_news_can_name_a_number() {
  Reader r;
  r.news.say(T::SupperJoy, 8);
  r.step(10);
  r.expectLine("+8 joy from the supper");
  r.news.say(T::SupperJoy, 5);  // the next one waits for its turn
  r.step(1000);
  r.expectLine("+8 joy from the supper");
  r.step(1510);
  r.expectLine("+5 joy from the supper");
}

// At bedtime a supper can count in the same loop. The same words wait only once, with the newest number.
void test_news_of_my_own_pet_wait_in_a_row() {
  Reader r;
  r.host({kFern});
  r.news.say(T::SupperJoy, 8);
  r.news.say(T::StayingUp);
  r.news.say(T::SupperJoy, 5);
  for (const char* line : {"+5 joy from the supper", "staying up for friends", "FERN joins the leaf!"}) {
    r.step(10);
    r.expectLine(line);
    r.step(2480);
    r.expectLine(line);
    r.step(10);
  }
}

void test_the_newest_of_too_many_news_is_told() {
  Reader r;
  for (T what : {T::SupperJoy, T::StayingUp, T::KeepsLeaf, T::YouKeepLeaf}) r.news.say(what);
  r.step(10);
  r.step(2510);
  r.expectLine("staying up for friends");
  r.step(2510);
  r.expectLine("you keep the leaf now");
  r.step(2510);
  TEST_ASSERT_FALSE(r.news.showing());
}

void test_a_knock_that_came_to_nothing_is_told_in_the_box() {
  Reader r;
  r.joinFern(tableOf({kFern}));
  r.step(kJoinMs + 100);
  r.expectLine("no answer from FERN");
  TEST_ASSERT_TRUE(r.news.aboutMyKnock());
  r.step(1900);
  TEST_ASSERT_TRUE(r.news.showing());
  r.step(110);
  TEST_ASSERT_FALSE(r.news.showing());
}

TableFrame leafOfPip() {
  TableFrame t = tableOf({kPip});
  t.head.table = kTable + 1;
  return t;
}

// It would stand over the name of that leaf, and Join means that one.
void test_the_end_of_a_knock_never_hides_another_leaf() {
  Reader r;
  r.knockInVain();
  r.expectLine("no answer from FERN");
  r.hear(kPip, leafOfPip());
  r.step(10);
  r.expectLine("no answer from FERN");  // her leaf is still the one on the page
  r.hear(kFern, goodbye(tableOf({kFern})));
  r.step(10);
  TEST_ASSERT_FALSE(r.news.showing());
}

void test_the_end_of_a_knock_is_not_told_over_another_leaf() {
  Reader r;
  r.joinFern(tableOf({kFern}));
  r.run(kJoinMs - 100);
  r.hear(kPip, leafOfPip());
  r.step(200);
  TEST_ASSERT_TRUE(r.party.state() == PartyState::Looking);
  TEST_ASSERT_FALSE(r.news.showing());
}

void test_the_end_of_a_knock_goes_when_a_key_acts() {
  Reader r;
  r.knockInVain();
  r.news.keyActs();
  TEST_ASSERT_FALSE(r.news.showing());
}

void test_other_news_stay_when_a_key_acts() {
  Reader r;
  r.host({kFern});
  r.step(10);
  r.news.keyActs();
  r.expectLine("FERN joins the leaf!");
}

void test_a_full_leaf_is_not_told_twice() {
  Reader r;
  r.joinFern(tableOf({kFern}));
  r.hear(kFern, tableOf({kFern, kPip, kOlga, 5}));
  r.step(10);
  TEST_ASSERT_TRUE(r.party.state() == PartyState::Looking);
  TEST_ASSERT_TRUE(r.lobby.page(r.now, RadioState::Ready, r.party).line2 == T::LeafFull);
  TEST_ASSERT_FALSE(r.news.showing());
}

void test_a_friend_without_a_name_is_told_by_its_form() {
  Reader r;
  SeatFrame knock = seatOf(kFern, SeatWant::Knock);
  r.party.setLeaf(r.now);
  r.run(10);
  knock.head.table = r.party.table().head.table;
  knock.card.name[0] = '\0';
  r.hear(kFern, knock);
  r.step(100);
  r.expectLine("Cobble joins the leaf!");
}

}  // namespace

void run_table_life_tests() {
  UnitySetTestFile(__FILE__);
  RUN_TEST(test_presses_wait_until_new_labels_have_been_read);
  RUN_TEST(test_a_guard_that_has_seen_no_page_is_closed);
  RUN_TEST(test_a_press_that_began_too_early_does_not_count);
  RUN_TEST(test_a_change_forgets_the_presses_before_it);
  RUN_TEST(test_nobody_heard_for_a_minute_means_a_calm_river);
  RUN_TEST(test_a_press_starts_the_minute_again);
  RUN_TEST(test_the_minute_begins_when_the_board_can_listen);
  RUN_TEST(test_a_board_without_radio_goes_home_and_says_why);
  RUN_TEST(test_a_listed_leaf_gives_five_minutes);
  RUN_TEST(test_a_host_waits_three_minutes_for_the_first_guest);
  RUN_TEST(test_the_three_minutes_begin_when_the_leaf_is_set);
  RUN_TEST(test_a_guest_that_does_nothing_drifts_home_after_five_minutes);
  RUN_TEST(test_the_host_waits_again_from_when_the_last_friend_left);
  RUN_TEST(test_growing_up_is_shown_before_a_find);
  RUN_TEST(test_growing_up_waits_for_the_way_home_and_its_goodbye);
  RUN_TEST(test_growing_up_is_not_shown_over_a_deep_sleep);
  RUN_TEST(test_a_find_waits_for_home);
  RUN_TEST(test_news_are_read_one_after_the_other);
  RUN_TEST(test_news_of_my_own_pet_take_their_turn);
  RUN_TEST(test_news_can_name_a_number);
  RUN_TEST(test_news_of_my_own_pet_wait_in_a_row);
  RUN_TEST(test_the_newest_of_too_many_news_is_told);
  RUN_TEST(test_a_knock_that_came_to_nothing_is_told_in_the_box);
  RUN_TEST(test_the_end_of_a_knock_never_hides_another_leaf);
  RUN_TEST(test_the_end_of_a_knock_is_not_told_over_another_leaf);
  RUN_TEST(test_the_end_of_a_knock_goes_when_a_key_acts);
  RUN_TEST(test_other_news_stay_when_a_key_acts);
  RUN_TEST(test_a_full_leaf_is_not_told_twice);
  RUN_TEST(test_a_friend_without_a_name_is_told_by_its_form);
}
