// Feature 7: my table goes on without me, under another host. Exact rules on one board.
#include <unity.h>

#include "party_bench.h"
#include "party_suites.h"

namespace {

using namespace bench;

// I sit at the table of FERN, and she lets me go.
void loseMySeat(Bench& b, const TableFrame& without) {
  TableFrame with = without;
  uint8_t mine = 0;
  while (with.seats[mine].state != SeatState::Empty) ++mine;
  with.seats[mine] = recordOf(kMe);
  b.sitWithFern(with);
  b.hear(kFern, without);
  TEST_ASSERT_TRUE(b.party.state() == PartyState::Rejoining);
}

// --- Rejoining: I had a seat and go back by myself

void test_a_guest_that_was_let_go_knocks_again() {
  Bench b;
  loseMySeat(b, tableOf({kFern, kPip}));
  TEST_ASSERT_EQUAL_UINT8(kNoSeat, b.party.mySeat());
  TEST_ASSERT_EQUAL_STRING("PIP", b.at(1).card.name);  // the others stay in sight
  b.run(70);
  TEST_ASSERT_TRUE(b.seat.want == SeatWant::Knock);
  TEST_ASSERT_EQUAL_UINT32(kTable, b.seat.head.table);
  TEST_ASSERT_EQUAL_UINT32(nonceOf(kFern), b.seat.to);
  TEST_ASSERT_EQUAL_UINT32(kMyNonce, b.seat.head.from);
  b.hear(kFern, tableOf({kFern, kPip, kMe}));
  TEST_ASSERT_TRUE(b.party.state() == PartyState::Seated);
  TEST_ASSERT_EQUAL_UINT8(2, b.party.mySeat());
}

// Somebody else got my seat meanwhile.
void test_a_guest_without_a_seat_at_a_full_table_goes_to_the_list() {
  Bench b;
  loseMySeat(b, tableOf({kFern, kPip}));
  b.hear(kFern, tableOf({kFern, kPip, kOlga, 9}));
  TEST_ASSERT_TRUE(b.party.state() == PartyState::Looking);
  b.expect(PartyEventKind::LeafFull, "FERN");
  TEST_ASSERT_NULL(b.party.seat(0));
  b.expectThreeLeaves(kMyNonce);
}

// She does not hear me: without a way out I would knock for ever.
void test_a_guest_that_the_host_never_hears_goes_to_the_list() {
  Bench b;
  const TableFrame t = tableOf({kFern, kPip});
  loseMySeat(b, t);
  for (int i = 0; i < 7; ++i) {
    b.run(1000);
    b.hear(kFern, t);
  }
  b.run(990);
  TEST_ASSERT_TRUE(b.party.state() == PartyState::Rejoining);
  b.run(10);
  TEST_ASSERT_TRUE(b.party.state() == PartyState::Looking);
  b.expect(PartyEventKind::LostSight, "FERN");
  b.expectThreeLeaves(kMyNonce);
}

// Everybody who still has a seat comes before me: PIP and OLGA have 1.5 s each.
void test_a_guest_without_a_seat_keeps_the_table_when_all_are_gone() {
  Bench b;
  TableFrame t = tableOf({kFern, kPip, kOlga}, 0, 6);
  t.phase = PartyPhase::Supper;
  t.left10ms = 6000;
  t.supper = 3;
  t.round = 9;
  loseMySeat(b, t);
  b.run(8000 + 2 * 1500 - 10);
  TEST_ASSERT_TRUE(b.party.state() == PartyState::Rejoining);
  TEST_ASSERT_TRUE(b.at(0).state == SeatState::Away);
  b.run(10);
  TEST_ASSERT_TRUE(b.party.hosting());
  b.run(70);
  TEST_ASSERT_EQUAL_UINT32(kTable, b.table.head.table);
  TEST_ASSERT_EQUAL_UINT8(7, b.table.epoch);
  TEST_ASSERT_EQUAL_UINT8(1, b.party.hereCount());
  TEST_ASSERT_TRUE(b.table.phase == PartyPhase::Gather);  // a new beginning, but its numbers go on
  uint32_t end = 0;
  TEST_ASSERT_FALSE(b.party.deadline(end));
  TEST_ASSERT_EQUAL_UINT8(3, b.table.supper);
  TEST_ASSERT_EQUAL_UINT8(9, b.table.round);

  Bench c;  // she went home: nobody has to wait 8 s for her
  loseMySeat(c, tableOf({kFern, kPip}));
  c.hear(kFern, goodbye(tableOf({kFern, kPip})));
  c.run(100 + 1500 - 10);
  TEST_ASSERT_TRUE(c.party.state() == PartyState::Rejoining);
  c.run(10);
  TEST_ASSERT_TRUE(c.party.hosting());
}

// --- another board says that it keeps my table

// FERN on seat 0, PIP, OLGA and me. PIP does not hear her any more and takes over: that is his business as long as I
// hear her.
void test_a_new_host_is_followed_when_mine_is_silent() {
  Bench b;
  const TableFrame before = tableOf({kFern, kPip, kOlga, kMe}, 0, 255), after = tableOf({kPip, 9, kOlga, kMe}, 1, 0);
  b.sitWithFern(before);
  b.run(4990);
  b.hear(kPip, after);
  TEST_ASSERT_TRUE(b.party.table().head.from == nonceOf(kFern));
  b.run(10);
  b.hear(kPip, after);
  TEST_ASSERT_TRUE(b.party.state() == PartyState::Seated);
  TEST_ASSERT_TRUE(b.party.table().head.from == nonceOf(kPip));
  b.run(70);
  TEST_ASSERT_EQUAL_UINT32(nonceOf(kPip), b.seat.to);
  TEST_ASSERT_TRUE(b.seat.want == SeatWant::Sit);
  TEST_ASSERT_EQUAL_UINT8(0, b.seat.epoch);

  Bench c;  // after her goodbye at once, but only to a newer epoch
  c.sitWithFern(before);
  c.hear(kFern, goodbye(before));
  c.hear(kPip, tableOf({kPip, 9, kOlga, kMe}, 1, 254));
  TEST_ASSERT_TRUE(c.party.table().head.from == nonceOf(kFern));
  c.hear(kPip, tableOf({kPip, kOlga}, 1, 0));  // he does not list me
  TEST_ASSERT_TRUE(c.party.state() == PartyState::Rejoining);
  c.run(70);
  TEST_ASSERT_EQUAL_UINT32(nonceOf(kPip), c.seat.to);
  TEST_ASSERT_TRUE(c.seat.want == SeatWant::Knock);
}

// Two boards took over at once. All of us go to the lower seat, whoever was heard first.
void test_of_two_new_hosts_the_lower_seat_counts() {
  Bench b;
  b.sitWithFern(tableOf({kFern, kPip, kOlga, kMe}));
  b.hear(kFern, goodbye(tableOf({kFern, kPip, kOlga, kMe})));
  b.hear(kOlga, tableOf({kOlga, 9, kPip, kMe}, 2, 2));
  TEST_ASSERT_EQUAL_UINT32(nonceOf(kOlga), b.party.table().head.from);
  b.hear(kPip, tableOf({kPip, 9, kOlga}, 1, 2));  // does not list me
  TEST_ASSERT_EQUAL_UINT32(nonceOf(kOlga), b.party.table().head.from);
  b.hear(kPip, tableOf({kPip, 9, kOlga, kMe}, 1, 2));
  TEST_ASSERT_EQUAL_UINT32(nonceOf(kPip), b.party.table().head.from);
  TEST_ASSERT_TRUE(b.party.state() == PartyState::Seated);
  b.hear(kOlga, tableOf({kOlga, 9, kPip, kMe}, 2, 2));
  TEST_ASSERT_EQUAL_UINT32(nonceOf(kPip), b.party.table().head.from);
}

// My table has had a second host all the time, with an older epoch. When mine is gone I go there and split nothing.
void test_before_i_take_over_i_look_for_another_host() {
  Bench b;
  const TableFrame t = tableOf({kFern, kMe}, 0, 5), other = tableOf({kPip, kOlga}, 0, 3);
  b.sitWithFern(t);
  b.hear(kPip, other);
  b.hear(kFern, goodbye(t));
  b.run(100);
  TEST_ASSERT_TRUE(b.party.state() == PartyState::Rejoining);
  b.run(70);
  TEST_ASSERT_EQUAL_UINT32(nonceOf(kPip), b.seat.to);
  b.hear(kPip, tableOf({kPip, kOlga, kMe}, 0, 3));
  TEST_ASSERT_TRUE(b.party.state() == PartyState::Seated);

  Bench c;  // and the same without a seat
  loseMySeat(c, tableOf({kFern}));
  c.run(7000);
  c.hear(kPip, tableOf({kPip, kOlga}, 0, 0));
  c.run(1070);
  TEST_ASSERT_TRUE(c.party.state() == PartyState::Rejoining);
  TEST_ASSERT_EQUAL_UINT32(nonceOf(kPip), c.seat.to);
}

// A record with only my address is from my last visit, and one with only my nonce is somebody else. Held means that
// she let me go in the middle of a game.
void test_a_seat_is_mine_with_my_address_and_my_nonce() {
  const TableFrame t = tableOf({kFern, kMe});
  for (int what = 0; what < 3; ++what) {
    Bench b;
    b.sitWithFern(t);
    TableFrame next = t;
    if (what == 0) next.seats[1].nonce = 0x4FF;
    if (what == 1) next.seats[1].mac[5] = 9;
    if (what == 2) next.seats[1].state = SeatState::Held;
    b.hear(kFern, next);
    TEST_ASSERT_TRUE(b.party.state() == PartyState::Rejoining);
    b.hear(kFern, t);
    TEST_ASSERT_TRUE(b.party.state() == PartyState::Seated);
  }
}

// The host of a full table goes home and does not list me. Her own seat is free now, so there is hope.
void test_a_full_table_whose_host_goes_has_a_free_seat() {
  Bench b;
  b.sitWithFern(tableOf({kFern, kMe}));
  b.hear(kFern, goodbye(tableOf({kFern, kPip, kOlga, 9})));
  TEST_ASSERT_TRUE(b.party.state() == PartyState::Rejoining);
  b.hear(kPip, tableOf({kPip, kOlga, 9}, 1, 2));
  b.run(70);
  TEST_ASSERT_EQUAL_UINT32(nonceOf(kPip), b.seat.to);
}

// On my way to another host of my table, and that one is gone as well: I keep the table by myself.
void test_the_host_that_i_go_to_never_answers() {
  Bench b;
  const TableFrame t = tableOf({kFern, kMe}, 0, 5);
  b.sitWithFern(t);
  b.hear(kPip, tableOf({kPip}, 0, 7));
  b.hear(kFern, goodbye(t));
  b.run(100);
  TEST_ASSERT_TRUE(b.party.state() == PartyState::Rejoining);
  b.run(7950);
  TEST_ASSERT_TRUE(b.party.hosting());
  TEST_ASSERT_EQUAL_UINT8(8, b.party.table().epoch);
  TEST_ASSERT_EQUAL_UINT8(1, b.party.hereCount());
}

}  // namespace

void run_handover_tests() {
  UnitySetTestFile(__FILE__);
  RUN_TEST(test_a_guest_that_was_let_go_knocks_again);
  RUN_TEST(test_a_guest_without_a_seat_at_a_full_table_goes_to_the_list);
  RUN_TEST(test_a_guest_that_the_host_never_hears_goes_to_the_list);
  RUN_TEST(test_a_guest_without_a_seat_keeps_the_table_when_all_are_gone);
  RUN_TEST(test_a_new_host_is_followed_when_mine_is_silent);
  RUN_TEST(test_of_two_new_hosts_the_lower_seat_counts);
  RUN_TEST(test_before_i_take_over_i_look_for_another_host);
  RUN_TEST(test_a_seat_is_mine_with_my_address_and_my_nonce);
  RUN_TEST(test_a_full_table_whose_host_goes_has_a_free_seat);
  RUN_TEST(test_the_host_that_i_go_to_never_answers);
}
