// Feature 7: when a press counts, when the board goes home by itself, and what waits for the player there.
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

void test_each_of_the_three_labels_is_watched() {
  const PartyPage others[] = {withKeys(T::KeyWave, T::KeySetLeaf, kNoText),
                              withKeys(T::KeyBack, T::KeyJoin, kNoText),
                              withKeys(T::KeyBack, T::KeySetLeaf, T::KeyNext)};
  for (const PartyPage& other : others) {
    KeyGuard guard;
    guard.follow(1000, withKeys(T::KeyBack, T::KeySetLeaf, kNoText));
    TEST_ASSERT_TRUE(guard.follow(2000, other));
  }
}

// Somebody can sit at the leaf for weeks and wave now and then.
void test_labels_that_have_been_read_stay_open() {
  KeyGuard guard;
  const PartyPage page = withKeys(T::KeyWave, kNoText, T::KeyGlow);
  const uint32_t later = 1000 + 0x80000001u;  // 24.9 days: the clock takes the change for one of the future
  guard.follow(1000, page);
  guard.follow(1400, page);
  guard.follow(later, page);
  TEST_ASSERT_TRUE(guard.open(later));
}

// The same keys, but Play would ask for another game than the one I have read.
void test_the_same_keys_about_something_else_are_new() {
  KeyGuard guard;
  PartyPage page = withKeys(T::KeyUp, T::KeyPlay, T::KeyDown);
  guard.follow(1000, page);
  TEST_ASSERT_FALSE(guard.follow(2000, page));
  ++page.about;
  TEST_ASSERT_TRUE(guard.follow(3000, page));
  TEST_ASSERT_FALSE(guard.open(3000));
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

// The end of a press can get lost, and the console sends no beginning. The next press counts all the same, also for
// MIDDLE, which acts when it ends.
void test_only_the_press_that_was_too_early_is_lost() {
  KeyGuard guard;
  guard.follow(1000, withKeys(T::KeyBack, T::KeyJoin, T::KeyNext));
  TEST_ASSERT_FALSE(guard.takes(1250, Button::Mid, true));
  TEST_ASSERT_FALSE(guard.takes(1300, Button::Left, false));
  TEST_ASSERT_TRUE(guard.takes(1500, Button::Mid, true));
  TEST_ASSERT_TRUE(guard.takes(1600, Button::Mid, false));
  TEST_ASSERT_TRUE(guard.takes(1600, Button::Left, false));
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
  uint32_t waitsFor(uint32_t ms) { return waitsFor(ms, [] {}); }
  template <class Neighbour>
  uint32_t waitsFor(uint32_t ms, Neighbour speaks) {  // twice a second
    const uint32_t start = now;
    while (now - start < ms) {
      if ((now - start) % 500 == 0) speaks();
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
  for (const RadioState before : {RadioState::Busy, RadioState::Starting}) {
    Player p;
    p.radio = before;
    p.waitsFor(25000);
    p.radio = RadioState::Ready;
    TEST_ASSERT_UINT32_WITHIN(200, 60000, p.waitsFor(100000));
    TEST_ASSERT_TRUE(p.words == T::CalmRiver);
  }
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
  TEST_ASSERT_UINT32_WITHIN(200, 300000, p.waitsFor(400000, [&p] { p.hear(kFern, tableOf({kFern})); }));
  TEST_ASSERT_TRUE(p.words == T::DriftsOn);
}

// Its page is on the screen, and tells the player what to do about it.
void test_a_leaf_from_another_time_gives_five_minutes_too() {
  Player p;
  TEST_ASSERT_UINT32_WITHIN(200, 300000, p.waitsFor(400000, [&p] { p.hearOtherVersion(); }));
  TEST_ASSERT_TRUE(p.words == T::DriftsOn);
}

// Only a guest of some leaf is in range. Its host may be heard any moment.
void test_a_guest_in_range_gives_five_minutes_too() {
  Player p;
  const SeatFrame pip = seatOf(kPip, SeatWant::Sit, nonceOf(kFern));
  TEST_ASSERT_UINT32_WITHIN(200, 300000, p.waitsFor(400000, [&] { p.hear(kPip, pip); }));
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
  TEST_ASSERT_UINT32_WITHIN(200, 300000, p.waitsFor(400000, [&] { p.hear(kFern, ours); }));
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
  expectHomeNews(HomeNews::Find, kDormant, true, true);  // a find does not wait for that
}

void test_a_find_waits_for_home() {
  expectHomeNews(HomeNews::None, kInAMenu, false, true);
  expectHomeNews(HomeNews::None, kReading, false, true);
}

}  // namespace

void run_table_life_tests() {
  UnitySetTestFile(__FILE__);
  RUN_TEST(test_presses_wait_until_new_labels_have_been_read);
  RUN_TEST(test_each_of_the_three_labels_is_watched);
  RUN_TEST(test_labels_that_have_been_read_stay_open);
  RUN_TEST(test_the_same_keys_about_something_else_are_new);
  RUN_TEST(test_a_guard_that_has_seen_no_page_is_closed);
  RUN_TEST(test_a_press_that_began_too_early_does_not_count);
  RUN_TEST(test_only_the_press_that_was_too_early_is_lost);
  RUN_TEST(test_a_change_forgets_the_presses_before_it);
  RUN_TEST(test_nobody_heard_for_a_minute_means_a_calm_river);
  RUN_TEST(test_a_press_starts_the_minute_again);
  RUN_TEST(test_the_minute_begins_when_the_board_can_listen);
  RUN_TEST(test_a_board_without_radio_goes_home_and_says_why);
  RUN_TEST(test_a_listed_leaf_gives_five_minutes);
  RUN_TEST(test_a_leaf_from_another_time_gives_five_minutes_too);
  RUN_TEST(test_a_guest_in_range_gives_five_minutes_too);
  RUN_TEST(test_a_host_waits_three_minutes_for_the_first_guest);
  RUN_TEST(test_the_three_minutes_begin_when_the_leaf_is_set);
  RUN_TEST(test_a_guest_that_does_nothing_drifts_home_after_five_minutes);
  RUN_TEST(test_the_host_waits_again_from_when_the_last_friend_left);
  RUN_TEST(test_growing_up_is_shown_before_a_find);
  RUN_TEST(test_growing_up_waits_for_the_way_home_and_its_goodbye);
  RUN_TEST(test_growing_up_is_not_shown_over_a_deep_sleep);
  RUN_TEST(test_a_find_waits_for_home);
}
