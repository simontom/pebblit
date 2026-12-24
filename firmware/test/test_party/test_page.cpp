// Feature 7: what the player reads and may press while looking for a leaf and around it.
#include "../pet_test_helpers.h"
#include "party_bench.h"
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

  PartyLobby lobby{now};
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

void test_a_guest_nearby_means_a_leaf_is_near() {
  Player p;
  p.run(2000);
  p.hear(kPip, seatOf(kPip, SeatWant::Sit, nonceOf(kFern)));
  p.expectPage(kNo, T::LeafNear, T::OneMoment, T::KeyBack, T::KeySetLeaf, kNo);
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
  p.hear(kOlga, goodbye(tableNumber(2, {kOlga})));
  TEST_ASSERT_EQUAL_STRING("FERN", p.page().name);
}

void test_a_board_with_another_version_can_only_be_passed() {
  Player p;
  uint8_t bytes[kFrameMax];
  const size_t len = encode(tableOf({kFern}), bytes, sizeof(bytes));
  bytes[3] = kWireVersion + 1;
  p.party.onFrame(p.now, p.now, Mac(kFern).bytes, -50, bytes, len);
  p.expectPage(kNo, T::OtherTime, T::NeedsVersion, T::KeyBack, kNo, T::KeyNext);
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

void test_a_host_with_friends_can_start_the_supper() {
  Player p;
  p.host({kFern, kPip});
  p.expectPage(T::AtTheLeaf, kNo, kNo, T::KeyWave, T::KeySupper, T::KeyPlay);
  TEST_ASSERT_EQUAL_UINT8(3, p.page().n);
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

}  // namespace

void run_page_tests() {
  UnitySetTestFile(__FILE__);
  RUN_TEST(test_the_radio_is_not_ready_yet);
  RUN_TEST(test_it_listens_before_it_says_that_nobody_is_there);
  RUN_TEST(test_a_guest_nearby_means_a_leaf_is_near);
  RUN_TEST(test_a_leaf_with_room_can_be_joined);
  RUN_TEST(test_a_full_leaf_offers_only_the_next_one);
  RUN_TEST(test_the_player_stays_on_a_leaf_when_the_list_is_sorted_anew);
  RUN_TEST(test_a_leaf_that_is_gone_makes_room_for_the_first_one);
  RUN_TEST(test_a_board_with_another_version_can_only_be_passed);
  RUN_TEST(test_a_host_waits_for_friends_at_its_leaf);
  RUN_TEST(test_a_lonely_host_is_shown_another_leaf_with_room);
  RUN_TEST(test_a_host_with_friends_can_start_the_supper);
  RUN_TEST(test_no_supper_and_no_game_before_the_last_one_is_over);
  RUN_TEST(test_a_guest_without_friends_has_nobody_to_play_with);
  RUN_TEST(test_there_is_no_supper_while_the_only_friend_is_in_the_mist);
  RUN_TEST(test_a_guest_is_told_now_and_then_how_to_go_home);
}
