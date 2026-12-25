// Feature 7: what a host starts, how long it lasts, and the numbers of suppers and rounds. None is ever used twice.
#include <unity.h>

#include "party_bench.h"
#include "party_suites.h"

namespace {

using namespace bench;

// --- the host starts something

void test_only_a_host_sets_the_phase() {
  Bench b;
  TEST_ASSERT_FALSE(b.party.setPhase(b.now, PartyPhase::Supper, 4000));
  TEST_ASSERT_FALSE(b.party.setCourse(b.now, Course::Bring, 4000));
  TEST_ASSERT_FALSE(b.party.readyToStart(b.now));
  TableFrame t = tableOf({kFern, kMe});
  b.sitWithFern(t);
  TEST_ASSERT_FALSE(b.party.setPhase(b.now, PartyPhase::Supper, 4000));
  TEST_ASSERT_FALSE(b.party.readyToStart(b.now));
  TEST_ASSERT_TRUE(b.party.table().phase == PartyPhase::Gather);
  t.phase = PartyPhase::Supper;
  b.hear(kFern, t);
  TEST_ASSERT_FALSE(b.party.setCourse(b.now, Course::Bring, 4000));
  TEST_ASSERT_FALSE(b.party.setPhase(b.now, PartyPhase::Gather, 0));
  TEST_ASSERT_TRUE(b.party.table().phase == PartyPhase::Supper);
  TEST_ASSERT_TRUE(b.party.table().course == Course::Hello);
}

void test_a_supper_and_its_courses() {
  Bench b;
  b.host({kFern});
  uint32_t end = 0;
  TEST_ASSERT_FALSE(b.party.setCourse(b.now, Course::Bring, 4000));  // no supper yet
  TEST_ASSERT_TRUE(b.party.readyToStart(b.now));
  TEST_ASSERT_TRUE(b.party.setPhase(b.now, PartyPhase::Supper, 4000));
  TEST_ASSERT_TRUE(b.party.deadline(end));
  TEST_ASSERT_EQUAL_UINT32(b.now + 4000, end);
  b.run(70);  // the others hear of it at once
  TEST_ASSERT_TRUE(b.table.phase == PartyPhase::Supper);
  TEST_ASSERT_TRUE(b.table.course == Course::Hello);
  TEST_ASSERT_EQUAL_UINT8(1, b.table.supper);
  TEST_ASSERT_UINT32_WITHIN(1, (end - b.sentAt) / 10, b.table.left10ms);

  TEST_ASSERT_TRUE(b.party.setCourse(b.now, Course::Bring, 12000));
  b.run(70);
  TEST_ASSERT_TRUE(b.table.course == Course::Bring);
  TEST_ASSERT_UINT32_WITHIN(10, 1190, b.table.left10ms);
  b.run(13000);
  TEST_ASSERT_EQUAL_UINT16(0, b.table.left10ms);  // the end is late, not far away

  TEST_ASSERT_TRUE(b.party.setPhase(b.now, PartyPhase::Gather, 60000));  // never has an end
  TEST_ASSERT_FALSE(b.party.deadline(end));
  b.run(70);
  TEST_ASSERT_EQUAL_UINT16(kNoLimit, b.table.left10ms);
  TEST_ASSERT_TRUE(b.party.setPhase(b.now, PartyPhase::Supper, 4000));
  b.run(70);
  TEST_ASSERT_EQUAL_UINT8(2, b.table.supper);
  TEST_ASSERT_TRUE(b.table.course == Course::Hello);
  TEST_ASSERT_TRUE(b.party.setCourse(b.now, Course::Bring, 3600000));  // longer than a frame can say
  b.run(70);
  TEST_ASSERT_EQUAL_UINT16(kNoLimit - 1, b.table.left10ms);
}

// --- after a handover

// I take the table of FERN over, with PIP and OLGA there.
void takeOver(Bench& b, TableFrame t) {
  b.sitWithFern(t);
  b.hear(kFern, goodbye(t));
  b.run(100);
  TEST_ASSERT_TRUE(b.party.hosting());
}

void test_a_new_host_first_hears_everybody_or_waits_a_second() {
  Bench b;
  takeOver(b, tableOf({kFern, kMe, kPip, kOlga}));
  b.guest(kPip, SeatWant::Sit);
  TEST_ASSERT_FALSE(b.party.readyToStart(b.now));
  TEST_ASSERT_FALSE(b.party.setPhase(b.now, PartyPhase::Supper, 4000));
  TEST_ASSERT_FALSE(b.party.setPhase(b.now, PartyPhase::Offer, 15000));
  TEST_ASSERT_TRUE(b.party.table().phase == PartyPhase::Gather);
  TEST_ASSERT_TRUE(b.party.setPhase(b.now, PartyPhase::Results, 8000));  // what already runs goes on
  b.guest(kOlga, SeatWant::Sit);
  TEST_ASSERT_TRUE(b.party.readyToStart(b.now));

  Bench c;
  TableFrame t = tableOf({kFern, kMe, kPip, kOlga});
  t.seats[3].state = SeatState::Away;
  takeOver(c, t);
  c.guest(kPip, SeatWant::Sit);
  TEST_ASSERT_TRUE(c.party.readyToStart(c.now));  // nobody waits for the mist

  Bench d;
  takeOver(d, tableOf({kFern, kMe, kPip}));
  d.run(990);
  TEST_ASSERT_FALSE(d.party.readyToStart(d.now));
  d.run(10);
  TEST_ASSERT_TRUE(d.party.readyToStart(d.now));
}

// The new host missed the last supper and the last round. A friend tells it, or two of them would share a number.
// The board stood still for 3 s, so nobody is confirmed. Nobody waits for that at my own leaf, also not after 25 days.
void test_the_owner_of_a_leaf_never_waits_for_a_guest() {
  Bench b;
  b.now = 0x80000010u;
  b.host({kFern});
  b.now += 3000;
  b.party.step(b.now);
  TEST_ASSERT_TRUE(b.at(1).state == SeatState::Here);
  TEST_ASSERT_TRUE(b.party.readyToStart(b.now));
}

void test_no_number_is_used_twice() {
  Bench b;
  TableFrame t = tableOf({kFern, kMe, kPip});
  t.supper = 254;
  t.round = 254;
  takeOver(b, t);
  SeatFrame s = seatOf(kPip, SeatWant::Sit);
  s.live.supper = 255;
  s.newestRound = 255;
  b.hear(kPip, s);
  TEST_ASSERT_TRUE(b.party.setPhase(b.now, PartyPhase::Supper, 4000));
  TEST_ASSERT_EQUAL_UINT8(1, b.party.table().supper);  // skips 0
  TEST_ASSERT_TRUE(b.party.setPhase(b.now, PartyPhase::Offer, 15000));
  TEST_ASSERT_EQUAL_UINT8(1, b.party.table().round);
  b.hear(kPip, s);  // 255 is older news now
  TEST_ASSERT_TRUE(b.party.setPhase(b.now, PartyPhase::Offer, 15000));
  TEST_ASSERT_EQUAL_UINT8(2, b.party.table().round);
  TEST_ASSERT_TRUE(b.party.setPhase(b.now, PartyPhase::Supper, 4000));
  TEST_ASSERT_EQUAL_UINT8(2, b.party.table().supper);

  Bench c;  // "none yet" is not newer than a number
  t.supper = t.round = 250;
  takeOver(c, t);
  c.guest(kPip, SeatWant::Sit);
  TEST_ASSERT_TRUE(c.party.setPhase(c.now, PartyPhase::Offer, 15000));
  TEST_ASSERT_EQUAL_UINT8(251, c.party.table().round);

  Bench d;  // and every number is newer than "none yet"
  d.host();
  s.to = kMyNonce;
  s.head.table = d.party.table().head.table;
  s.newestRound = 200;
  d.hear(kPip, s);
  TEST_ASSERT_TRUE(d.party.setPhase(d.now, PartyPhase::Offer, 15000));
  TEST_ASSERT_EQUAL_UINT8(201, d.party.table().round);
}

// The newest round that I ever saw at this table, though the present host may be behind.
void test_a_guest_reports_the_newest_round_it_ever_saw() {
  Bench b;
  TableFrame t = tableOf({kFern, kMe, kPip});
  t.round = 6;
  b.sitWithFern(t);
  b.run(70);
  TEST_ASSERT_EQUAL_UINT8(6, b.seat.newestRound);
  b.hear(kFern, goodbye(t));
  TableFrame next = tableOf({kPip, 9, kMe}, 1, 2);
  next.round = 5;
  b.hear(kPip, next);
  b.run(70);
  TEST_ASSERT_EQUAL_UINT32(nonceOf(kPip), b.seat.to);
  TEST_ASSERT_EQUAL_UINT8(6, b.seat.newestRound);
  b.hear(kPip, goodbye(next));
  b.run(100 + 1500);
  TEST_ASSERT_TRUE(b.party.hosting());
  TEST_ASSERT_EQUAL_UINT8(6, b.party.table().round);

  b.party.leave(b.now);  // another table counts for itself
  b.party.open(b.now, Bench::identity(0x777), cardOf(kMe));
  b.run(300);
  t = tableOf({kOlga});
  t.head.table = kTable + 1;
  b.hear(kOlga, t);
  TEST_ASSERT_TRUE(b.party.join(b.now, 0));
  b.run(100);
  TEST_ASSERT_EQUAL_UINT8(0, b.seat.newestRound);
}

// The next supper and the next round both have this number.
void expectNext(Bench& b, uint8_t number) {
  TEST_ASSERT_TRUE(b.party.setPhase(b.now, PartyPhase::Supper, 4000));
  TEST_ASSERT_EQUAL_UINT8(number, b.party.table().supper);
  TEST_ASSERT_TRUE(b.party.setPhase(b.now, PartyPhase::Offer, 15000));
  TEST_ASSERT_EQUAL_UINT8(number, b.party.table().round);
}

void test_a_second_host_of_my_table_may_know_newer_numbers() {
  Bench b;
  b.host();
  TableFrame t = tableOf({kFern});
  t.head.table = b.party.table().head.table;
  t.epoch = uint8_t(b.party.table().epoch - 1);  // I stay
  t.round = 3;
  t.supper = 4;
  b.hear(kFern, t);  // heard once, it is not yet a host
  expectNext(b, 1);
  b.run(200);
  b.hear(kFern, t);
  TEST_ASSERT_TRUE(b.party.setPhase(b.now, PartyPhase::Supper, 4000));
  TEST_ASSERT_EQUAL_UINT8(5, b.party.table().supper);
  TEST_ASSERT_TRUE(b.party.setPhase(b.now, PartyPhase::Offer, 15000));
  TEST_ASSERT_EQUAL_UINT8(4, b.party.table().round);
  t.round = t.supper = 128;
  b.hear(kFern, t);
  b.run(200);
  b.hear(kFern, t);
  TEST_ASSERT_TRUE(b.party.setPhase(b.now, PartyPhase::Supper, 4000));
  TEST_ASSERT_EQUAL_UINT8(6, b.party.table().supper);
}

// One broken frame may not bring the count so far ahead that all the numbers the others know look newer: then nobody
// would eat any more.
void test_a_number_far_ahead_does_not_count() {
  Bench b;
  b.host({kFern});
  expectNext(b, 1);
  SeatFrame s = seatOf(kFern, SeatWant::Sit, kMyNonce, b.party.table().head.table);
  for (uint8_t number : {128, 2 + kNumbersAhead}) {
    s.live.supper = s.newestRound = number;
    b.hear(kFern, s);
  }
  expectNext(b, 2);
  s.live.supper = s.newestRound = 2 + kNumbersAhead;
  b.hear(kFern, s);
  expectNext(b, 3 + kNumbersAhead);
  s.live.supper = s.newestRound = 1;  // and an old one never does
  b.hear(kFern, s);
  expectNext(b, 4 + kNumbersAhead);
}

// My host keeps the count. When I come back after many rounds I learn it from her, and go on with it when she leaves.
void test_my_host_may_be_far_ahead() {
  Bench b;
  TableFrame t = tableOf({kFern, kMe, kPip});
  t.round = t.supper = 2;
  b.sitWithFern(t);
  b.hear(kFern, tableOf({kFern, kPip, 6, 7}));  // full without me
  TEST_ASSERT_TRUE(b.party.state() == PartyState::Looking);
  b.run(300);
  t.round = t.supper = 100;
  t.seats[1] = {};
  b.joinFern(t);
  b.run(100);
  t.seats[1] = recordOf(kMe);
  t.seats[1].nonce = b.seat.head.from;
  b.hear(kFern, t);
  TEST_ASSERT_TRUE(b.party.state() == PartyState::Seated);
  b.run(70);
  TEST_ASSERT_EQUAL_UINT8(100, b.seat.newestRound);
  b.hear(kFern, goodbye(t));
  b.run(1200);
  TEST_ASSERT_TRUE(b.party.hosting());
  expectNext(b, 101);
}

// --- how long it lasts, as a guest sees it

uint32_t endOf(const Bench& b) {
  uint32_t end = 0;
  TEST_ASSERT_TRUE_MESSAGE(b.party.deadline(end), "no deadline");
  return end;
}

// Time left counts from the moment the radio had the frame. A delay on the way can only make the end look later than
// it is, so of one and the same course the earliest end counts.
void test_the_earliest_end_of_a_course_counts() {
  Bench b;
  uint32_t end = 0;
  TableFrame t = tableOf({kFern, kMe, kPip});
  b.sitWithFern(t);
  TEST_ASSERT_FALSE(b.party.deadline(end));
  t.phase = PartyPhase::Supper;
  t.left10ms = 500;
  b.run(100);
  b.hear(kFern, t, b.now - 30);
  const uint32_t first = b.now - 30 + 5000;
  TEST_ASSERT_EQUAL_UINT32(first, endOf(b));
  b.run(100);
  b.hear(kFern, t);  // was 100 ms on the way
  TEST_ASSERT_EQUAL_UINT32(first, endOf(b));
  t.left10ms = 400;
  b.hear(kFern, t);
  TEST_ASSERT_EQUAL_UINT32(b.now + 4000, endOf(b));

  t.left10ms = 1200;  // each of these is something new, and its end may be later
  t.course = Course::Bring;
  b.hear(kFern, t);
  TEST_ASSERT_EQUAL_UINT32(b.now + 12000, endOf(b));
  t.left10ms = 1300;
  ++t.supper;
  b.hear(kFern, t);
  TEST_ASSERT_EQUAL_UINT32(b.now + 13000, endOf(b));
  t.left10ms = 1400;
  ++t.round;
  b.hear(kFern, t);
  TEST_ASSERT_EQUAL_UINT32(b.now + 14000, endOf(b));
  t.left10ms = 1500;
  t.phase = PartyPhase::Offer;
  b.hear(kFern, t);
  TEST_ASSERT_EQUAL_UINT32(b.now + 15000, endOf(b));

  TableFrame next = tableOf({kPip, 9, kMe}, 1, 2);  // and so is a new host
  next.phase = t.phase;
  next.course = t.course;
  next.supper = t.supper;
  next.round = t.round;
  next.left10ms = 1600;
  b.hear(kFern, goodbye(t));
  b.hear(kPip, next);
  TEST_ASSERT_EQUAL_UINT32(b.now + 16000, endOf(b));
  next.phase = PartyPhase::Gather;
  next.left10ms = kNoLimit;
  b.hear(kPip, next);
  TEST_ASSERT_FALSE(b.party.deadline(end));
}

// The numbers belong to a table. My own leaf begins with 1, whatever I saw at another one.
// FERN gave my seat away while I heard nothing, and the table went on without me. Then I sit there again.
void test_the_end_of_an_older_course_does_not_come_back_with_my_seat() {
  Bench b;
  TableFrame t = tableOf({kFern, kMe, kPip});
  t.phase = PartyPhase::Supper;
  t.course = Course::Bring;
  t.left10ms = 300;
  b.sitWithFern(t);
  b.run(100);
  TableFrame without = tableOf({kFern, kPip});
  without.phase = PartyPhase::Supper;
  without.course = Course::Serve;
  without.left10ms = 1800;
  b.hear(kFern, without);
  TEST_ASSERT_TRUE(b.party.state() == PartyState::Rejoining);
  b.run(200);
  t.course = Course::Serve;
  t.left10ms = 1780;
  b.hear(kFern, t);
  TEST_ASSERT_TRUE(b.party.state() == PartyState::Seated);
  TEST_ASSERT_UINT32_WITHIN(200, b.now + 17800, endOf(b));
}

void test_another_table_has_numbers_of_its_own() {
  Bench b;
  TableFrame t = tableOf({kFern, kMe});
  t.round = t.supper = 9;
  b.sitWithFern(t);
  b.hear(kFern, tableOf({kFern, kPip, kOlga, 6}));  // full without me
  TEST_ASSERT_TRUE(b.party.state() == PartyState::Looking);
  b.party.setLeaf(b.now);
  TEST_ASSERT_TRUE(b.party.setPhase(b.now, PartyPhase::Offer, 15000));
  TEST_ASSERT_TRUE(b.party.setPhase(b.now, PartyPhase::Supper, 4000));
  TEST_ASSERT_EQUAL_UINT8(1, b.party.table().round);
  TEST_ASSERT_EQUAL_UINT8(1, b.party.table().supper);
}

// A supper and a round on my own leaf, then a Join that comes to nothing, and I am back. A friend may have seen both.
void test_my_own_leaf_goes_on_counting() {
  Bench b;
  b.host();
  TEST_ASSERT_TRUE(b.party.setPhase(b.now, PartyPhase::Supper, 4000));
  TEST_ASSERT_TRUE(b.party.setPhase(b.now, PartyPhase::Offer, 15000));
  TableFrame t = tableOf({kFern});
  t.round = t.supper = 40;
  b.joinFern(t);
  b.hear(kFern, t);
  b.run(5000);
  TEST_ASSERT_TRUE(b.party.hosting());
  TEST_ASSERT_TRUE(b.party.setPhase(b.now, PartyPhase::Supper, 4000));
  TEST_ASSERT_TRUE(b.party.setPhase(b.now, PartyPhase::Offer, 15000));
  TEST_ASSERT_EQUAL_UINT8(2, b.party.table().supper);
  TEST_ASSERT_EQUAL_UINT8(2, b.party.table().round);
}

// And FERN is not told of the rounds that were played on my leaf: her table never had them.
void test_the_numbers_of_my_leaf_stay_there() {
  Bench b;
  b.host();
  TEST_ASSERT_TRUE(b.party.setPhase(b.now, PartyPhase::Offer, 15000));
  b.party.setPhase(b.now, PartyPhase::Gather, 0);
  b.sitWithFern(tableOf({kFern, kMe}));
  b.run(300);
  TEST_ASSERT_EQUAL_UINT8(0, b.seat.newestRound);
}

}  // namespace

void run_phase_tests() {
  UnitySetTestFile(__FILE__);
  RUN_TEST(test_only_a_host_sets_the_phase);
  RUN_TEST(test_a_supper_and_its_courses);
  RUN_TEST(test_a_new_host_first_hears_everybody_or_waits_a_second);
  RUN_TEST(test_the_owner_of_a_leaf_never_waits_for_a_guest);
  RUN_TEST(test_no_number_is_used_twice);
  RUN_TEST(test_a_guest_reports_the_newest_round_it_ever_saw);
  RUN_TEST(test_a_second_host_of_my_table_may_know_newer_numbers);
  RUN_TEST(test_a_number_far_ahead_does_not_count);
  RUN_TEST(test_my_host_may_be_far_ahead);
  RUN_TEST(test_the_earliest_end_of_a_course_counts);
  RUN_TEST(test_the_end_of_an_older_course_does_not_come_back_with_my_seat);
  RUN_TEST(test_another_table_has_numbers_of_its_own);
  RUN_TEST(test_my_own_leaf_goes_on_counting);
  RUN_TEST(test_the_numbers_of_my_leaf_stay_there);
}
