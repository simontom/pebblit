// Feature 7: finding a leaf and sitting down. Exact rules on one board.
#include <unity.h>

#include <algorithm>

#include "party_bench.h"
#include "party_suites.h"

namespace {

using namespace bench;

// --- a leaf of my own

void test_looking_sends_nothing() {
  Bench b;
  TEST_ASSERT_TRUE(b.party.state() == PartyState::Looking);
  b.run(3000);
  TEST_ASSERT_EQUAL_UINT32(0, b.sent);
  TEST_ASSERT_NULL(b.party.seat(0));
}

void test_a_leaf_of_my_own() {
  Bench b;
  b.party.setLeaf(b.now);
  b.run(10);
  TEST_ASSERT_TRUE(b.party.state() == PartyState::Hosting);
  TEST_ASSERT_TRUE(b.party.hosting());
  TEST_ASSERT_EQUAL_UINT8(0, b.party.mySeat());
  TEST_ASSERT_EQUAL_UINT8(1, b.party.hereCount());
  TEST_ASSERT_EQUAL_STRING("MOSS", b.at(0).card.name);
  TEST_ASSERT_NULL(b.party.seat(1));
  TEST_ASSERT_NULL(b.party.seat(200));

  TEST_ASSERT_TRUE(b.lastKind == FrameKind::Table);  // at once
  TEST_ASSERT_EQUAL_UINT32(kMyNonce, b.table.head.from);
  TEST_ASSERT_TRUE(b.table.head.table != 0);
  TEST_ASSERT_EQUAL_UINT8(4, b.table.seatCount);
  TEST_ASSERT_EQUAL_UINT8(0, b.table.hostSeat);
  TEST_ASSERT_EQUAL_UINT8(0, b.table.guestsHeard);
  TEST_ASSERT_TRUE(b.table.phase == PartyPhase::Gather);
  TEST_ASSERT_EQUAL_UINT16(kNoLimit, b.table.left10ms);
  TEST_ASSERT_FALSE(b.table.goodbye);
}

// Every 200 ms and up to 39 more, and at once after a change, but never closer than 60 ms.
void test_the_beacon_and_the_shortest_gap() {
  Bench b;
  b.party.setLeaf(b.now);
  b.run(1, 1);
  uint32_t before = b.sentAt, shortest = 1000, longest = 0;
  for (int i = 0; i < 100; ++i) {
    const uint32_t count = b.sent;
    while (b.sent == count) b.run(1, 1);
    shortest = std::min(shortest, b.sentAt - before);
    longest = std::max(longest, b.sentAt - before);
    before = b.sentAt;
  }
  TEST_ASSERT_UINT32_WITHIN(4, 200, shortest);
  TEST_ASSERT_UINT32_WITHIN(4, 239, longest);

  const uint16_t seq = b.table.head.seq;
  b.run(100, 1);
  b.party.touch();
  b.run(1, 1);
  TEST_ASSERT_EQUAL_UINT32(b.now, b.sentAt);
  TEST_ASSERT_EQUAL_UINT16(seq + 1, b.table.head.seq);
  b.party.live().setWave(3);
  b.party.touch();
  b.run(59, 1);
  TEST_ASSERT_EQUAL_UINT16(seq + 1, b.table.head.seq);
  b.run(1, 1);
  TEST_ASSERT_EQUAL_UINT16(seq + 2, b.table.head.seq);
  TEST_ASSERT_EQUAL_UINT8(3, b.table.seats[0].live.wave());
}

// --- joining

void test_join_knocks_at_the_host_until_it_gives_me_a_seat() {
  Bench b;
  TEST_ASSERT_FALSE(b.party.join(b.now, 0));  // nothing listed
  b.hear(kFern, tableOf({kFern, kPip}));
  TEST_ASSERT_EQUAL_UINT8(1, b.party.leaves().size());
  TEST_ASSERT_TRUE(b.party.state() == PartyState::Looking);  // a frame alone moves nobody
  TEST_ASSERT_TRUE(b.party.join(b.now, 0));
  TEST_ASSERT_TRUE(b.party.state() == PartyState::Joining);
  b.run(10);
  TEST_ASSERT_TRUE(b.lastKind == FrameKind::Seat);
  TEST_ASSERT_TRUE(b.seat.want == SeatWant::Knock);
  TEST_ASSERT_EQUAL_UINT32(kTable, b.seat.head.table);
  TEST_ASSERT_EQUAL_UINT32(nonceOf(kFern), b.seat.to);
  TEST_ASSERT_EQUAL_UINT32(kMyNonce, b.seat.head.from);
  TEST_ASSERT_EQUAL_UINT8(1, b.seat.epoch);
  TEST_ASSERT_EQUAL_STRING("MOSS", b.seat.card.name);
  TEST_ASSERT_NULL(b.party.seat(0));  // not my table yet
  const uint32_t knocks = b.sent;
  b.hear(kFern, tableOf({kFern, kPip}));  // she has not heard me yet
  TEST_ASSERT_NULL(b.party.seat(0));
  b.run(1000);
  TEST_ASSERT_TRUE(b.party.state() == PartyState::Joining);
  TEST_ASSERT_UINT32_WITHIN(1, knocks + 5, b.sent);

  b.hear(kFern, tableOf({kFern, kPip, kMe}));
  TEST_ASSERT_TRUE(b.party.state() == PartyState::Seated);
  TEST_ASSERT_EQUAL_UINT8(2, b.party.mySeat());
  TEST_ASSERT_EQUAL_UINT8(3, b.party.hereCount());
  TEST_ASSERT_EQUAL_STRING("PIP", b.at(1).card.name);
  b.run(70);
  TEST_ASSERT_TRUE(b.seat.want == SeatWant::Sit);  // at once, so the host knows that I know
}

void test_a_guest_draws_the_newest_table() {
  Bench b;
  b.hear(kFern, tableOf({kFern}));
  b.party.join(b.now, 0);
  b.hear(kFern, tableOf({kFern, kMe}));
  TableFrame t = tableOf({kFern, kMe, kPip});
  t.phase = PartyPhase::Supper;
  t.course = Course::Look;
  t.supper = 4;
  t.seats[2].live.setGlow(6);
  b.hear(kFern, t);
  TEST_ASSERT_EQUAL_UINT8(3, b.party.hereCount());
  TEST_ASSERT_TRUE(b.party.table().phase == PartyPhase::Supper);
  TEST_ASSERT_TRUE(b.party.table().course == Course::Look);
  TEST_ASSERT_EQUAL_UINT8(6, b.at(2).live.glow());
  t.head.table = kTable + 1;  // the same board at another table: not mine
  t.phase = PartyPhase::Gather;
  b.hear(kFern, t);
  TEST_ASSERT_TRUE(b.party.table().phase == PartyPhase::Supper);
}

// --- guests at my leaf

void test_a_knock_gets_the_lowest_free_seat() {
  Bench b;
  b.host();
  b.guest(kFern, SeatWant::Knock);
  TEST_ASSERT_EQUAL_STRING("FERN", b.at(1).card.name);
  b.run(70);
  TEST_ASSERT_TRUE(b.table.seats[1].state == SeatState::Here);
  TEST_ASSERT_EQUAL_UINT32(nonceOf(kFern), b.table.seats[1].nonce);
  TEST_ASSERT_EQUAL_UINT8(1, b.table.guestsHeard);
  b.guest(kPip, SeatWant::Sit);  // I lost sight of him, he does not know it yet
  TEST_ASSERT_EQUAL_STRING("PIP", b.at(2).card.name);
  b.guest(kFern, SeatWant::Sit);  // has her seat already
  TEST_ASSERT_EQUAL_UINT8(3, b.party.hereCount());
}

void test_a_knock_at_somebody_else_is_not_for_me() {
  Bench b;
  b.host();
  b.hear(kFern, seatOf(kFern, SeatWant::Knock, kMyNonce + 1, b.party.table().head.table));
  b.hear(kPip, seatOf(kPip, SeatWant::Knock, kMyNonce, b.party.table().head.table + 1));
  TEST_ASSERT_EQUAL_UINT8(1, b.party.hereCount());
}

void test_a_full_table_ignores_the_fifth() {
  Bench b;
  b.host({kFern, kPip, kOlga});
  TEST_ASSERT_EQUAL_UINT8(4, b.party.hereCount());
  b.guest(9, SeatWant::Knock);
  b.run(300);
  TEST_ASSERT_EQUAL_UINT8(4, b.party.hereCount());
  TEST_ASSERT_EQUAL_STRING("OLGA", b.at(3).card.name);
}

void test_what_a_guest_says_about_itself_reaches_everybody() {
  Bench b;
  b.host({kFern});
  b.run(65);
  SeatFrame s = seatOf(kFern, SeatWant::Sit, kMyNonce, b.party.table().head.table);
  s.card.stage = Stage::Elder;
  s.live.setGlow(7);
  b.hear(kFern, s);
  b.run(10);  // at once
  TEST_ASSERT_TRUE(b.table.seats[1].card.stage == Stage::Elder);
  TEST_ASSERT_EQUAL_UINT8(7, b.table.seats[1].live.glow());

  // She served "seat 1" and "seat 2" before she changed her own. Here seat 1 is herself: everybody would drop my whole
  // table for that one bit.
  s.live.servedMask = 0x06;
  s.live.setGlow(8);
  b.hear(kFern, s);
  b.run(300);
  TEST_ASSERT_EQUAL_UINT8(0x04, b.table.seats[1].live.servedMask);
  TEST_ASSERT_EQUAL_UINT8(8, b.table.seats[1].live.glow());
  s.live.servedMask = 0x10;  // a seat that my table does not have: she means another one
  s.live.setGlow(9);
  b.hear(kFern, s);
  b.run(300);
  TEST_ASSERT_EQUAL_UINT8(8, b.table.seats[1].live.glow());
}

// --- a knock that comes to nothing. Every way out says three Leaves and takes a new nonce, so that a seat given
// meanwhile can neither pull me in nor keep me out.

void test_no_answer_for_five_seconds() {
  Bench b;
  b.joinFern(tableOf({kFern}));
  b.run(4980);
  TEST_ASSERT_TRUE(b.party.state() == PartyState::Joining);
  b.expectNoNews();
  b.run(10);
  TEST_ASSERT_TRUE(b.party.state() == PartyState::Looking);
  b.expect(PartyEventKind::NoAnswer, "FERN");
  b.expectThreeLeaves(kMyNonce);
  const uint32_t sent = b.sent;
  b.run(1000);
  TEST_ASSERT_EQUAL_UINT32(sent, b.sent);

  b.hear(kFern, tableOf({kFern, kMe}));  // the seat came too late
  b.run(300);
  TEST_ASSERT_TRUE(b.party.state() == PartyState::Looking);
  TEST_ASSERT_TRUE(b.party.join(b.now, 0));
  b.run(100);
  TEST_ASSERT_TRUE(b.seat.want == SeatWant::Knock);
  TEST_ASSERT_TRUE(b.seat.head.from != kMyNonce);
}

void test_the_last_seat_went_to_somebody_else() {
  Bench b;
  b.joinFern(tableOf({kFern, kPip, kOlga}));
  b.hear(kFern, tableOf({kFern, kPip, kOlga, 9}));
  TEST_ASSERT_TRUE(b.party.state() == PartyState::Looking);
  b.expect(PartyEventKind::LeafFull, "FERN");
  b.expectThreeLeaves(kMyNonce);
  TEST_ASSERT_FALSE(b.party.join(b.now, 0));  // listed, but full
}

void test_back_while_knocking() {
  Bench b;
  b.joinFern(tableOf({kFern}));
  b.party.cancelJoin(b.now);
  TEST_ASSERT_TRUE(b.party.state() == PartyState::Looking);
  b.expectNoNews();
  b.expectThreeLeaves(kMyNonce);
  b.hear(kFern, tableOf({kFern, kMe}));  // Back raced the seat
  TEST_ASSERT_TRUE(b.party.state() == PartyState::Looking);

  Bench c;  // it came too late: I sit
  c.sitWithFern(tableOf({kFern, kMe}));
  c.party.cancelJoin(c.now);
  c.run(200);
  TEST_ASSERT_TRUE(c.party.state() == PartyState::Seated);
  c.hear(kFern, tableOf({kFern}));  // and when she lets me go I still want to sit there
  c.party.cancelJoin(c.now);
  TEST_ASSERT_TRUE(c.party.state() == PartyState::Rejoining);
  TEST_ASSERT_EQUAL_UINT32(0, c.leaves);
}

void test_the_host_goes_home_before_i_sit() {
  Bench alone;
  alone.joinFern(tableOf({kFern}));
  alone.hear(kFern, goodbye(tableOf({kFern})));
  TEST_ASSERT_TRUE(alone.party.state() == PartyState::Looking);
  alone.expect(PartyEventKind::NoAnswer, "FERN");

  Bench late;  // the seat came with the goodbye, and I am nobody that I could join
  late.joinFern(tableOf({kFern}));
  late.hear(kFern, goodbye(tableOf({kFern, kMe})));
  TEST_ASSERT_TRUE(late.party.state() == PartyState::Looking);
}

void test_the_table_i_knock_at_lives_on_without_its_host() {
  Bench b;
  b.joinFern(tableOf({kFern, kPip}));
  b.run(3000);
  b.hear(kFern, goodbye(tableOf({kFern, kPip})));
  TEST_ASSERT_TRUE(b.party.state() == PartyState::Joining);
  TableFrame next = tableOf({kPip}, 1, 2);
  b.hear(kPip, next);
  b.run(100);
  TEST_ASSERT_TRUE(b.seat.want == SeatWant::Knock);
  TEST_ASSERT_EQUAL_UINT32(nonceOf(kPip), b.seat.to);
  TEST_ASSERT_EQUAL_UINT8(2, b.seat.epoch);
  b.run(4500);  // 5 s again
  TEST_ASSERT_TRUE(b.party.state() == PartyState::Joining);
  next.seats[0] = recordOf(kMe);
  b.hear(kPip, next);
  TEST_ASSERT_TRUE(b.party.state() == PartyState::Seated);
}

void test_one_of_two_hosts_goes_home_while_i_knock() {
  Bench b;  // FERN is still there
  b.joinFern(tableOf({kFern}));
  b.hear(kPip, goodbye(tableOf({kPip}, 1, 2)));
  TEST_ASSERT_TRUE(b.party.state() == PartyState::Joining);

  Bench c;  // the one with the older epoch is left
  const TableFrame t = tableOf({kFern, kPip}, 0, 5);
  c.joinFern(t);
  c.hear(kFern, goodbye(t));
  c.hear(kPip, tableOf({kPip}, 1, 3));
  c.run(100);
  TEST_ASSERT_EQUAL_UINT32(nonceOf(kPip), c.seat.to);
}

// The host I knock at was unplugged. Its table has a new one, so its epoch is higher.
void test_a_knock_follows_the_table_to_its_new_host() {
  Bench b;
  b.joinFern(tableOf({kFern, kPip}, 0, 255));
  b.hear(kPip, tableOf({kPip}, 1, 254));  // older news
  b.run(210);
  TEST_ASSERT_EQUAL_UINT32(nonceOf(kFern), b.seat.to);
  b.hear(kPip, tableOf({kPip}, 1, 0));  // 0 follows 255
  b.run(100);
  TEST_ASSERT_EQUAL_UINT32(nonceOf(kPip), b.seat.to);
}

// --- joining from a leaf of my own

void test_a_failed_join_brings_me_back_to_my_own_leaf() {
  Bench b;
  b.host();
  const TableFrame mine = b.table;
  b.joinFern(tableOf({kFern}));
  TEST_ASSERT_TRUE(b.party.state() == PartyState::Joining);
  TEST_ASSERT_NULL(b.party.seat(0));
  b.run(5000);
  b.expect(PartyEventKind::NoAnswer, "FERN");
  TEST_ASSERT_TRUE(b.party.hosting());
  b.expectThreeLeaves(kMyNonce);
  b.run(100);
  TEST_ASSERT_EQUAL_UINT32(mine.head.table, b.table.head.table);
  TEST_ASSERT_EQUAL_UINT8(mine.epoch + 1, b.table.epoch);  // so that a knock at my old nonce follows me
  TEST_ASSERT_TRUE(b.table.head.from != kMyNonce);
  TEST_ASSERT_EQUAL_UINT8(1, b.party.hereCount());
}

void test_a_host_with_friends_stays() {
  Bench b;
  b.host({kPip});
  b.hear(kFern, tableOf({kFern}));
  TEST_ASSERT_FALSE(b.party.join(b.now, 0));
  b.run(3000);  // PIP is in the mist, and may come back
  b.hear(kFern, tableOf({kFern}));
  TEST_ASSERT_FALSE(b.party.join(b.now, 0));
  TEST_ASSERT_TRUE(b.party.hosting());
}

// Two or more hosts each press Join at the next one: nobody would host any more. After 1 s the one whose nonce is
// lower than those of all who knock at its leaf goes back to it.
void test_the_lowest_nonce_of_a_ring_goes_back_to_its_leaf() {
  Bench b;
  b.host();
  const TableFrame mine = b.table;
  b.joinFern(tableOf({kFern}));
  b.hear(9, seatOf(9, SeatWant::Knock, kMyNonce, mine.head.table));
  b.run(980);
  TEST_ASSERT_TRUE(b.party.state() == PartyState::Joining);
  b.run(10);
  TEST_ASSERT_TRUE(b.party.hosting());
  b.expectNoNews();

  Bench c;  // FERN's nonce is lower than mine: she goes back, not I
  c.host();
  c.joinFern(tableOf({kFern}));
  c.hear(9, seatOf(9, SeatWant::Knock, kMyNonce, c.table.head.table));
  c.hear(kFern, seatOf(kFern, SeatWant::Knock, kMyNonce, c.table.head.table));
  c.run(3000);
  TEST_ASSERT_TRUE(c.party.state() == PartyState::Joining);

  Bench d;  // somebody else wants to join FERN too
  d.host();
  d.joinFern(tableOf({kFern}));
  d.hear(9, seatOf(9, SeatWant::Knock, nonceOf(kFern)));
  d.run(3000);
  TEST_ASSERT_TRUE(d.party.state() == PartyState::Joining);
}

// Who knocked at my leaf during the last Join does not matter in the next one.
void test_the_next_join_is_a_new_ring() {
  Bench b;
  b.host();
  b.joinFern(tableOf({kFern}));
  SeatFrame s = seatOf(9, SeatWant::Knock, kMyNonce, b.table.head.table);
  s.head.from = 0xFFFFFFFF;
  b.hear(9, s);
  b.run(1000);
  TEST_ASSERT_TRUE(b.party.hosting());
  b.joinFern(tableOf({kFern}));
  b.run(3000);
  TEST_ASSERT_TRUE(b.party.state() == PartyState::Joining);
}

void test_a_leaf_set_again_is_the_old_one() {
  Bench b;
  b.host();
  const TableFrame mine = b.table;
  b.joinFern(tableOf({kFern}));
  b.hear(kFern, tableOf({kFern, kMe}));
  b.hear(kFern, tableOf({kFern, kPip, kOlga, 9}));
  TEST_ASSERT_TRUE(b.party.state() == PartyState::Looking);
  b.expectThreeLeaves(kMyNonce);
  b.host();  // a friend who still knocks there finds me
  TEST_ASSERT_EQUAL_UINT32(mine.head.table, b.table.head.table);
  TEST_ASSERT_EQUAL_UINT8(mine.epoch + 1, b.table.epoch);

  b.guest(kPip, SeatWant::Leave);  // and at a table the key does nothing
  b.party.setLeaf(b.now);
  TEST_ASSERT_EQUAL_UINT8(mine.epoch + 1, b.party.table().epoch);
}

// She goes home when my five seconds are nearly over. The table stays, so I may knock at its next host for as long.
void test_a_goodbye_gives_me_time_for_the_next_host() {
  Bench b;
  b.joinFern(tableOf({kFern, kPip}));
  b.run(4900);
  b.hear(kFern, goodbye(tableOf({kFern, kPip})));
  b.run(4900);
  TEST_ASSERT_TRUE(b.party.state() == PartyState::Joining);
  b.hear(kPip, tableOf({kPip}, 1, 2));
  b.run(70);
  TEST_ASSERT_EQUAL_UINT32(nonceOf(kPip), b.seat.to);
  b.run(5000);
  b.expect(PartyEventKind::NoAnswer, "PIP");
}

}  // namespace

void run_session_tests() {
  UnitySetTestFile(__FILE__);
  RUN_TEST(test_looking_sends_nothing);
  RUN_TEST(test_a_leaf_of_my_own);
  RUN_TEST(test_the_beacon_and_the_shortest_gap);
  RUN_TEST(test_join_knocks_at_the_host_until_it_gives_me_a_seat);
  RUN_TEST(test_a_guest_draws_the_newest_table);
  RUN_TEST(test_a_knock_gets_the_lowest_free_seat);
  RUN_TEST(test_a_knock_at_somebody_else_is_not_for_me);
  RUN_TEST(test_a_full_table_ignores_the_fifth);
  RUN_TEST(test_what_a_guest_says_about_itself_reaches_everybody);
  RUN_TEST(test_no_answer_for_five_seconds);
  RUN_TEST(test_the_last_seat_went_to_somebody_else);
  RUN_TEST(test_back_while_knocking);
  RUN_TEST(test_the_host_goes_home_before_i_sit);
  RUN_TEST(test_the_table_i_knock_at_lives_on_without_its_host);
  RUN_TEST(test_one_of_two_hosts_goes_home_while_i_knock);
  RUN_TEST(test_a_knock_follows_the_table_to_its_new_host);
  RUN_TEST(test_a_failed_join_brings_me_back_to_my_own_leaf);
  RUN_TEST(test_a_host_with_friends_stays);
  RUN_TEST(test_the_lowest_nonce_of_a_ring_goes_back_to_its_leaf);
  RUN_TEST(test_the_next_join_is_a_new_ring);
  RUN_TEST(test_a_leaf_set_again_is_the_old_one);
  RUN_TEST(test_a_goodbye_gives_me_time_for_the_next_host);
}
