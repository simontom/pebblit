// Feature 7: what the player reads and may press while looking for a leaf and around it.
#include "../pet_test_helpers.h"
#include "party_bench.h"
#include "party_life.h"
#include "party_page.h"
#include "party_suites.h"

namespace {

using namespace pet;
using namespace bench;
using T = PartyText;

// A board, and the page that its player sees.
struct Player : Bench {
  PartyPage page(RadioState radio = RadioState::Ready) { return lobby.page(now, radio, party); }

  void expectPage(T strip, T line1, T line2, T left, T middle, T right, RadioState radio = RadioState::Ready) {
    const PartyPage p = page(radio);
    TEST_ASSERT_EQUAL_INT_MESSAGE(int(strip), int(p.strip), "strip");
    TEST_ASSERT_EQUAL_INT_MESSAGE(int(line1), int(p.line1), "line 1");
    TEST_ASSERT_EQUAL_INT_MESSAGE(int(line2), int(p.line2), "line 2");
    TEST_ASSERT_EQUAL_INT_MESSAGE(int(left), int(p.keys[0]), "LEFT");
    TEST_ASSERT_EQUAL_INT_MESSAGE(int(middle), int(p.keys[1]), "MIDDLE");
    TEST_ASSERT_EQUAL_INT_MESSAGE(int(right), int(p.keys[2]), "RIGHT");
  }

  // The page has been on the screen long enough: its keys count.
  void reads(const char* name) {
    TEST_ASSERT_EQUAL_STRING(name, page().name);
    guard.follow(now, page());
    run(400);
    TEST_ASSERT_FALSE(guard.follow(now, page()));
    TEST_ASSERT_TRUE(guard.open(now));
  }
  // Now Join would take it to another leaf than a moment ago.
  void expectNewMeaning(const char* name) {
    TEST_ASSERT_EQUAL_STRING(name, page().name);
    TEST_ASSERT_TRUE_MESSAGE(guard.follow(now, page()), "the keys mean something else");
    TEST_ASSERT_FALSE(guard.open(now + 399));
    TEST_ASSERT_TRUE(guard.open(now + 400));
  }

  PartyLobby lobby{now};
  KeyGuard guard;
};

constexpr T kNo = kNoText;

TableFrame fullTable(uint8_t board) {
  return tableOf({board, kPip, kOlga, 5});
}

TableFrame tableNumber(uint32_t number, std::initializer_list<uint8_t> boards) {
  TableFrame t = tableOf(boards);
  t.head.table = number;
  return t;
}

void test_the_radio_is_not_ready_yet() {
  Player p;
  p.expectPage(kNo, T::WifiBusy, kNo, T::KeyBack, kNo, kNo, RadioState::Busy);
  p.expectPage(kNo, T::WifiStillBusy, T::TryAgain, T::KeyBack, T::KeyRetry, kNo, RadioState::StillBusy);
  p.expectPage(kNo, T::RadioFailed, T::TryAgain, T::KeyBack, T::KeyRetry, kNo, RadioState::Failed);
  p.expectPage(kNo, T::Listening, kNo, T::KeyBack, kNo, kNo, RadioState::Starting);
}

void test_it_listens_before_it_says_that_nobody_is_there() {
  Player p;
  p.run(1490);
  p.expectPage(kNo, T::Listening, kNo, T::KeyBack, T::KeySetLeaf, kNo);
  p.run(20);
  p.expectPage(kNo, T::NoLeafYet, T::SetOne, T::KeyBack, T::KeySetLeaf, kNo);
}

// The radio may have been busy for a while. And what the player chose at the last visit is over.
void test_a_visit_begins_with_listening_and_the_first_leaf() {
  Player p;
  p.run(2000);
  p.lobby.open(p.now);
  p.run(1490);
  p.expectPage(kNo, T::Listening, kNo, T::KeyBack, T::KeySetLeaf, kNo);
  p.hear(kFern, tableNumber(1, {kFern, kPip}));
  p.hear(kOlga, tableNumber(2, {kOlga}));
  p.lobby.next(p.party.leaves());
  TEST_ASSERT_EQUAL_STRING("OLGA", p.page().name);
  p.lobby.open(p.now);
  TEST_ASSERT_EQUAL_STRING("FERN", p.page().name);
}

void test_a_guest_nearby_means_a_leaf_is_near() {
  for (const uint32_t listened : {0u, 2000u}) {
    Player p;
    p.run(listened);
    p.hear(kPip, seatOf(kPip, SeatWant::Sit, nonceOf(kFern)));
    p.expectPage(kNo, T::LeafNear, T::OneMoment, T::KeyBack, T::KeySetLeaf, kNo);
  }
}

void test_a_leaf_with_room_can_be_joined() {
  Player p;
  p.hear(kFern, tableOf({kFern, kPip}));
  p.expectPage(kNo, T::SetByFriend, T::HereOf, T::KeyBack, T::KeyJoin, T::KeyNext);
  const PartyPage page = p.page();
  TEST_ASSERT_EQUAL_STRING("FERN", page.name);
  TEST_ASSERT_EQUAL_UINT8(2, page.n);
  TEST_ASSERT_EQUAL_UINT8(4, page.m);
  TEST_ASSERT_TRUE(p.party.join(p.now, page.leaf));
  p.expectPage(kNo, T::Reaching, kNo, T::KeyBack, kNo, kNo);
  TEST_ASSERT_EQUAL_STRING("FERN", p.page().name);
}

void test_a_full_leaf_offers_only_the_next_one() {
  Player p;
  p.hear(kFern, fullTable(kFern));
  p.expectPage(kNo, T::SetByFriend, T::LeafFull, T::KeyBack, kNo, T::KeyNext);
  p.lobby.next(p.party.leaves());
  p.expectPage(kNo, T::OrOwnLeaf, kNo, T::KeyBack, T::KeySetLeaf, T::KeyNext);
  p.lobby.next(p.party.leaves());
  p.expectPage(kNo, T::SetByFriend, T::LeafFull, T::KeyBack, kNo, T::KeyNext);
}

void test_the_player_stays_on_a_leaf_when_the_list_is_sorted_anew() {
  Player p;
  p.hear(kFern, tableNumber(1, {kFern, kPip}));
  p.hear(kOlga, tableNumber(2, {kOlga}));
  TEST_ASSERT_EQUAL_STRING("FERN", p.page().name);  // most guests first
  p.lobby.next(p.party.leaves());
  TEST_ASSERT_EQUAL_STRING("OLGA", p.page().name);
  p.hear(kOlga, tableNumber(2, {kOlga, 5, 6}));  // now OLGA is the first
  TEST_ASSERT_EQUAL_STRING("OLGA", p.page().name);
  p.hear(kOlga, tableNumber(2, {kOlga}));  // and now FERN is again
  const PartyPage page = p.page();
  TEST_ASSERT_EQUAL_STRING("OLGA", page.name);
  TEST_ASSERT_TRUE(p.party.join(p.now, page.leaf));
  TEST_ASSERT_EQUAL_STRING("OLGA", p.page().name);
}

void test_a_leaf_that_is_gone_makes_room_for_the_first_one() {
  Player p;
  p.hear(kFern, tableNumber(1, {kFern, kPip}));
  p.hear(kOlga, tableNumber(2, {kOlga}));
  p.lobby.next(p.party.leaves());
  TEST_ASSERT_EQUAL_STRING("OLGA", p.page().name);
  for (int i = 0; i < 30; ++i) {  // she is silent for 3 s
    p.hear(kFern, tableNumber(1, {kFern, kPip}));
    p.run(100);
  }
  TEST_ASSERT_EQUAL_STRING("FERN", p.page().name);
  p.hear(kOlga, tableNumber(2, {kOlga}));  // the player looks at FERN now
  TEST_ASSERT_EQUAL_STRING("FERN", p.page().name);
}

// A table that fell apart has a host in each half. The choice is one of them, not just the table.
void test_the_player_stays_on_one_of_two_hosts_of_a_table() {
  Player p;
  p.hear(kFern, tableNumber(1, {kFern, 5}));
  p.hear(kOlga, tableNumber(1, {kOlga}));
  TEST_ASSERT_EQUAL_STRING("FERN", p.page().name);
  p.lobby.next(p.party.leaves());
  TEST_ASSERT_EQUAL_STRING("OLGA", p.page().name);
}

void test_a_board_with_another_version_can_only_be_passed() {
  Player p;
  p.hearOtherVersion();
  p.expectPage(kNo, T::OtherTime, T::NeedsVersion, T::KeyBack, kNo, T::KeyNext);
}

// Most guests first, other versions last. That order counts as long as the player has not pressed Next.
void test_the_first_leaf_of_the_list_is_shown_first() {
  Player p;
  p.hearOtherVersion();
  p.expectPage(kNo, T::OtherTime, T::NeedsVersion, T::KeyBack, kNo, T::KeyNext);
  p.hear(kFern, tableNumber(1, {kFern}));
  TEST_ASSERT_EQUAL_STRING("FERN", p.page().name);
  p.hear(kPip, tableNumber(2, {kPip, kOlga}));
  TEST_ASSERT_EQUAL_STRING("PIP", p.page().name);
}

// The player had pressed Next, for OLGA or for an own leaf, before everybody fell silent.
void test_after_an_empty_list_the_first_leaf_is_shown() {
  for (const int presses : {1, 2}) {
    Player p;
    p.hear(kFern, tableNumber(1, {kFern, kPip}));
    p.hear(kOlga, tableNumber(2, {kOlga}));
    for (int i = 0; i < presses; ++i) p.lobby.next(p.party.leaves());
    TEST_ASSERT_TRUE(p.page().line1 == (presses == 1 ? T::SetByFriend : T::OrOwnLeaf));
    p.run(3100);  // both are silent
    p.expectPage(kNo, T::NoLeafYet, T::SetOne, T::KeyBack, T::KeySetLeaf, kNo);
    p.hear(kFern, tableNumber(1, {kFern, kPip}));
    p.hear(kOlga, tableNumber(2, {kOlga}));
    TEST_ASSERT_EQUAL_STRING("FERN", p.page().name);
  }
}

void test_join_does_not_change_its_leaf_under_the_finger() {
  Player p;
  p.hear(kFern, tableNumber(1, {kFern, kPip}));
  p.hear(kOlga, tableNumber(2, {kOlga}));
  p.lobby.next(p.party.leaves());
  p.reads("OLGA");
  p.hear(kOlga, goodbye(tableNumber(2, {kOlga})));
  p.expectNewMeaning("FERN");
}

void test_a_host_waits_for_friends_at_its_leaf() {
  Player p;
  p.host();
  p.expectPage(T::LeafIsSet, T::HowToJoin, kNo, T::KeyWave, T::KeyHome, kNo);
}

void test_a_lonely_host_is_shown_another_leaf_with_room() {
  Player p;
  p.host();
  p.hear(kFern, fullTable(kFern));
  p.expectPage(T::LeafIsSet, T::HowToJoin, kNo, T::KeyWave, T::KeyHome, kNo);
  p.hear(kPip, tableNumber(2, {kPip, kOlga}));
  p.expectPage(T::OtherLeaf, T::HereOf, kNo, T::KeyWave, T::KeyJoin, kNo);
  const PartyPage page = p.page();
  TEST_ASSERT_EQUAL_STRING("PIP", page.name);
  TEST_ASSERT_EQUAL_UINT8(2, page.n);
  TEST_ASSERT_TRUE(p.party.join(p.now, page.leaf));
}

// The first speaks another version. OLGA keeps the other half of my own table, and that heals by itself.
void test_a_lonely_host_is_not_shown_a_leaf_that_it_cannot_join() {
  Player p;
  p.host();
  p.hearOtherVersion();
  p.expectPage(T::LeafIsSet, T::HowToJoin, kNo, T::KeyWave, T::KeyHome, kNo);
  p.hear(kOlga, tableNumber(p.party.table().head.table, {kOlga}));
  TEST_ASSERT_TRUE(p.party.hosting());
  TEST_ASSERT_EQUAL_UINT8(2, p.party.leaves().size());
  p.expectPage(T::LeafIsSet, T::HowToJoin, kNo, T::KeyWave, T::KeyHome, kNo);
}

// The 400 ms are for what other boards do. The player's own Next needs none.
void test_next_can_be_pressed_quickly() {
  Player p;
  p.hear(kFern, tableNumber(1, {kFern, kPip}));
  p.hear(kOlga, tableNumber(2, {kOlga}));
  p.reads("FERN");
  p.guard.chose(p.lobby.next(p.party.leaves()));
  TEST_ASSERT_EQUAL_STRING("OLGA", p.page().name);
  TEST_ASSERT_FALSE(p.guard.follow(p.now, p.page()));
  TEST_ASSERT_TRUE(p.guard.open(p.now));
  p.hear(kOlga, goodbye(tableNumber(2, {kOlga})));
  p.expectNewMeaning("FERN");
  p.guard.chose(p.lobby.next(p.party.leaves()));  // "or set your own leaf": other labels, so it waits
  TEST_ASSERT_TRUE(p.guard.follow(p.now, p.page()));
}

void test_a_lonely_host_is_shown_the_first_leaf_of_the_list() {
  Player p;
  p.host();
  p.hear(kFern, tableNumber(1, {kFern}));
  p.hear(kPip, tableNumber(2, {kPip, kOlga}));  // most guests
  TEST_ASSERT_EQUAL_STRING("PIP", p.page().name);
}

void test_a_lonely_host_keeps_the_leaf_that_it_looks_at() {
  Player p;
  p.host();
  p.hear(kFern, tableNumber(1, {kFern}));
  p.reads("FERN");
  p.hear(kPip, tableNumber(2, {kPip, kOlga}));  // more guests: now the first of the list
  TEST_ASSERT_EQUAL_STRING("FERN", p.page().name);
  TEST_ASSERT_TRUE(p.party.leaves().at(p.page().leaf)->host == nonceOf(kFern));
  p.hear(kFern, tableNumber(1, {kFern, 5, 6, 7}));  // no room any more
  p.expectNewMeaning("PIP");
}

void test_a_host_with_friends_can_start_the_supper() {
  Player p;
  p.host({kFern, kPip});
  p.expectPage(T::AtTheLeaf, kNo, kNo, T::KeyWave, T::KeySupper, T::KeyPlay);
  TEST_ASSERT_EQUAL_UINT8(3, p.page().n);
  int home = 0;  // no key says how to go home
  for (int second = 0; second < 8; ++second, p.run(1000)) home += p.page().strip == T::HoldHome;
  TEST_ASSERT_INT_WITHIN(1, 2, home);
}

// Back at the leaf while the others still eat or play, or somebody comes in the middle of it.
void test_no_supper_and_no_game_before_the_last_one_is_over() {
  for (PartyPhase phase : {PartyPhase::Supper, PartyPhase::Offer, PartyPhase::Countdown, PartyPhase::Playing,
                           PartyPhase::Results}) {
    Player p;
    p.host({kFern, kPip});
    TEST_ASSERT_TRUE(p.party.setPhase(p.now, phase, 5000));
    p.expectPage(T::AtTheLeaf, kNo, kNo, T::KeyWave, kNo, T::KeyGlow);
    Player g;
    TableFrame t = tableOf({kFern, kMe});
    t.phase = phase;
    g.sitWithFern(t);
    const PartyPage page = g.page();
    TEST_ASSERT_TRUE(page.keys[0] == T::KeyWave && page.keys[1] == kNo && page.keys[2] == T::KeyGlow);
  }
}

void test_a_guest_without_friends_has_nobody_to_play_with() {
  Player p;
  TableFrame t = tableOf({kFern, kMe});
  p.sitWithFern(t);
  p.run(3000);  // FERN is in the mist
  TEST_ASSERT_TRUE(p.at(0).state == SeatState::Away);
  const PartyPage page = p.page();
  TEST_ASSERT_TRUE(page.keys[0] == T::KeyWave && page.keys[1] == kNo && page.keys[2] == T::KeyGlow);
}

void test_there_is_no_supper_while_the_only_friend_is_in_the_mist() {
  Player p;
  p.host({kFern});
  p.run(4000);
  TEST_ASSERT_TRUE(p.at(1).state == SeatState::Away);
  p.expectPage(T::AtTheLeaf, kNo, kNo, T::KeyWave, kNo, T::KeyGlow);
}

void test_a_guest_is_told_now_and_then_how_to_go_home() {
  Player p;
  p.sitWithFern(tableOf({kFern, kMe}));
  int home = 0, here = 0;
  for (int second = 0; second < 60; ++second) {
    const PartyPage page = p.page();
    home += page.strip == T::HoldHome;
    here += page.strip == T::AtTheLeaf;
    TEST_ASSERT_TRUE(page.keys[0] == T::KeyWave && page.keys[1] == T::KeyGlow && page.keys[2] == T::KeyPlay);
    p.hear(kFern, tableOf({kFern, kMe}));
    p.run(1000);
  }
  TEST_ASSERT_EQUAL_INT(60, home + here);
  TEST_ASSERT_INT_WITHIN(6, 15, home);
}

struct Guest : Player {
  // My host does not hear me and frees my seat. I knock, and stay at the leaf.
  void loseSeat() {
    sitWithFern(tableOf({kFern, kMe, kPip}));
    hear(kFern, tableOf({kFern, kPip}));
    TEST_ASSERT_TRUE(party.state() == PartyState::Rejoining);
  }
  PartyPage covered() {
    PartyPage p = page();
    box.cover(p, party);
    return p;
  }
  LeaveBox box;
};

void test_a_pet_that_lost_its_seat_is_still_at_the_leaf() {
  Guest g;
  g.loseSeat();
  TEST_ASSERT_TRUE(g.party.atLeaf());
  g.expectPage(T::AtTheLeaf, kNo, kNo, T::KeyWave, kNo, T::KeyGlow);
  TEST_ASSERT_EQUAL_UINT8(3, g.page().n);  // the two that the host names, and mine
}

void test_a_pet_that_lost_its_seat_next_to_one_friend_is_no_host() {
  Guest g;
  g.sitWithFern(tableOf({kFern, kMe}));
  g.hear(kFern, tableOf({kFern}));  // a table of one, but not mine
  g.expectPage(T::AtTheLeaf, kNo, kNo, T::KeyWave, kNo, T::KeyGlow);
}

void test_leaving_is_asked_only_at_the_leaf() {
  Guest g;
  TEST_ASSERT_FALSE(g.box.ask(g.party));
  g.hear(kFern, tableOf({kFern}));
  TEST_ASSERT_TRUE(g.party.join(g.now, 0));
  TEST_ASSERT_FALSE(g.box.ask(g.party));  // still on its way
  TEST_ASSERT_TRUE(g.covered().line1 == T::Reaching);
}

void test_the_question_stays_while_the_pet_knocks_again() {
  Guest g;
  g.loseSeat();
  TEST_ASSERT_TRUE(g.box.ask(g.party));
  const PartyPage p = g.covered();
  TEST_ASSERT_TRUE(p.line1 == T::LeaveAsk && p.strip == T::AtTheLeaf);
  TEST_ASSERT_TRUE(p.keys[0] == T::KeyStay && p.keys[1] == T::KeyHome && p.keys[2] == T::KeyStay);
  g.box.close();
  TEST_ASSERT_TRUE(g.covered().keys[0] == T::KeyWave);
}

// Under the box no key means a leaf, so a leaf that comes or goes there takes no key from the player.
void test_the_question_is_about_no_other_leaf() {
  Guest g;
  g.host();
  g.hear(kPip, tableNumber(2, {kPip}));
  TEST_ASSERT_TRUE(g.page().strip == T::OtherLeaf);
  TEST_ASSERT_TRUE(g.box.ask(g.party));
  TEST_ASSERT_EQUAL_UINT8(kNoLeaf, g.covered().leaf);
  TEST_ASSERT_TRUE(g.guard.follow(g.now, g.covered()));
  g.hear(kPip, goodbye(tableNumber(2, {kPip})));
  TEST_ASSERT_TRUE(g.page().strip == T::LeafIsSet);
  TEST_ASSERT_FALSE(g.guard.follow(g.now, g.covered()));
}

// Everybody is gone and the pet looks for a leaf again: a question from before does not come back at the next one.
void test_the_question_goes_with_the_leaf() {
  Guest g;
  g.loseSeat();
  TEST_ASSERT_TRUE(g.box.ask(g.party));
  for (int i = 0; i < 100 && g.party.state() == PartyState::Rejoining; ++i) {
    g.hear(kFern, tableOf({kFern, kPip}));
    g.run(100);
  }
  TEST_ASSERT_TRUE(g.party.state() == PartyState::Looking);
  g.covered();
  TEST_ASSERT_FALSE(g.box.open());
}

// The goodbye of the last visit is still going out.
void test_a_visit_that_waits_for_the_goodbye_listens() {
  Player p;
  p.host({kFern});
  p.party.leave(p.now);
  p.party.open(p.now, Player::identity(0x900), cardOf(kMe));
  TEST_ASSERT_TRUE(p.party.state() == PartyState::Parting);
  p.expectPage(kNo, T::Listening, kNo, T::KeyBack, kNo, kNo);
  TEST_ASSERT_FALSE(p.party.atLeaf());
  p.run(300);
  p.expectPage(kNo, T::Listening, kNo, T::KeyBack, T::KeySetLeaf, kNo);
  p.party.leave(p.now);
  p.run(300);
  TEST_ASSERT_TRUE(p.party.state() == PartyState::Off);
  p.expectPage(kNo, T::Listening, kNo, T::KeyBack, kNo, kNo);
}

}  // namespace

void run_page_tests() {
  UnitySetTestFile(__FILE__);
  RUN_TEST(test_the_radio_is_not_ready_yet);
  RUN_TEST(test_it_listens_before_it_says_that_nobody_is_there);
  RUN_TEST(test_a_visit_begins_with_listening_and_the_first_leaf);
  RUN_TEST(test_a_guest_nearby_means_a_leaf_is_near);
  RUN_TEST(test_a_leaf_with_room_can_be_joined);
  RUN_TEST(test_a_full_leaf_offers_only_the_next_one);
  RUN_TEST(test_the_player_stays_on_a_leaf_when_the_list_is_sorted_anew);
  RUN_TEST(test_a_leaf_that_is_gone_makes_room_for_the_first_one);
  RUN_TEST(test_the_player_stays_on_one_of_two_hosts_of_a_table);
  RUN_TEST(test_a_board_with_another_version_can_only_be_passed);
  RUN_TEST(test_the_first_leaf_of_the_list_is_shown_first);
  RUN_TEST(test_after_an_empty_list_the_first_leaf_is_shown);
  RUN_TEST(test_join_does_not_change_its_leaf_under_the_finger);
  RUN_TEST(test_next_can_be_pressed_quickly);
  RUN_TEST(test_a_host_waits_for_friends_at_its_leaf);
  RUN_TEST(test_a_lonely_host_is_shown_another_leaf_with_room);
  RUN_TEST(test_a_lonely_host_is_shown_the_first_leaf_of_the_list);
  RUN_TEST(test_a_lonely_host_is_not_shown_a_leaf_that_it_cannot_join);
  RUN_TEST(test_a_lonely_host_keeps_the_leaf_that_it_looks_at);
  RUN_TEST(test_a_host_with_friends_can_start_the_supper);
  RUN_TEST(test_no_supper_and_no_game_before_the_last_one_is_over);
  RUN_TEST(test_a_guest_without_friends_has_nobody_to_play_with);
  RUN_TEST(test_there_is_no_supper_while_the_only_friend_is_in_the_mist);
  RUN_TEST(test_a_guest_is_told_now_and_then_how_to_go_home);
  RUN_TEST(test_a_pet_that_lost_its_seat_is_still_at_the_leaf);
  RUN_TEST(test_a_pet_that_lost_its_seat_next_to_one_friend_is_no_host);
  RUN_TEST(test_leaving_is_asked_only_at_the_leaf);
  RUN_TEST(test_the_question_stays_while_the_pet_knocks_again);
  RUN_TEST(test_the_question_is_about_no_other_leaf);
  RUN_TEST(test_the_question_goes_with_the_leaf);
  RUN_TEST(test_a_visit_that_waits_for_the_goodbye_listens);
}
