// Feature 7: I keep a table, and so does somebody else. Exact rules on one board.
#include <unity.h>

#include "party_bench.h"
#include "party_suites.h"

namespace {

using namespace bench;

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
  c.hearTwice(c.hers({kFern, kPip}, 1));  // with the old seat of PIP there is room for the three of us
  c.expectStays();

  TwoHosts d({kPip});  // the same with a guest of my own, which I take along
  d.hearTwice(d.hers({kFern, kOlga, kPip}, -1));
  d.expectGoesToHer();
  TEST_ASSERT_GREATER_THAN_UINT32(0, d.goodbyes);
}

// A game that runs is not given up for a table where it is over, however new that one is. Its results come next.
void test_of_two_hosts_with_equal_guests_the_one_whose_game_runs_stays() {
  constexpr PartyPhase kRising[] = {PartyPhase::Gather, PartyPhase::Results, PartyPhase::Playing};
  for (int mine = 0; mine < 3; ++mine) {
    for (int other = 0; other < 3; ++other) {
      if (mine == other) continue;
      TwoHosts b;
      TEST_ASSERT_TRUE(b.party.setPhase(b.now, kRising[mine], 60000));
      TableFrame t = b.hers({kFern}, mine > other ? 1 : -1);
      t.phase = kRising[other];
      b.hearTwice(t);
      if (mine > other) b.expectStays();
      else b.expectGoesToHer();
    }
  }
  TwoHosts c;  // more guests still count for more
  TEST_ASSERT_TRUE(c.party.setPhase(c.now, PartyPhase::Playing, 60000));
  c.hearTwice(c.hers({kFern, kPip}));
  c.expectGoesToHer();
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

// Its last word: it may list me, but it is about to go.
void test_the_goodbye_of_a_second_host_moves_me_nowhere() {
  TwoHosts b;
  b.hear(kFern, goodbye(b.hers({kFern, kMe}, 1)));
  b.expectStays();
}

// Nobody would hear my goodbye. So I need no new nonce either, and she still knows me by the old one.
void test_a_host_without_friends_goes_quietly() {
  TwoHosts b;  // alone
  TwoHosts c({kPip});
  c.run(3000);  // PIP is in the mist
  for (TwoHosts* host : {&b, &c}) {
    host->hearTwice(host->hers({kFern, kOlga}));
    host->expectGoesToHer();
    TEST_ASSERT_EQUAL_UINT32(kMyNonce, host->seat.head.from);
    TEST_ASSERT_FALSE(host->table.goodbye);
  }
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
  b.hearTwice(b.hers({kFern, kOlga}, 1));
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

// What I knew as a host is over when I sit at another table: who spoke to me there, and when I took it over.
void test_a_table_that_i_keep_again_starts_afresh() {
  TwoHosts b({kPip});  // on seat 1
  const TableFrame hers = b.hers({kFern, kOlga, kMe}, 1);
  b.hear(kFern, hers);
  b.hear(kFern, goodbye(hers));
  b.run(100 + 1500);
  TEST_ASSERT_TRUE(b.party.hosting());
  TEST_ASSERT_EQUAL_STRING("OLGA", b.at(1).card.name);
  TEST_ASSERT_FALSE(b.party.confirmed(1));  // it was PIP who spoke to me

  Bench c;
  const TableFrame t = tableOf({kFern, kMe, kPip});
  c.sitWithFern(t);
  c.hear(kFern, goodbye(t));
  c.run(100);
  TEST_ASSERT_TRUE(c.party.hosting());
  c.hear(kPip, tableOf({kPip, kMe}, 0, 9));
  c.hear(kPip, tableOf({kPip, 6, 7, 8}, 0, 9));
  c.hear(kPip, goodbye(tableOf({kPip, 6, 7, 8}, 0, 9)));
  TEST_ASSERT_TRUE(c.party.state() == PartyState::Looking);
  c.party.setLeaf(c.now);  // no guest is on its way to this one, so nothing holds me back
  TEST_ASSERT_EQUAL_UINT32(kTable, c.party.table().head.table);
  c.hear(kOlga, tableOf({kOlga, 9}, 0, 2));
  c.run(150);
  c.hear(kOlga, tableOf({kOlga, 9}, 0, 2));
  TEST_ASSERT_TRUE(c.party.state() == PartyState::Rejoining);
}

// I gave the table up, and something ends that very moment. My guests still need all my goodbyes, or they wait 8 s.
void test_nothing_cuts_the_goodbye_to_my_guests() {
  TwoHosts b({kPip});
  b.hearTwice(b.hers({kFern, kOlga}, 1));
  b.party.leave(b.now);
  b.run(500);
  TEST_ASSERT_EQUAL_UINT32(3, b.goodbyes);
  TEST_ASSERT_EQUAL_UINT32(3, b.leaves);
  TEST_ASSERT_TRUE(b.party.state() == PartyState::Off);

  TwoHosts c({kPip});
  TableFrame hers = c.hers({kFern, kOlga}, 1);
  c.hearTwice(hers);
  hers.seats[2] = recordOf(9);
  hers.seats[3] = recordOf(kPip);
  c.hear(kPip, seatOf(kPip, SeatWant::Knock, nonceOf(kFern), hers.head.table));
  c.hear(kFern, hers);  // full, and PIP has the last seat
  TEST_ASSERT_TRUE(c.party.state() == PartyState::Looking);
  c.run(500);
  TEST_ASSERT_EQUAL_UINT32(3, c.goodbyes);
  TEST_ASSERT_EQUAL_UINT32(3, c.leaves);
}

// Once I took the table of my friends over, and lost it again. My next leaf is not theirs, or I would go to them as
// soon as I hear them, and be back on the list.
void test_set_leaf_does_not_split_the_table_of_my_friends() {
  Bench b;
  const TableFrame t = tableOf({kFern, kMe, kPip});
  b.sitWithFern(t);
  b.hear(kFern, goodbye(t));
  b.run(100);
  TEST_ASSERT_TRUE(b.party.hosting());
  b.hear(kPip, tableOf({kPip, kMe}, 0, 9));
  b.hear(kPip, tableOf({kPip, kOlga, 9, 6}, 0, 9));
  TEST_ASSERT_TRUE(b.party.state() == PartyState::Looking);
  b.party.setLeaf(b.now);
  TEST_ASSERT_TRUE(b.party.hosting());
  TEST_ASSERT_TRUE(b.party.table().head.table != kTable);
}

// PIP was lost in the middle of a game at FERN's table, and his points stayed. Then his board restarted and got another
// seat. An old frame of his must not bring the first one back to life: with one board here twice, all others would drop
// my table.
void test_an_old_frame_wakes_no_second_seat() {
  Bench b;
  TableFrame t = tableOf({kFern, kMe, kPip});
  t.seats[2].state = SeatState::Held;
  t.seats[3] = recordOf(kPip);
  t.seats[3].nonce = 0x3FF;
  t.phase = PartyPhase::Playing;
  b.sitWithFern(t);
  b.hear(kFern, goodbye(t));
  b.run(100);
  TEST_ASSERT_TRUE(b.party.hosting());
  b.guest(kPip, SeatWant::Sit);
  b.run(70);  // the bench checks the frame
  TEST_ASSERT_TRUE(b.table.seats[2].state == SeatState::Held);
  TEST_ASSERT_TRUE(b.table.seats[3].state == SeatState::Here);
}

// She lost her link in the middle of a game. The same visit goes on where it was.
void test_a_held_seat_waits_for_its_friend() {
  Bench b;
  TableFrame t = tableOf({kFern, kMe, kPip});
  t.seats[2].state = SeatState::Held;
  t.phase = PartyPhase::Playing;
  b.sitWithFern(t);
  b.hear(kFern, goodbye(t));
  b.run(100);
  b.guest(kPip, SeatWant::Sit);
  TEST_ASSERT_TRUE(b.at(2).state == SeatState::Here);
}

// FERN went just before she would have cleared the table after a round.
void test_no_points_are_held_where_no_round_runs() {
  Bench b;
  TableFrame t = tableOf({kFern, kMe, kPip});
  t.seats[2].state = SeatState::Held;
  b.sitWithFern(t);
  b.hear(kFern, goodbye(t));
  b.run(100);
  TEST_ASSERT_TRUE(b.party.hosting());
  TEST_ASSERT_TRUE(b.at(2).state == SeatState::Empty);
}

}  // namespace

void run_two_host_tests() {
  UnitySetTestFile(__FILE__);
  RUN_TEST(test_a_host_that_has_a_seat_at_the_other_table_sits_down);
  RUN_TEST(test_of_two_hosts_the_one_with_more_guests_stays);
  RUN_TEST(test_of_two_hosts_with_equal_guests_the_one_whose_game_runs_stays);
  RUN_TEST(test_of_two_hosts_with_equal_guests_the_newer_epoch_stays);
  RUN_TEST(test_of_two_equal_hosts_the_lower_nonce_stays);
  RUN_TEST(test_a_second_host_counts_when_it_is_heard_twice);
  RUN_TEST(test_the_goodbye_of_a_second_host_moves_me_nowhere);
  RUN_TEST(test_a_host_without_friends_goes_quietly);
  RUN_TEST(test_a_full_table_draws_no_host_away);
  RUN_TEST(test_a_new_host_stands_firm_for_a_while);
  RUN_TEST(test_a_host_with_friends_takes_them_along);
  RUN_TEST(test_i_go_back_to_the_host_i_replaced);
  RUN_TEST(test_a_host_goes_back_to_the_seat_it_still_has);
  RUN_TEST(test_a_table_that_i_keep_again_starts_afresh);
  RUN_TEST(test_nothing_cuts_the_goodbye_to_my_guests);
  RUN_TEST(test_set_leaf_does_not_split_the_table_of_my_friends);
  RUN_TEST(test_an_old_frame_wakes_no_second_seat);
  RUN_TEST(test_a_held_seat_waits_for_its_friend);
  RUN_TEST(test_no_points_are_held_where_no_round_runs);
}
