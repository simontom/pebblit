// Feature 7: my table goes on without me, under another host, or under two hosts at once. Exact rules on one board.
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
  loseMySeat(b, tableOf({kFern, kPip, kOlga}, 0, 6));
  b.run(8000 + 2 * 1500 - 10);
  TEST_ASSERT_TRUE(b.party.state() == PartyState::Rejoining);
  TEST_ASSERT_TRUE(b.at(0).state == SeatState::Away);
  b.run(10);
  TEST_ASSERT_TRUE(b.party.hosting());
  b.run(70);
  TEST_ASSERT_EQUAL_UINT32(kTable, b.table.head.table);
  TEST_ASSERT_EQUAL_UINT8(7, b.table.epoch);
  TEST_ASSERT_EQUAL_UINT8(1, b.party.hereCount());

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

// --- I keep the table, and so does somebody else

// The rule of the spec's section "Two hosts of one table", in its order. FERN is the other host.
struct TwoHosts : Bench {
  explicit TwoHosts(std::initializer_list<uint8_t> guests = {}) { host(guests); }

  // Her table, with my table id. `epoch` counts from mine.
  TableFrame hers(std::initializer_list<uint8_t> boards, int epoch = 0, uint8_t hostSeat = 0) const {
    TableFrame t = tableOf(boards, hostSeat, uint8_t(party.table().epoch + epoch));
    t.head.table = party.table().head.table;
    return t;
  }
  void hearTwice(const TableFrame& t) {
    hear(kFern, t);
    run(150);
    hear(kFern, t);
  }
  void expectStays() const { TEST_ASSERT_TRUE(party.hosting()); }
  void expectGoesToHer() {
    TEST_ASSERT_TRUE(party.state() == PartyState::Rejoining);
    run(200);
    TEST_ASSERT_EQUAL_UINT32(nonceOf(kFern), seat.to);
    TEST_ASSERT_TRUE(seat.want == SeatWant::Knock);
  }
};

void test_a_host_that_has_a_seat_at_the_other_table_sits_down() {
  TwoHosts b({kPip});
  b.hear(kFern, b.hers({kFern, kMe}, 1));
  TEST_ASSERT_TRUE(b.party.state() == PartyState::Seated);  // at once, though I hear more guests
  TEST_ASSERT_EQUAL_UINT8(1, b.party.mySeat());

  Bench c;  // the same epoch: the lower seat keeps the table. I am on seat 1.
  const TableFrame t = tableOf({kPip, kMe, kFern}, 0, 5);
  TableFrame hers = tableOf({kFern, 9, kMe}, 2, 6);
  c.hear(kPip, tableOf({kPip}, 0, 5));
  c.party.join(c.now, 0);
  c.hear(kPip, t);
  c.hear(kPip, goodbye(t));
  c.run(100);
  TEST_ASSERT_TRUE(c.party.hosting());
  c.run(3000);
  hers.guestsHeard = 3;
  c.hear(kFern, hers);  // on seat 2
  c.run(150);
  c.hear(kFern, hers);
  TEST_ASSERT_TRUE(c.party.hosting());
  hers = tableOf({kFern, kMe}, 0, 6);
  c.hear(kFern, hers);
  TEST_ASSERT_TRUE(c.party.state() == PartyState::Seated);
}

void test_of_two_hosts_the_one_with_more_guests_stays() {
  TwoHosts b;
  b.hearTwice(b.hers({kFern, kPip}, -1));  // even from an older epoch, or a split table never heals
  b.expectGoesToHer();

  TwoHosts c({kPip, kOlga});
  c.hearTwice(c.hers({kFern, 9}, 1));
  c.expectStays();
}

void test_of_two_hosts_with_equal_guests_the_newer_epoch_stays() {
  TwoHosts b;
  b.hearTwice(b.hers({kFern}, 1));
  b.expectGoesToHer();
  TwoHosts c;
  c.hearTwice(c.hers({kFern}, -1));
  c.expectStays();
}

void test_of_two_equal_hosts_the_lower_nonce_stays() {
  TwoHosts b;
  b.hearTwice(b.hers({kFern}));  // 0x200, and mine is 0x500
  b.expectGoesToHer();
  TwoHosts c;
  TableFrame t = c.hers({kFern});
  t.head.from = t.seats[0].nonce = kMyNonce + 1;
  c.hearTwice(t);
  c.expectStays();
}

void test_a_second_host_counts_when_it_is_heard_twice() {
  TwoHosts b;
  const TableFrame t = b.hers({kFern, kPip}, 1);
  b.hear(kFern, t);
  b.run(140);
  b.hear(kFern, t);  // too soon: perhaps a last word that was on its way
  b.expectStays();
  b.run(3000);
  b.hear(kFern, t);  // too late: that was another time
  b.expectStays();
  b.run(2990);
  b.hear(kFern, t);
  b.expectGoesToHer();
}

void test_a_full_table_draws_no_host_away() {
  TwoHosts b;
  b.hearTwice(b.hers({kFern, kPip, kOlga, 9}, 1));
  b.expectStays();
}

// The guests of a table that I took over need time to follow me: until then I look like the smaller half.
void test_a_new_host_stands_firm_for_a_while() {
  Bench b;
  const TableFrame t = tableOf({kPip, kMe, kOlga}, 0, 5);
  b.hear(kPip, tableOf({kPip, kOlga}, 0, 5));
  b.party.join(b.now, 0);
  b.hear(kPip, t);
  b.hear(kPip, goodbye(t));
  b.run(100);
  TEST_ASSERT_TRUE(b.party.hosting());
  const TableFrame hers = tableOf({kFern, 9}, 0, 5);
  for (int i = 0; i < 12; ++i) {
    b.run(200);
    b.hear(kFern, hers);
    TEST_ASSERT_TRUE(b.party.hosting());
  }
  b.run(100);
  b.hear(kFern, hers);
  TEST_ASSERT_TRUE(b.party.state() == PartyState::Rejoining);
}

// My guests must not wait 8 s for me: they hear a goodbye and follow. That uses my nonce up.
void test_a_host_with_friends_takes_them_along() {
  TwoHosts b({kPip});
  const uint32_t table = b.party.table().head.table;
  const uint32_t before = b.sent;
  b.hearTwice(b.hers({kFern, kOlga, 9}));
  TEST_ASSERT_TRUE(b.party.state() == PartyState::Rejoining);
  b.table = {};
  b.run(130, 1);  // three goodbyes from the table that I kept, even when I get a seat meanwhile
  TEST_ASSERT_TRUE(b.table.goodbye);
  TEST_ASSERT_EQUAL_UINT32(table, b.table.head.table);
  TEST_ASSERT_EQUAL_UINT32(kMyNonce, b.table.head.from);
  TEST_ASSERT_EQUAL_UINT8(0, b.table.hostSeat);
  TEST_ASSERT_EQUAL_STRING("PIP", b.table.seats[1].card.name);
  b.run(100, 1);
  TEST_ASSERT_TRUE(b.seat.want == SeatWant::Knock);
  TEST_ASSERT_EQUAL_UINT32(nonceOf(kFern), b.seat.to);
  TEST_ASSERT_TRUE(b.seat.head.from != kMyNonce);
  TEST_ASSERT_TRUE(b.sent >= before + 4);
}

// She was only out of my sight, and OLGA and 9 are still with her.
void test_i_go_back_to_the_host_i_replaced() {
  Bench b;
  b.sitWithFern(tableOf({kFern, kMe, kOlga, 9}, 0, 1));
  b.run(8000);
  TEST_ASSERT_TRUE(b.party.hosting());
  b.run(3000);
  b.hear(kFern, tableOf({kFern, kOlga, 9}, 0, 1));
  b.run(200);
  b.hear(kFern, tableOf({kFern, kOlga, 9}, 0, 1));
  TEST_ASSERT_TRUE(b.party.state() == PartyState::Rejoining);
  b.run(300);
  TEST_ASSERT_EQUAL_UINT32(nonceOf(kFern), b.seat.to);
}

// I took over because I did not hear FERN for a while. She still has my seat, and all others are taken. With a goodbye
// and a new nonce I would lose it to my own ghost.
void test_a_host_goes_back_to_the_seat_it_still_has() {
  Bench b;
  const TableFrame t = tableOf({kFern, kMe, kPip, kOlga}, 0, 1);
  b.sitWithFern(t);
  b.run(8000);
  TEST_ASSERT_TRUE(b.party.hosting());
  b.run(2600);
  b.hear(kFern, t);
  b.run(200);
  b.hear(kFern, t);
  TEST_ASSERT_TRUE(b.party.state() == PartyState::Seated);
  TEST_ASSERT_EQUAL_UINT8(1, b.party.mySeat());
  b.run(100);
  TEST_ASSERT_TRUE(b.seat.want == SeatWant::Sit);
  TEST_ASSERT_EQUAL_UINT32(kMyNonce, b.seat.head.from);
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
  RUN_TEST(test_a_host_that_has_a_seat_at_the_other_table_sits_down);
  RUN_TEST(test_of_two_hosts_the_one_with_more_guests_stays);
  RUN_TEST(test_of_two_hosts_with_equal_guests_the_newer_epoch_stays);
  RUN_TEST(test_of_two_equal_hosts_the_lower_nonce_stays);
  RUN_TEST(test_a_second_host_counts_when_it_is_heard_twice);
  RUN_TEST(test_a_full_table_draws_no_host_away);
  RUN_TEST(test_a_new_host_stands_firm_for_a_while);
  RUN_TEST(test_a_host_with_friends_takes_them_along);
  RUN_TEST(test_i_go_back_to_the_host_i_replaced);
  RUN_TEST(test_a_host_goes_back_to_the_seat_it_still_has);
}
