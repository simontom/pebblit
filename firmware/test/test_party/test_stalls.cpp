// Feature 7: my own loop stood still. Nobody else was silent then, and what still waits in the ring is old.
#include <unity.h>

#include "party_bench.h"
#include "party_suites.h"

namespace {

using namespace bench;

// The loop of the board stops for `ms`.
void stall(Bench& b, uint32_t ms) { b.now += ms; }

void test_after_a_stall_a_host_lets_nobody_go() {
  Bench b;
  b.host({kFern, kPip});
  stall(b, 10000);
  b.run(1000);
  TEST_ASSERT_TRUE(b.at(1).state == SeatState::Here);
  TEST_ASSERT_EQUAL_UINT8(3, b.party.hereCount());
  b.run(7000);
  TEST_ASSERT_EQUAL_UINT8(1, b.party.hereCount());  // now they had their time
}

void test_after_a_stall_a_guest_lets_nobody_go() {
  Bench b;
  b.sitWithFern(tableOf({kFern, kMe, kPip}));
  stall(b, 10000);
  b.run(1000);
  TEST_ASSERT_TRUE(b.party.state() == PartyState::Seated);
  TEST_ASSERT_TRUE(b.at(0).state == SeatState::Here);
  b.run(7100);
  TEST_ASSERT_TRUE(b.party.hosting());
}

void test_after_a_stall_the_leaves_are_still_there() {
  Bench b;
  b.hear(kFern, tableOf({kFern}));
  stall(b, 4000);
  b.run(500);
  TEST_ASSERT_EQUAL_UINT8(1, b.party.leaves().size());
}

void test_short_gaps_are_no_stall() {
  Bench b;
  b.host({kFern});
  b.run(2500, 500);
  TEST_ASSERT_TRUE(b.at(1).state == SeatState::Away);
}

// The ring kept the oldest frames of the stall. They must not take back what the stall rule gave.
void test_old_frames_from_the_ring_let_nobody_fade() {
  Bench b;
  b.host({kFern});
  const uint32_t before = b.now;
  stall(b, 10000);
  SeatFrame s = seatOf(kFern, SeatWant::Sit, kMyNonce, b.party.table().head.table);
  b.hear(kFern, s, before + 200);
  b.run(10);
  TEST_ASSERT_TRUE(b.at(1).state == SeatState::Here);
  // By now she may sit at another host's table: more guests would win against him, but this one is not heard yet.
  TEST_ASSERT_EQUAL_UINT8(0, b.party.confirmedFriends(b.now));
  b.hear(kFern, s);
  TEST_ASSERT_EQUAL_UINT8(1, b.party.confirmedFriends(b.now));

  Bench c;
  const TableFrame t = tableOf({kFern, kMe});
  c.sitWithFern(t);
  const uint32_t start = c.now;
  stall(c, 10000);
  c.hear(kFern, t, start + 200);
  c.run(10);
  TEST_ASSERT_TRUE(c.party.state() == PartyState::Seated);
  TEST_ASSERT_TRUE(c.at(0).state == SeatState::Here);

  Bench d;
  d.hear(kFern, tableOf({kFern}));
  const uint32_t listed = d.now;
  stall(d, 4000);
  d.hear(kFern, tableOf({kFern}), listed + 200);
  d.run(10);
  TEST_ASSERT_EQUAL_UINT8(1, d.party.leaves().size());
}

// The first loop takes the waiting frames before it looks at the clocks. A fresh one among them counts.
void test_a_guest_heard_right_after_the_stall_is_there() {
  Bench b;
  b.host({kFern});
  stall(b, 10000);
  b.guest(kFern, SeatWant::Sit);
  b.run(10);
  TEST_ASSERT_EQUAL_UINT8(1, b.party.confirmedFriends(b.now));
}

void test_a_stall_does_not_end_my_wait_for_an_answer() {
  Bench b;
  b.joinFern(tableOf({kFern}));
  stall(b, 6000);
  b.run(4000);
  TEST_ASSERT_TRUE(b.party.state() == PartyState::Joining);
  b.run(1000);
  TEST_ASSERT_TRUE(b.party.state() == PartyState::Looking);
}

// PIP comes before me when FERN goes.
void test_a_stall_does_not_end_my_place_in_the_line() {
  Bench b;
  const TableFrame t = tableOf({kFern, kPip, kMe});
  b.sitWithFern(t);
  b.hear(kFern, goodbye(t));
  b.run(100);
  stall(b, 3000);
  b.run(1400);
  TEST_ASSERT_FALSE(b.party.hosting());
  b.run(110);
  TEST_ASSERT_TRUE(b.party.hosting());
}

void test_after_a_stall_a_new_nonce_waits_for_the_old_one() {
  Bench b;
  b.host({kPip});
  stall(b, 4000);
  SeatFrame s = seatOf(kPip, SeatWant::Knock, kMyNonce, b.party.table().head.table);
  s.head.from = 0x3FF;
  b.hear(kPip, s);
  TEST_ASSERT_EQUAL_UINT32(nonceOf(kPip), b.at(1).nonce);
  b.run(2500);
  b.hear(kPip, s);
  TEST_ASSERT_EQUAL_UINT32(0x3FF, b.at(1).nonce);
}

void test_after_a_stall_there_is_still_a_leaf_near() {
  Bench b;  // I heard a guest of FERN
  b.hear(kPip, seatOf(kPip, SeatWant::Sit, nonceOf(kFern)));
  stall(b, 4000);
  b.run(1000);
  TEST_ASSERT_TRUE(b.party.leafNear(b.now));
}

}  // namespace

void run_stall_tests() {
  UnitySetTestFile(__FILE__);
  RUN_TEST(test_after_a_stall_a_host_lets_nobody_go);
  RUN_TEST(test_after_a_stall_a_guest_lets_nobody_go);
  RUN_TEST(test_after_a_stall_the_leaves_are_still_there);
  RUN_TEST(test_short_gaps_are_no_stall);
  RUN_TEST(test_old_frames_from_the_ring_let_nobody_fade);
  RUN_TEST(test_a_guest_heard_right_after_the_stall_is_there);
  RUN_TEST(test_a_stall_does_not_end_my_wait_for_an_answer);
  RUN_TEST(test_a_stall_does_not_end_my_place_in_the_line);
  RUN_TEST(test_after_a_stall_a_new_nonce_waits_for_the_old_one);
  RUN_TEST(test_after_a_stall_there_is_still_a_leaf_near);
}
