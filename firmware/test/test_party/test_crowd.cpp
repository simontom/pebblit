// Feature 7: the virtual friends of the console and the leaves that only beacon.
#include "crowd_board.h"
#include "party_suites.h"

namespace {

using namespace pet;
using crowd::Board;
using crowd::fresh;

// --- the friends

void test_they_come_to_my_leaf() {
  for (uint8_t friends = 1; friends <= 3; ++friends) {
    Board& b = fresh(friends);
    b.player.setLeaf(b.now);
    b.untilHere(uint8_t(friends + 1));
    b.run(10000);
    TEST_ASSERT_EQUAL_UINT8(friends + 1, b.player.hereCount());
    bool moss = false;
    for (uint8_t i = 1; i <= friends; ++i) moss = moss || std::strcmp(b.nameAt(i), "MOSS") == 0;
    TEST_ASSERT_TRUE(moss);
    TEST_ASSERT_EQUAL_UINT32(0, b.crowd.dropped());
  }
}

void test_the_first_one_sets_a_leaf_when_i_have_set_none() {
  Board& b = fresh(3);
  const uint32_t took = b.until(9000, [&b] { return b.player.leaves().size() > 0; });
  TEST_ASSERT_TRUE(took >= 3000 && took <= 6500);  // it waits 3 s, then it thinks for 1 to 3 s
  TEST_ASSERT_EQUAL_STRING("MOSS", b.leaf(0).card.name);
  TEST_ASSERT_TRUE(b.player.join(b.now, 0));
  b.untilHere(4);
}

void test_the_console_calls_them_by_number() {
  Board& b = fresh(2);
  TEST_ASSERT_EQUAL_UINT8(2, b.crowd.size());
  TEST_ASSERT_EQUAL_STRING("MOSS", b.crowd.who(1)->card().name);
  TEST_ASSERT_EQUAL_STRING("FERN", b.crowd.who(2)->card().name);
  TEST_ASSERT_NULL(b.crowd.who(0));
  TEST_ASSERT_NULL(b.crowd.who(3));
}

void test_the_loss_is_what_was_asked_for() {
  for (uint8_t loss : {0, 30}) {
    Board& b = fresh(2, loss);
    b.player.setLeaf(b.now);
    b.untilHere(3);
    b.run(60000);
    TEST_ASSERT_UINT32_WITHIN(loss / 3, loss, b.player.lossPercent(1));
    TEST_ASSERT_UINT32_WITHIN(loss / 3, loss, b.player.lossPercent(2));
    TEST_ASSERT_TRUE(b.player.rssi(1) < 0);
  }
}

void test_a_whole_supper_with_three_friends() {
  Board& b = fresh(3, 20);
  b.player.setLeaf(b.now);
  b.untilHere(4);
  TEST_ASSERT_TRUE(b.supper.start(b.now));
  b.until(90000, [&b] { return b.supper.cardUp(); });
  TEST_ASSERT_TRUE(b.supper.takeSettlement());
  TEST_ASSERT_EQUAL_UINT32(0, b.crowd.dropped());
}

// Between two visits nobody steps the crowd, for any length of time.
void test_every_visit_starts_afresh() {
  Board& b = fresh(2);
  b.player.setLeaf(b.now);
  b.untilHere(3);
  b.crowd.who(1)->setSick(true);
  b.player.leave(b.now);
  b.run(300);
  for (uint32_t pause : {0u, 5000u, 3000000000u}) {
    b.now += pause;
    b.visit();
    b.run(2500);
    TEST_ASSERT_EQUAL_UINT8(0, b.player.leaves().size());  // nothing is left of the last visit
    b.player.setLeaf(b.now);
    b.untilHere(3);
    TEST_ASSERT_TRUE(b.crowd.who(1)->card().sick);  // they are still the same friends
    b.player.leave(b.now);
    b.run(300);
  }
}

// Out of range, or sent home: that ends with the visit. What the console has made of a friend does not.
void test_what_stays_for_the_next_visit() {
  Board& b = fresh(2);
  b.crowd.who(1)->setOtherRules(true);
  b.crowd.who(2)->setOldVersion(true);
  b.crowd.who(1)->setSkill(91);
  b.crowd.who(2)->setPlaysAlong(false);
  b.crowd.who(1)->mute(b.now, 600000);
  b.crowd.who(2)->leave(b.now);
  b.player.leave(b.now);
  b.run(300);
  b.visit();
  TEST_ASSERT_TRUE(b.crowd.who(1)->otherRules());
  TEST_ASSERT_TRUE(b.crowd.who(2)->oldVersion());
  TEST_ASSERT_EQUAL_UINT8(91, b.crowd.who(1)->skill());
  TEST_ASSERT_FALSE(b.crowd.who(2)->playsAlong());
  b.crowd.who(2)->setOldVersion(false);
  b.player.setLeaf(b.now);
  b.untilHere(3);
}

// The rules of the games are known to the board alone: the friends get theirs from it.
void test_the_friends_play_by_the_rules_of_the_board() {
  Board& b = fresh(2);
  b.crowd.setGamesRev(9);
  b.player.setGamesRev(9);
  b.player.leave(b.now);
  b.run(300);
  b.visit();
  b.player.setLeaf(b.now);
  b.untilHere(3);
  TEST_ASSERT_EQUAL_UINT8(crowd::kMyGames, b.round.commonGames());
}

// --- the host falls silent

void test_the_host_i_sit_with_falls_silent() {
  Board& b = fresh(3);
  b.sitWithMoss();
  b.run(1000);
  while (b.hears(PartyEventKind::Joined)) {}
  TEST_ASSERT_TRUE(b.crowd.hostGone(b.now, b.player));
  b.run(3000);
  TEST_ASSERT_TRUE(b.hears(PartyEventKind::Mist));
  b.until(20000, [&b] { return b.player.table().hostSeat != 0; });
  b.until(30000, [&b] { return b.player.hereCount() == 4; });  // and later it is back, as a guest
  TEST_ASSERT_FALSE(b.crowd.who(1)->party().hosting());
}

void test_a_second_time_it_is_the_new_host() {
  Board& b = fresh(2);
  b.sitWithMoss();
  TEST_ASSERT_TRUE(b.crowd.hostOf(b.player) == b.crowd.who(1));
  b.crowd.hostGone(b.now, b.player);
  b.until(20000, [&b] { return b.player.table().hostSeat != 0; });
  TEST_ASSERT_TRUE(b.crowd.hostOf(b.player) == b.crowd.who(2));
}

// The guest of a host that I cannot hear any more: a leaf is near.
void test_the_host_of_a_leaf_that_i_only_see_falls_silent() {
  Board& b = fresh(2);
  b.until(20000, [&b] { return b.player.leaves().size() > 0 && b.leaf(0).seating.here() == 2; });
  TEST_ASSERT_TRUE(b.crowd.hostGone(b.now, b.player));
  b.until(4000, [&b] { return b.player.leaves().size() == 0; });
  TEST_ASSERT_TRUE(b.player.leafNear(b.now));
}

void test_nobody_else_keeps_my_leaf() {
  Board& b = fresh(1);
  TEST_ASSERT_FALSE(b.crowd.hostGone(b.now, b.player));  // no leaf yet
  b.player.setLeaf(b.now);
  b.untilHere(2);
  TEST_ASSERT_FALSE(b.crowd.hostGone(b.now, b.player));
}

// --- leaves that only beacon

void test_a_full_leaf() {
  Board& b = fresh(1);
  b.crowd.setLeaves(1, true);
  b.run(1000);
  TEST_ASSERT_EQUAL_UINT8(1, b.player.leaves().size());
  TEST_ASSERT_TRUE(b.leaf(0).full());
  TEST_ASSERT_EQUAL_UINT8(4, b.leaf(0).seating.here());
  TEST_ASSERT_FALSE(b.player.join(b.now, 0));
}

// The decoder that they pass is the one for frames from the radio.
void test_leaves_speak_like_real_ones() {
  Board& b = fresh(1);
  b.crowd.setLeaves(4, false);
  b.run(1000);
  TableFrame t;
  SeatFrame s;
  TEST_ASSERT_TRUE(decode(b.last.data, b.last.len, b.last.mac, t, s) == FrameKind::Table);
  TEST_ASSERT_TRUE(t.head.seq > 1);
  TEST_ASSERT_UINT32_WITHIN(kSendMs, b.now, b.last.rxMs);
  const uint32_t before = b.heard;
  b.run(1000);
  TEST_ASSERT_UINT32_WITHIN(4, 20, b.heard - before);  // four leaves, five times a second
}

void test_two_and_four_leaves() {
  Board& b = fresh(1);
  b.crowd.setLeaves(2, false);
  b.run(1000);
  TEST_ASSERT_EQUAL_UINT8(2, b.player.leaves().size());
  b.crowd.setLeaves(4, false);
  b.run(1000);
  TEST_ASSERT_EQUAL_UINT8(4, b.player.leaves().size());
  for (uint8_t i = 0; i < 4; ++i) {
    TEST_ASSERT_FALSE(b.leaf(i).full());
    for (uint8_t k = 0; k < i; ++k) TEST_ASSERT_TRUE(std::strcmp(b.leaf(i).card.name, b.leaf(k).card.name) != 0);
  }
  b.crowd.setLeaves(2, false);
  b.run(4000);
  TEST_ASSERT_TRUE(b.player.leaves().size() <= 3);  // the other two are gone, MOSS may have set one
  b.player.leave(b.now);
  b.run(300);
  b.visit();
  b.run(2000);
  TEST_ASSERT_EQUAL_UINT8(0, b.player.leaves().size());
}

void test_nobody_answers_on_such_a_leaf() {
  Board& b = fresh(1);
  b.crowd.setLeaves(2, false);
  b.run(500);
  TEST_ASSERT_TRUE(b.player.join(b.now, 0));
  b.run(4900);
  TEST_ASSERT_TRUE(b.player.state() == PartyState::Joining);
  b.run(300);
  TEST_ASSERT_TRUE(b.hears(PartyEventKind::NoAnswer));
}

// They do not hear them: else they would knock there for ever.
void test_the_friends_find_mine_among_many() {
  Board& b = fresh(3);
  b.crowd.setLeaves(4, false);
  b.run(2000);
  b.player.setLeaf(b.now);
  b.untilHere(4);
  Board& c = fresh(3);
  c.crowd.setLeaves(4, false);
  c.until(20000, [&c] {  // the leaf of MOSS finds a place in the list
    for (uint8_t i = 0; i < c.player.leaves().size(); ++i) {
      if (std::strcmp(c.leaf(i).card.name, "MOSS") == 0) return true;
    }
    return false;
  });
}

}  // namespace

void run_crowd_tests() {
  UnitySetTestFile(__FILE__);
  RUN_TEST(test_they_come_to_my_leaf);
  RUN_TEST(test_the_first_one_sets_a_leaf_when_i_have_set_none);
  RUN_TEST(test_the_console_calls_them_by_number);
  RUN_TEST(test_the_loss_is_what_was_asked_for);
  RUN_TEST(test_a_whole_supper_with_three_friends);
  RUN_TEST(test_every_visit_starts_afresh);
  RUN_TEST(test_what_stays_for_the_next_visit);
  RUN_TEST(test_the_friends_play_by_the_rules_of_the_board);
  RUN_TEST(test_the_host_i_sit_with_falls_silent);
  RUN_TEST(test_a_second_time_it_is_the_new_host);
  RUN_TEST(test_the_host_of_a_leaf_that_i_only_see_falls_silent);
  RUN_TEST(test_nobody_else_keeps_my_leaf);
  RUN_TEST(test_a_full_leaf);
  RUN_TEST(test_leaves_speak_like_real_ones);
  RUN_TEST(test_two_and_four_leaves);
  RUN_TEST(test_nobody_answers_on_such_a_leaf);
  RUN_TEST(test_the_friends_find_mine_among_many);
}
