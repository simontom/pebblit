// Feature 7: going home, being let go, and who keeps the leaf afterwards.
#include <unity.h>

#include "party_bench.h"
#include "party_suites.h"

namespace {

using namespace bench;

// --- my own goodbye

void test_a_host_says_goodbye_three_times() {
  Bench b;
  b.party.setLeaf(b.now);
  b.run(300);
  const uint32_t before = b.sent, left = b.now;
  b.party.leave(b.now);
  TEST_ASSERT_TRUE(b.party.state() == PartyState::Parting);
  uint32_t last = 0;
  for (int i = 1; i <= 3; ++i) {
    while (b.sent < before + uint32_t(i)) b.run(1, 1);
    TEST_ASSERT_TRUE(b.lastKind == FrameKind::Table);
    TEST_ASSERT_TRUE(b.table.goodbye);
    TEST_ASSERT_EQUAL_UINT32(kMyNonce, b.table.head.from);
    if (i > 1) TEST_ASSERT_EQUAL_UINT32(60, b.sentAt - last);
    last = b.sentAt;
  }
  b.run(left + 249 - b.now, 1);
  TEST_ASSERT_TRUE(b.party.state() == PartyState::Parting);
  b.run(1, 1);
  TEST_ASSERT_TRUE(b.party.state() == PartyState::Off);
  b.run(1000);
  TEST_ASSERT_EQUAL_UINT32(before + 3, b.sent);
}

void test_who_only_looks_leaves_without_a_word() {
  Bench b;
  b.party.leave(b.now);
  TEST_ASSERT_TRUE(b.party.state() == PartyState::Parting);
  b.run(250);
  TEST_ASSERT_TRUE(b.party.state() == PartyState::Off);
  TEST_ASSERT_EQUAL_UINT32(0, b.sent);
  b.hear(kFern, tableOf({kFern}));  // nobody listens any more
  TEST_ASSERT_EQUAL_UINT8(0, b.party.leaves().size());
}

void test_open_during_a_visit_changes_nothing() {
  Bench b;
  b.host({kFern});
  b.party.open(b.now, Bench::identity(0x777), cardOf(kPip));
  b.run(250);
  TEST_ASSERT_EQUAL_UINT32(kMyNonce, b.table.head.from);
  TEST_ASSERT_EQUAL_UINT8(2, b.party.hereCount());
  TEST_ASSERT_EQUAL_STRING("MOSS", b.table.seats[0].card.name);
}

void test_a_new_visit_knows_nothing_of_the_last() {
  Bench b;
  b.hear(kFern, goodbye(tableOf({kFern})));
  b.hear(kPip, tableOf({kPip}));
  b.hear(kOlga, seatOf(kOlga, SeatWant::Sit, nonceOf(kPip)));
  b.party.live().gestures = 5;
  b.host({6});  // which is news
  const uint32_t table = b.party.table().head.table;
  b.party.leave(b.now);
  PartyIdentity me = Bench::identity(0x777);
  me.seed = 78;  // or it would draw the same table again
  b.party.open(b.now, me, cardOf(kMe));
  b.run(250);
  TEST_ASSERT_TRUE(b.party.state() == PartyState::Looking);
  TEST_ASSERT_EQUAL_UINT8(0, b.party.leaves().size());
  TEST_ASSERT_FALSE(b.party.leafNear(b.now));
  TEST_ASSERT_EQUAL_UINT8(0, b.party.live().gestures);
  b.expectNoNews();
  b.hear(kFern, tableOf({kFern}));
  TEST_ASSERT_EQUAL_UINT8(1, b.party.leaves().size());
  b.party.setLeaf(b.now);
  TEST_ASSERT_TRUE(b.party.table().head.table != table);
}

void test_open_during_parting_waits_for_the_goodbyes() {
  Bench b;
  b.party.setLeaf(b.now);
  b.run(300);
  b.party.leave(b.now);
  b.run(20);
  b.party.open(b.now, Bench::identity(0x777), cardOf(kFern));
  TEST_ASSERT_TRUE(b.party.state() == PartyState::Parting);
  b.run(230);
  TEST_ASSERT_TRUE(b.table.goodbye);
  TEST_ASSERT_TRUE(b.party.state() == PartyState::Looking);
  b.party.setLeaf(b.now);
  b.run(20);
  TEST_ASSERT_FALSE(b.table.goodbye);
  TEST_ASSERT_EQUAL_UINT32(0x777, b.table.head.from);
  TEST_ASSERT_EQUAL_STRING("FERN", b.table.seats[0].card.name);
}

void test_leaving_again_forgets_the_waiting_open() {
  Bench b;
  b.party.leave(b.now);
  b.party.open(b.now, Bench::identity(0x777), cardOf(kFern));
  b.party.leave(b.now);
  b.run(300);
  TEST_ASSERT_TRUE(b.party.state() == PartyState::Off);
}

// --- a guest of mine goes, falls silent or starts anew

void test_a_guest_that_leaves_is_no_ghost() {
  Bench b;
  b.host({kFern, kPip});
  b.guest(kFern, SeatWant::Leave);
  b.run(70);
  TEST_ASSERT_NULL(b.party.seat(1));
  TEST_ASSERT_TRUE(b.table.seats[1].state == SeatState::Empty);
  b.guest(kFern, SeatWant::Sit);  // sent before the goodbye and late
  b.run(70);
  TEST_ASSERT_EQUAL_UINT8(2, b.party.hereCount());
  TEST_ASSERT_EQUAL_STRING("PIP", b.at(2).card.name);  // keeps his seat
}

void test_a_silent_guest_fades_and_is_let_go() {
  Bench b;
  b.host({kFern});
  b.guest(kFern, SeatWant::Sit);
  b.run(2490);
  TEST_ASSERT_TRUE(b.at(1).state == SeatState::Here);
  b.run(10);
  TEST_ASSERT_TRUE(b.at(1).state == SeatState::Away);
  TEST_ASSERT_EQUAL_UINT8(1, b.party.hereCount());
  b.run(70);
  TEST_ASSERT_EQUAL_UINT8(0, b.table.guestsHeard);
  TEST_ASSERT_TRUE(b.table.seats[1].state == SeatState::Away);

  b.guest(kFern, SeatWant::Sit);
  TEST_ASSERT_TRUE(b.at(1).state == SeatState::Here);
  b.run(7990);
  TEST_ASSERT_TRUE(b.at(1).state == SeatState::Away);
  b.run(10);
  TEST_ASSERT_NULL(b.party.seat(1));
}

// Its power failed: the same board knocks with a new nonce and must not sit there twice.
void test_a_restarted_guest_sits_down_once() {
  Bench b;
  b.host({kFern, kPip});
  b.run(3000);
  b.guest(kPip, SeatWant::Sit);
  SeatFrame anew = seatOf(kFern, SeatWant::Knock, kMyNonce, b.party.table().head.table);
  anew.head.from = 0x999;
  b.hear(kFern, anew);
  TEST_ASSERT_EQUAL_UINT8(3, b.party.hereCount());
  TEST_ASSERT_EQUAL_UINT32(0x999, b.at(1).nonce);
}

// --- my host goes home or is unplugged

void test_the_first_in_line_takes_the_table_over() {
  Bench b;
  TableFrame t = tableOf({kFern, kMe, kPip}, 0, 255);
  t.phase = PartyPhase::Supper;
  t.course = Course::Serve;
  t.supper = 7;
  t.left10ms = 900;
  b.sitWithFern(t);
  uint32_t end = 0;
  TEST_ASSERT_TRUE(b.party.deadline(end));
  b.hear(kFern, goodbye(t));
  b.run(90);
  TEST_ASSERT_TRUE(b.party.state() == PartyState::Seated);
  b.run(10);
  TEST_ASSERT_TRUE(b.party.hosting());
  b.run(60);
  TEST_ASSERT_TRUE(b.lastKind == FrameKind::Table);
  TEST_ASSERT_EQUAL_UINT32(kTable, b.table.head.table);
  TEST_ASSERT_EQUAL_UINT8(0, b.table.epoch);  // 255 + 1
  TEST_ASSERT_EQUAL_UINT8(1, b.table.hostSeat);
  TEST_ASSERT_TRUE(b.table.seats[0].state == SeatState::Empty);
  TEST_ASSERT_EQUAL_STRING("PIP", b.table.seats[2].card.name);
  TEST_ASSERT_TRUE(b.table.phase == PartyPhase::Supper);  // the supper goes on in the same course
  TEST_ASSERT_TRUE(b.table.course == Course::Serve);
  TEST_ASSERT_EQUAL_UINT8(7, b.table.supper);
  uint32_t endNow = 0;
  TEST_ASSERT_TRUE(b.party.deadline(endNow));
  TEST_ASSERT_EQUAL_UINT32(end, endNow);
  TEST_ASSERT_UINT32_WITHIN(1, (end - b.sentAt) / 10, b.table.left10ms);
}

void test_an_unplugged_host_fades_and_is_replaced_after_8_s() {
  Bench b;
  b.sitWithFern(tableOf({kFern, kMe, kPip}));
  b.run(2490);
  TEST_ASSERT_TRUE(b.at(0).state == SeatState::Here);
  b.run(10);
  TEST_ASSERT_TRUE(b.at(0).state == SeatState::Away);
  TEST_ASSERT_EQUAL_UINT8(2, b.party.hereCount());
  b.run(5490);
  TEST_ASSERT_TRUE(b.party.state() == PartyState::Seated);
  b.run(10);
  TEST_ASSERT_TRUE(b.party.hosting());
  TEST_ASSERT_NULL(b.party.seat(0));
}

// The next in line waits 1.5 s for each pet before it, in the mist or not, but not for one that has left.
void test_the_line_counts_who_may_still_come() {
  TableFrame t = tableOf({kFern, kPip, kOlga, kMe});
  t.seats[1].state = SeatState::Away;
  Bench b;
  b.sitWithFern(t);
  b.hear(kFern, goodbye(t));
  b.run(100 + 2 * 1500 - 10);
  TEST_ASSERT_TRUE(b.party.state() == PartyState::Seated);
  b.run(10);
  TEST_ASSERT_TRUE(b.party.hosting());

  Bench c;
  c.sitWithFern(t);
  c.hear(kPip, seatOf(kPip, SeatWant::Leave, nonceOf(kFern)));
  c.hear(kFern, goodbye(t));
  c.run(100 + 1500 - 10);
  TEST_ASSERT_TRUE(c.party.state() == PartyState::Seated);
  c.run(10);
  TEST_ASSERT_TRUE(c.party.hosting());
  TEST_ASSERT_NULL(c.party.seat(1));
}

// Each guest gets a fresh 8 s, but counts only when it has spoken to the new host.
void test_guests_of_a_new_host_are_unconfirmed() {
  Bench b;
  const TableFrame t = tableOf({kFern, kMe, kPip, kOlga});
  b.sitWithFern(t);
  b.hear(kFern, goodbye(t));
  b.run(170);
  TEST_ASSERT_TRUE(b.party.hosting());
  TEST_ASSERT_EQUAL_UINT8(0, b.table.guestsHeard);
  TEST_ASSERT_EQUAL_UINT8(0, b.party.confirmedFriends(b.now));
  TEST_ASSERT_EQUAL_UINT8(3, b.party.hereCount());
  b.guest(kPip, SeatWant::Sit);
  b.run(300);
  TEST_ASSERT_EQUAL_UINT8(1, b.table.guestsHeard);
  TEST_ASSERT_EQUAL_UINT8(1, b.party.confirmedFriends(b.now));
  b.run(2130);
  TEST_ASSERT_TRUE(b.at(3).state == SeatState::Away);  // OLGA, 2.5 s after the takeover
  TEST_ASSERT_TRUE(b.at(2).state == SeatState::Here);
  b.guest(kPip, SeatWant::Sit);
  b.run(5500);
  TEST_ASSERT_NULL(b.party.seat(3));
}

void test_nothing_is_left_of_the_table_after_i_went() {
  Bench b;
  b.host({kFern});
  b.party.leave(b.now);
  b.run(300);
  TEST_ASSERT_TRUE(b.party.state() == PartyState::Off);
  TEST_ASSERT_NULL(b.party.seat(0));
  TEST_ASSERT_EQUAL_UINT8(0, b.party.hereCount());
  TEST_ASSERT_EQUAL_UINT8(kNoSeat, b.party.mySeat());
}

// The time with friends earns the supper's reward. A guest's friend is the host: him it hears for sure.
void test_a_guest_is_with_friends_while_it_hears_the_host() {
  Bench b;
  b.sitWithFern(tableOf({kFern, kMe, kPip}));
  TEST_ASSERT_EQUAL_UINT8(1, b.party.confirmedFriends(b.now));
  b.run(2490);
  TEST_ASSERT_EQUAL_UINT8(1, b.party.confirmedFriends(b.now));
  b.run(10);
  TEST_ASSERT_EQUAL_UINT8(0, b.party.confirmedFriends(b.now));
  b.hear(kFern, tableOf({kFern, kMe, kPip}));
  TEST_ASSERT_EQUAL_UINT8(1, b.party.confirmedFriends(b.now));
  b.hear(kFern, goodbye(tableOf({kFern, kMe, kPip})));
  TEST_ASSERT_EQUAL_UINT8(0, b.party.confirmedFriends(b.now));
}

void test_the_host_knows_which_guests_have_spoken_to_it() {
  Bench b;
  const TableFrame t = tableOf({kFern, kMe, kPip, kOlga});
  b.sitWithFern(t);
  TEST_ASSERT_FALSE(b.party.confirmed(1));  // no guest can know that, not even of itself
  TEST_ASSERT_FALSE(b.party.confirmed(2));
  b.hear(kFern, goodbye(t));
  b.run(100);
  b.guest(kPip, SeatWant::Sit);
  TEST_ASSERT_TRUE(b.party.confirmed(1));  // myself
  TEST_ASSERT_TRUE(b.party.confirmed(2));
  TEST_ASSERT_FALSE(b.party.confirmed(3));
  TEST_ASSERT_FALSE(b.party.confirmed(0));
  TEST_ASSERT_FALSE(b.party.confirmed(200));
  b.guest(kPip, SeatWant::Leave);
  b.run(10);
  TEST_ASSERT_FALSE(b.party.confirmed(2));
}

// Its goodbye ended the old nonce, so the new one need not wait until that is silent for 2.5 s.
void test_a_host_that_went_home_may_come_back_at_once() {
  Bench b;
  const TableFrame t = tableOf({kFern, kMe});
  b.sitWithFern(t);
  b.hear(kFern, goodbye(t));
  b.run(100);
  TEST_ASSERT_TRUE(b.party.hosting());
  SeatFrame s = seatOf(kFern, SeatWant::Knock);
  s.head.from = 0x2FF;
  b.hear(kFern, s);
  TEST_ASSERT_EQUAL_STRING("FERN", b.at(0).card.name);
}

// Three guests speak 15 times a second. If each of these was news, the host would send as often.
void test_a_guest_that_says_the_same_makes_no_frame() {
  Bench b;
  b.host({kFern});
  b.run(300);
  const uint32_t before = b.sent;
  for (int i = 0; i < 20; ++i) {
    b.guest(kFern, SeatWant::Sit);
    b.run(50);
  }
  TEST_ASSERT_UINT32_WITHIN(1, before + 4, b.sent);
}

// I served two pets as a guest, and one of those seats is mine now. The others would drop my whole table for that.
void test_a_live_of_my_own_that_does_not_fit_stays_here() {
  Bench b;
  b.host({kFern});
  b.party.live().servedMask = 0x03;
  b.party.touch();
  b.run(100);  // the bench checks every frame
  TEST_ASSERT_EQUAL_UINT8(0x02, b.table.seats[0].live.servedMask);
  b.party.live().servedMask = 0x10;  // there is no such seat
  b.party.touch();
  b.run(100);
  TEST_ASSERT_EQUAL_UINT8(0x02, b.table.seats[0].live.servedMask);
}

// Without a word I would sit there for 8 s more, or be given a seat that nobody uses.
void test_a_guest_says_goodbye_three_times() {
  const TableFrame with = tableOf({kFern, kMe}), without = tableOf({kFern});
  for (const PartyState from : {PartyState::Joining, PartyState::Seated, PartyState::Rejoining}) {
    Bench b;
    b.joinFern(without);
    if (from != PartyState::Joining) b.hear(kFern, with);
    if (from == PartyState::Rejoining) b.hear(kFern, without);
    TEST_ASSERT_TRUE(b.party.state() == from);
    b.run(70);
    b.party.leave(b.now);
    b.expectThreeLeaves(kMyNonce);
    TEST_ASSERT_EQUAL_UINT32(kTable, b.leave.head.table);
    TEST_ASSERT_EQUAL_UINT32(nonceOf(kFern), b.leave.to);
    b.run(50);
    TEST_ASSERT_TRUE(b.party.state() == PartyState::Off);
  }
}

// The loop stood still right after the key: the radio must not stop before the goodbyes are out.
void test_a_pause_cuts_no_goodbye() {
  Bench b;
  b.host({kFern});
  b.party.leave(b.now);
  b.now += 400;
  b.run(200);
  TEST_ASSERT_EQUAL_UINT32(3, b.goodbyes);
  TEST_ASSERT_TRUE(b.party.state() == PartyState::Off);
}

// The UI prepares the next visit at once, though the goodbyes of the last one still go out.
void test_what_i_say_after_open_is_kept() {
  Bench b;
  b.host();
  b.party.live().setGlow(4);
  b.party.leave(b.now);
  b.party.open(b.now, Bench::identity(0x777), cardOf(kMe));
  TEST_ASSERT_EQUAL_UINT8(0, b.party.live().glow());
  b.party.live().setFedToday(true);
  b.run(300);
  TEST_ASSERT_TRUE(b.party.state() == PartyState::Looking);
  TEST_ASSERT_TRUE(b.party.live().fedToday());
}

}  // namespace

void run_leaving_tests() {
  UnitySetTestFile(__FILE__);
  RUN_TEST(test_a_host_says_goodbye_three_times);
  RUN_TEST(test_who_only_looks_leaves_without_a_word);
  RUN_TEST(test_open_during_a_visit_changes_nothing);
  RUN_TEST(test_a_new_visit_knows_nothing_of_the_last);
  RUN_TEST(test_open_during_parting_waits_for_the_goodbyes);
  RUN_TEST(test_leaving_again_forgets_the_waiting_open);
  RUN_TEST(test_a_guest_that_leaves_is_no_ghost);
  RUN_TEST(test_a_silent_guest_fades_and_is_let_go);
  RUN_TEST(test_a_restarted_guest_sits_down_once);
  RUN_TEST(test_the_first_in_line_takes_the_table_over);
  RUN_TEST(test_an_unplugged_host_fades_and_is_replaced_after_8_s);
  RUN_TEST(test_the_line_counts_who_may_still_come);
  RUN_TEST(test_guests_of_a_new_host_are_unconfirmed);
  RUN_TEST(test_nothing_is_left_of_the_table_after_i_went);
  RUN_TEST(test_a_guest_is_with_friends_while_it_hears_the_host);
  RUN_TEST(test_the_host_knows_which_guests_have_spoken_to_it);
  RUN_TEST(test_a_host_that_went_home_may_come_back_at_once);
  RUN_TEST(test_a_guest_that_says_the_same_makes_no_frame);
  RUN_TEST(test_a_live_of_my_own_that_does_not_fit_stays_here);
  RUN_TEST(test_a_guest_says_goodbye_three_times);
  RUN_TEST(test_a_pause_cuts_no_goodbye);
  RUN_TEST(test_what_i_say_after_open_is_kept);
}
