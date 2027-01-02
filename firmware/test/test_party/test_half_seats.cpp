// Feature 7: a table in two halves, and not enough seats for everybody. Who goes where, when the lists of seats are a
// moment old, and who gets the last seat.
#include "../pet_test_helpers.h"
#include "party_bench.h"
#include "party_suites.h"
#include "party_world.h"

namespace {

using namespace pet;
using namespace bench;

const TableFrame kMyHalf = tableOf({kFern, kMe, kPip}, 0, 5);
const TableFrame kTwo = tableOf({kFern, kMe}, 0, 5);

TableFrame full(uint8_t epoch) { return tableOf({kOlga, 6, 7, 8}, 0, epoch); }
TableFrame oneSeat(uint8_t epoch) { return tableOf({kOlga, 6, 7}, 0, epoch); }

// For `ms` OLGA describes her half five times a second, and PIP speaks to `host`.
void listen(Bench& b, const TableFrame& other, uint32_t ms, uint8_t host = kFern) {
  for (uint32_t t = 0; t < ms; t += 200) {
    b.hear(kOlga, other);
    b.hear(kPip, seatOf(kPip, SeatWant::Sit, nonceOf(host)));
    b.run(200);
  }
}

// --- my host is gone

// She says no goodbye, so I hear of the newer half before it is my turn to take over.
void test_silence_of_the_host_sends_nobody_to_a_half_with_too_few_seats() {
  for (uint8_t epoch : {4, 5, 6}) {
    Bench b;
    b.sitWithFern(kMyHalf);
    for (int i = 0; i < 50; ++i) {
      listen(b, oneSeat(epoch), 200);
      TEST_ASSERT_TRUE(b.party.state() != PartyState::Rejoining);
    }
    TEST_ASSERT_TRUE(b.party.hosting());
    TEST_ASSERT_EQUAL_UINT8(2, b.party.hereCount());
  }
}

// That half still has a seat of mine, but none for PIP.
void test_an_old_seat_of_mine_is_no_reason_to_leave_a_friend() {
  Bench b;
  b.sitWithFern(kMyHalf);
  for (int i = 0; i < 50; ++i) {
    listen(b, tableOf({kOlga, 6, 7, kMe}, 0, 6), 200);
    TEST_ASSERT_TRUE(b.party.hosting() || b.party.hostKey().host == nonceOf(kFern));
  }
  TEST_ASSERT_TRUE(b.party.hosting());
}

void test_who_would_be_alone_goes_to_the_list_whatever_the_epoch() {
  for (uint8_t epoch : {4, 5, 6}) {
    Bench b;
    b.sitWithFern(kTwo);
    b.hear(kOlga, full(epoch));
    b.hear(kFern, goodbye(kTwo));
    for (int i = 0; i < 3; ++i) {
      b.run(200);
      b.hear(kOlga, full(epoch));
    }
    TEST_ASSERT_TRUE(b.party.state() == PartyState::Looking);
  }
}

// The full half comes first in the list, but there is another one.
void test_who_is_alone_goes_to_the_half_with_room() {
  for (uint8_t epoch : {5, 6}) {
    Bench b;
    b.sitWithFern(kTwo);
    b.hear(kOlga, full(epoch));
    b.hear(9, tableOf({9}, 0, 5));
    b.hear(kFern, goodbye(kTwo));
    b.run(110);
    b.hear(kOlga, full(epoch));
    b.run(10);
    TEST_ASSERT_TRUE(b.party.state() == PartyState::Rejoining);
    TEST_ASSERT_EQUAL_HEX32(nonceOf(9), b.party.hostKey().host);
  }
}

// PIP was faster and has the last seat there. He is no friend to stay for: I would keep an empty leaf.
void test_a_friend_that_sits_at_the_other_half_keeps_nobody_here() {
  const TableFrame mine = tableOf({kFern, kPip, kMe}, 0, 5);
  for (uint8_t epoch : {5, 6}) {
    Bench b;
    b.sitWithFern(mine);
    listen(b, oneSeat(epoch), 200);
    b.hear(kFern, goodbye(mine));
    for (int i = 0; i < 15; ++i) {
      listen(b, tableOf({kOlga, 6, 7, kPip}, 0, epoch), 200, kOlga);
      TEST_ASSERT_FALSE(b.party.hosting());
    }
    TEST_ASSERT_TRUE(b.party.state() == PartyState::Looking);
  }
}

// His seat there is an old one, in the mist: he is still here with me.
void test_a_friend_with_an_old_seat_at_the_other_half_is_still_here() {
  TableFrame other = tableOf({kOlga, 6, 7, kPip}, 0, 5);
  other.seats[3].state = SeatState::Away;
  Bench b;
  b.sitWithFern(kMyHalf);
  listen(b, other, 200);
  b.hear(kFern, goodbye(kMyHalf));
  listen(b, other, 1000);
  TEST_ASSERT_TRUE(b.party.hosting());
}

// --- somebody else took the seats while I was on my way

void goOnTheWayToOlga(Bench& b) {
  b.sitWithFern(kMyHalf);
  listen(b, tableOf({kOlga, 6}, 0, 5), 200);
  b.hear(kFern, goodbye(kMyHalf));
  b.run(110);
  TEST_ASSERT_TRUE(b.party.state() == PartyState::Rejoining);
}

void test_who_finds_the_other_half_full_goes_back_to_its_friends() {
  Bench b;
  goOnTheWayToOlga(b);
  b.hear(kOlga, full(5));
  b.run(10);
  TEST_ASSERT_TRUE(b.party.hosting());
  TEST_ASSERT_EQUAL_UINT8(6, b.party.table().epoch);
  TEST_ASSERT_EQUAL_UINT8(2, b.party.hereCount());  // PIP and I
}

void test_who_finds_the_other_half_full_without_friends_reads_it() {
  Bench b;
  goOnTheWayToOlga(b);
  b.hear(kPip, seatOf(kPip, SeatWant::Knock, nonceOf(kOlga)));
  b.hear(kOlga, tableOf({kOlga, 6, 7, kPip}, 0, 5));  // PIP has the last seat
  TEST_ASSERT_TRUE(b.party.state() == PartyState::Looking);
}

void test_who_finds_the_other_half_full_tries_a_third_one() {
  Bench b;
  goOnTheWayToOlga(b);
  b.hear(9, tableOf({9}, 0, 5));
  b.hear(kOlga, full(5));
  TEST_ASSERT_TRUE(b.party.state() == PartyState::Rejoining);
  TEST_ASSERT_EQUAL_HEX32(nonceOf(9), b.party.hostKey().host);
}

// My own host let me go, and my seat is taken. The others still sit there, so nobody comes with me.
void test_who_lost_its_seat_needs_only_one_at_the_other_half() {
  for (bool room : {true, false}) {
    Bench b;
    b.sitWithFern(kMyHalf);
    listen(b, room ? oneSeat(5) : full(5), 200);
    b.hear(kFern, tableOf({kFern, 8, kPip, 9}, 0, 5));
    TEST_ASSERT_TRUE(b.party.state() == (room ? PartyState::Rejoining : PartyState::Looking));
    if (room) TEST_ASSERT_EQUAL_HEX32(nonceOf(kOlga), b.party.hostKey().host);
  }
}

// PIP sits with FERN, and I have no seat: he is no friend that I would leave behind.
void test_who_has_no_seat_keeps_no_leaf_for_the_others() {
  Bench b;
  b.sitWithFern(kMyHalf);
  listen(b, full(5), 400);
  const TableFrame without = tableOf({kFern, kPip}, 0, 5);
  b.hear(kFern, without);
  b.hear(kFern, goodbye(without));
  listen(b, full(5), 2000);  // it is my turn after PIP
  TEST_ASSERT_TRUE(b.party.state() == PartyState::Looking);
}

// Two have taken over at once, and the lower seat keeps the table. The other one is a host and not my guest.
void test_my_host_is_not_one_that_i_take_along() {
  Bench b;
  TableFrame mine = tableOf({kFern, kPip, kMe}, 3, 5);
  b.sitWithFern(mine);
  b.hear(kPip, seatOf(kPip, SeatWant::Sit, nonceOf(kFern)));
  TableFrame claim = tableOf({kOlga, kPip, kMe, 7}, 0, 5);
  b.hear(kOlga, claim);
  TEST_ASSERT_TRUE(b.party.state() == PartyState::Seated);
  TEST_ASSERT_EQUAL_HEX32(nonceOf(kOlga), b.party.hostKey().host);
}

// --- I keep a half

// FERN keeps the other half of my table.
struct MyHalf : Bench {
  explicit MyHalf(std::initializer_list<uint8_t> guests) { host(guests); }
  TableFrame hers(std::initializer_list<uint8_t> boards, int epoch) const {
    TableFrame t = tableOf(boards, 0, uint8_t(party.table().epoch + epoch));
    t.head.table = party.table().head.table;
    return t;
  }
  bool seats(uint8_t board) {
    guest(board, SeatWant::Knock);
    return Seating(party.table()).has(Mac(board).bytes);
  }
};

void test_a_host_with_an_old_seat_there_does_not_leave_its_guest() {
  MyHalf b({kPip});
  for (int i = 0; i < 10; ++i) {
    b.hear(kFern, b.hers({kFern, kMe, kOlga, 9}, 1));
    b.guest(kPip, SeatWant::Sit);
    b.run(200);
    TEST_ASSERT_TRUE(b.party.hosting());
  }
  b.hear(kFern, b.hers({kFern, kMe, kOlga}, 1));  // now there is a seat for PIP
  TEST_ASSERT_TRUE(b.party.state() == PartyState::Seated);
}

// Two and two are about to meet: the free seats are for them and not for a stranger.
void test_a_stranger_does_not_get_the_seats_of_the_other_half() {
  MyHalf b({kPip});
  const TableFrame hers = b.hers({kFern, kOlga}, -1);
  b.hear(kFern, hers);
  TEST_ASSERT_FALSE(b.seats(9));
  b.run(500);
  b.hear(kFern, goodbye(hers));
  TEST_ASSERT_FALSE(b.seats(9));  // FERN and OLGA are on their way
  TEST_ASSERT_TRUE(b.seats(kOlga));
  TEST_ASSERT_FALSE(b.seats(9));
  SeatFrame fern = seatOf(kFern, SeatWant::Knock, kMyNonce, hers.head.table);
  fern.head.from = 0x2FF;  // she has a new one since her goodbye
  b.hear(kFern, fern);
  TEST_ASSERT_TRUE(Seating(b.party.table()).has(Mac(kFern).bytes));
}

void test_a_stranger_gets_a_seat_that_the_other_half_does_not_need() {
  MyHalf b({});
  b.hear(kFern, b.hers({kFern, kOlga}, -1));
  TEST_ASSERT_TRUE(b.seats(9));  // three seats for two
  TEST_ASSERT_FALSE(b.seats(8));

  MyHalf c({kPip});  // they cannot come anyway
  c.hear(kFern, c.hers({kFern, kOlga, 7}, -1));
  TEST_ASSERT_TRUE(c.seats(9));

  MyHalf d({kPip});  // one of them is lost, and needs no seat
  TableFrame hers = d.hers({kFern, kOlga}, -1);
  hers.seats[1].state = SeatState::Away;
  d.hear(kFern, hers);
  TEST_ASSERT_TRUE(d.seats(9));
}

// The other host may hear nothing of me. The stranger knocks for 5 s, and gets its seat before it gives up.
void test_seats_are_not_kept_for_long() {
  MyHalf b({kPip});
  for (uint32_t t = 0; t < 6000; t += 200) {
    b.hear(kFern, b.hers({kFern, kOlga}, -1));
    b.guest(kPip, SeatWant::Sit);
    TEST_ASSERT_EQUAL(t >= 4000, b.seats(9));
    b.run(200);
  }
}

// She comes and goes at the edge of my range. That does not make the stranger wait for ever.
void test_a_half_that_is_hardly_heard_does_not_lock_the_leaf() {
  for (uint32_t gap : {1000, 2400, 2600, 3000, 3900}) {
    MyHalf b({kPip});
    bool seated = false;
    for (uint32_t t = 0; t < 5000 && !seated; t += 100) {
      if (t % gap == 0) b.hear(kFern, b.hers({kFern, kOlga}, -1));
      b.guest(kPip, SeatWant::Sit);
      if (t % 200 == 0) seated = b.seats(9);
      b.run(100);
    }
    TEST_ASSERT_TRUE(seated);
  }
}

// Only who waits uses up the time: FERN was in sight for long before the stranger came, and the next one waits anew.
void test_each_stranger_waits_from_its_first_knock() {
  MyHalf b({kPip});
  const auto hers = [&b](uint32_t ms) {
    for (uint32_t t = 0; t < ms; t += 200) {
      b.hear(kFern, b.hers({kFern, kOlga}, -1));
      b.guest(kPip, SeatWant::Sit);
      b.run(200);
    }
  };
  hers(10000);
  TEST_ASSERT_FALSE(b.seats(9));
  hers(5200);  // it has given up
  TEST_ASSERT_FALSE(b.seats(8));
  b.hear(kFern, goodbye(b.hers({kFern, kOlga}, -1)));
  TEST_ASSERT_FALSE(b.seats(8));  // now they come
}

void test_a_half_that_is_gone_needs_no_seats() {
  MyHalf b({kPip});
  b.hear(kFern, b.hers({kFern, kOlga}, -1));
  b.run(2400);
  TEST_ASSERT_FALSE(b.seats(9));
  b.run(200);
  TEST_ASSERT_TRUE(b.seats(9));
}

// OLGA was my guest until I lost her, and 7 sits at a third half. They belong to this table.
void test_who_sat_at_this_table_is_no_stranger() {
  MyHalf b({kPip, kOlga});
  for (int i = 0; i < 45; ++i) {
    b.guest(kPip, SeatWant::Sit);
    b.run(200);
  }
  TEST_ASSERT_EQUAL_UINT8(2, b.party.hereCount());
  b.hear(6, b.hers({6, 7}, -1));
  b.hear(kFern, b.hers({kFern, 8}, -1));
  TEST_ASSERT_FALSE(b.seats(9));
  TEST_ASSERT_TRUE(b.seats(kOlga));

  MyHalf c({kPip});
  c.hear(6, c.hers({6, 7}, -1));
  c.hear(kFern, c.hers({kFern, 8}, -1));
  TEST_ASSERT_TRUE(c.seats(7));
}

// PIP restarts at that moment. It is his own seat that he asks for.
void test_a_guest_that_restarts_gets_its_seat_although_the_others_come() {
  MyHalf b({kPip});
  b.run(2600);
  b.hear(kFern, b.hers({kFern, kOlga}, -1));
  SeatFrame pip = seatOf(kPip, SeatWant::Knock, kMyNonce, b.party.table().head.table);
  pip.head.from = 0x3FF;
  b.hear(kPip, pip);
  TEST_ASSERT_EQUAL_HEX32(0x3FF, b.at(1).nonce);
  TEST_ASSERT_TRUE(b.at(1).state == SeatState::Here);
}

// I was deaf for some seconds, and so was my clock for them.
void test_a_stall_does_not_use_up_their_time() {
  MyHalf b({kPip});
  b.hear(kFern, b.hers({kFern, kOlga}, -1));
  TEST_ASSERT_FALSE(b.seats(9));
  b.now += 6000;
  b.party.step(b.now);
  TEST_ASSERT_FALSE(b.seats(9));
}

// The time of the stranger does not begin again either.
void test_a_stall_does_not_make_a_stranger_begin_again() {
  MyHalf b({kPip});
  const auto hers = b.hers({kFern, kOlga}, -1);
  b.hear(kFern, hers);
  TEST_ASSERT_FALSE(b.seats(9));
  b.run(2400);
  b.hear(kFern, hers);
  TEST_ASSERT_FALSE(b.seats(9));
  b.now += 6000;
  b.party.step(b.now);
  b.run(1800);
  TEST_ASSERT_TRUE(b.seats(9));
}

void test_a_friend_of_my_old_leaf_is_a_stranger_at_the_new_one() {
  MyHalf b({9, kOlga, 7});
  b.run(8200);  // all lost
  b.party.leave(b.now);
  b.run(300);
  PartyIdentity id = Bench::identity(0x501);
  id.seed = 78;  // or the new leaf gets the same number
  b.party.open(b.now, id, cardOf(kMe));
  b.party.setLeaf(b.now);
  b.run(10);
  const uint32_t table = b.party.table().head.table;
  b.hear(kPip, seatOf(kPip, SeatWant::Knock, 0x501, table));
  b.hear(kOlga, b.hers({kOlga, 7}, -1));
  b.hear(9, seatOf(9, SeatWant::Knock, 0x501, table));
  TEST_ASSERT_EQUAL_UINT8(2, b.party.hereCount());
}

// Nobody waits for the other half of the leaf that I had before.
void test_a_new_leaf_keeps_no_seats_for_an_old_one() {
  MyHalf b({});
  b.hear(kFern, b.hers({kFern, kOlga, 7}, -1));
  TEST_ASSERT_FALSE(b.seats(9));
  b.party.leave(b.now);
  b.run(300);
  b.party.open(b.now, Bench::identity(), cardOf(kMe));
  b.party.setLeaf(b.now);
  b.run(10);
  TEST_ASSERT_TRUE(b.seats(9));
}

// --- five boards

// Two and two meet again, and at that very moment a fifth presses Join. It is the one that finds no seat.
void test_a_fifth_board_parts_nobody_while_the_halves_meet() {
  using namespace world;
  for (uint32_t run = 0; run < kLongRuns; ++run) {
    World& w = atTheLeaf(5, 8000 + run, 0, 4);
    const auto apart = [&w](bool on) {
      for (uint8_t a : {0, 1}) {
        for (uint8_t b : {2, 3}) {
          w.air.cut(a, b, on);
          w.air.cut(b, a, on);
        }
      }
    };
    apart(true);
    w.expectWhole(0b00011, 30000, "no first half");
    w.expectWhole(0b01100, 30000, "no second half");
    w.run(3000);
    apart(false);
    w.run(200 + w.rng.below(1300));
    const uint8_t host = w.hostAmong(w.rng.below(2) == 0 ? 0b00011 : 0b01100);
    w.wish[4] = host == kNobody ? w.hostAmong(0b01111) : host;
    for (const uint32_t end = w.time + 15000; w.time < end;) {
      w.tick();
      for (uint8_t i = 0; i < 4; ++i) TEST_ASSERT_TRUE_MESSAGE(w.party[i].atLeaf(), w.label("lost its friends"));
    }
    w.expectWhole(0b01111, 1000, "the halves did not meet");
  }
}

}  // namespace

void run_half_seat_tests() {
  UnitySetTestFile(__FILE__);
  RUN_TEST(test_silence_of_the_host_sends_nobody_to_a_half_with_too_few_seats);
  RUN_TEST(test_an_old_seat_of_mine_is_no_reason_to_leave_a_friend);
  RUN_TEST(test_who_would_be_alone_goes_to_the_list_whatever_the_epoch);
  RUN_TEST(test_who_is_alone_goes_to_the_half_with_room);
  RUN_TEST(test_a_friend_that_sits_at_the_other_half_keeps_nobody_here);
  RUN_TEST(test_a_friend_with_an_old_seat_at_the_other_half_is_still_here);
  RUN_TEST(test_who_finds_the_other_half_full_goes_back_to_its_friends);
  RUN_TEST(test_who_finds_the_other_half_full_without_friends_reads_it);
  RUN_TEST(test_who_finds_the_other_half_full_tries_a_third_one);
  RUN_TEST(test_who_lost_its_seat_needs_only_one_at_the_other_half);
  RUN_TEST(test_who_has_no_seat_keeps_no_leaf_for_the_others);
  RUN_TEST(test_my_host_is_not_one_that_i_take_along);
  RUN_TEST(test_a_host_with_an_old_seat_there_does_not_leave_its_guest);
  RUN_TEST(test_a_stranger_does_not_get_the_seats_of_the_other_half);
  RUN_TEST(test_a_stranger_gets_a_seat_that_the_other_half_does_not_need);
  RUN_TEST(test_seats_are_not_kept_for_long);
  RUN_TEST(test_a_half_that_is_hardly_heard_does_not_lock_the_leaf);
  RUN_TEST(test_each_stranger_waits_from_its_first_knock);
  RUN_TEST(test_a_half_that_is_gone_needs_no_seats);
  RUN_TEST(test_who_sat_at_this_table_is_no_stranger);
  RUN_TEST(test_a_friend_of_my_old_leaf_is_a_stranger_at_the_new_one);
  RUN_TEST(test_a_stall_does_not_make_a_stranger_begin_again);
  RUN_TEST(test_a_guest_that_restarts_gets_its_seat_although_the_others_come);
  RUN_TEST(test_a_stall_does_not_use_up_their_time);
  RUN_TEST(test_a_new_leaf_keeps_no_seats_for_an_old_one);
  RUN_TEST(test_a_fifth_board_parts_nobody_while_the_halves_meet);
}
