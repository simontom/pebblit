// Feature 7: who ate a supper together with my pet, and for how long. It is read when the supper is settled, and by
// then a friend may have gone home, or I may have.
#include <unity.h>

#include "party_suites.h"
#include "supper_bench.h"

namespace {

using namespace bench;

// How long board `board` ate with me at the supper that was settled last; 0: it did not.
uint32_t sharedWith(const Supper& supper, uint8_t board) {
  for (const Companion& c : supper.settledWith()) {
    if (c.sharedMs != 0 && std::memcmp(c.mac, Mac(board).bytes, sizeof(c.mac)) == 0) return c.sharedMs;
  }
  return 0;
}

int boards(const Supper& supper) {
  int n = 0;
  for (const Companion& c : supper.settledWith()) n += c.sharedMs != 0;
  return n;
}

void leave(Dinner& d) {
  d.party.leave(d.now);
  d.go(10);
  TEST_ASSERT_TRUE(d.supper.takeSettlement());
}

// Me as the host, and a supper that has just begun.
struct Mine : Dinner {
  explicit Mine(std::initializer_list<uint8_t> guests) {
    invite(guests);
    TEST_ASSERT_TRUE(supper.start(now));
  }
};

// FERN has begun a supper for her, PIP and me.
struct Hers : Dinner {
  Hers() {
    visit(supperOf(tableOf({kFern, kMe, kPip}), Course::Bring));
    fern.left10ms = left10(30000);
  }
};

void test_a_host_knows_all_who_ate() {
  Mine d({kFern, kPip});
  d.go(22000);
  TEST_ASSERT_EQUAL_INT(0, boards(d.supper));  // not before it is settled
  leave(d);
  TEST_ASSERT_EQUAL_INT(2, boards(d.supper));
  TEST_ASSERT_UINT32_WITHIN(500, 22000, sharedWith(d.supper, kFern));
  TEST_ASSERT_UINT32_WITHIN(500, 22000, sharedWith(d.supper, kPip));
  TEST_ASSERT_EQUAL_STRING("FERN", d.supper.settledWith().begin()->name);
}

void test_a_guest_knows_them_too() {
  Hers d;
  d.go(22000);
  leave(d);
  TEST_ASSERT_EQUAL_INT(2, boards(d.supper));
  TEST_ASSERT_UINT32_WITHIN(500, 22000, sharedWith(d.supper, kFern));
  TEST_ASSERT_UINT32_WITHIN(500, 22000, sharedWith(d.supper, kPip));
  TEST_ASSERT_EQUAL_UINT32(0, sharedWith(d.supper, kMe));
}

void test_a_friend_that_has_gone_home_still_counts() {
  Mine d({kFern, kPip});
  d.go(17000);
  d.friends[kPip].want = SeatWant::Leave;
  d.hear(kPip, d.friends[kPip]);
  d.go(6000);
  leave(d);
  TEST_ASSERT_UINT32_WITHIN(500, 17000, sharedWith(d.supper, kPip));
  TEST_ASSERT_UINT32_WITHIN(500, 23000, sharedWith(d.supper, kFern));
}

void test_who_only_watches_has_not_eaten_with_me() {
  Mine d({kFern});
  d.go(20000);
  d.watches[kPip] = true;
  d.guest(kPip, SeatWant::Knock);
  d.sit(kPip);
  d.go(6000);
  leave(d);
  TEST_ASSERT_EQUAL_INT(1, boards(d.supper));
}

void test_time_in_the_mist_is_not_shared() {
  Mine d({kFern, kPip});
  d.go(5000);
  d.friends[kPip].want = SeatWant::Knock;  // silent
  d.go(7000);
  d.friends[kPip].want = SeatWant::Sit;
  d.go(10000);
  leave(d);
  TEST_ASSERT_UINT32_WITHIN(700, 17500, sharedWith(d.supper, kPip));
}

// The host goes and I keep the table: with PIP it is still the same supper.
void test_a_change_of_host_does_not_start_it_again() {
  Hers d;
  d.go(10000);
  d.visiting = false;
  d.hear(kFern, goodbye(d.fern));
  d.go(200);
  TEST_ASSERT_TRUE(d.party.hosting());
  d.sit(kPip);
  d.liveOf(kPip) = d.fern.seats[2].live;
  d.go(12000);
  leave(d);
  TEST_ASSERT_UINT32_WITHIN(700, 22000, sharedWith(d.supper, kPip));
  TEST_ASSERT_UINT32_WITHIN(700, 10000, sharedWith(d.supper, kFern));
}

// A board that restarts has a new nonce and perhaps another seat, but it is the same friend.
void test_a_board_that_restarts_is_the_same_friend() {
  Company c;
  SeatRecord pip = recordOf(kPip);
  c.add(pip, 9000);
  pip.nonce = 0x999;
  std::snprintf(pip.card.name, sizeof(pip.card.name), "ROCKY");
  c.add(pip, 8000);
  TEST_ASSERT_EQUAL_UINT32(17000, c.begin()->sharedMs);
  TEST_ASSERT_EQUAL_STRING("ROCKY", c.begin()->name);
  TEST_ASSERT_EQUAL_UINT32(0, (c.begin() + 1)->sharedMs);
}

void test_a_full_list_forgets_the_shortest_visit() {
  Company c;
  const uint32_t ms[] = {4000, 2000, 5000, 3000};
  for (uint8_t i = 0; i < 4; ++i) c.add(recordOf(uint8_t(6 + i)), ms[i]);
  c.add(recordOf(kPip), 100);
  TEST_ASSERT_EQUAL_UINT8(kPip, (c.begin() + 1)->mac[5]);
  TEST_ASSERT_EQUAL_UINT32(100, (c.begin() + 1)->sharedMs);
  c.add(recordOf(kPip), 0);
  c.add(recordOf(6), 1000);
  TEST_ASSERT_EQUAL_UINT32(5000, c.begin()->sharedMs);
}

// The next supper may begin in the very step that settles the last one.
void test_the_next_supper_does_not_hide_who_was_at_the_last() {
  Hers d;
  d.go(22000);
  ++d.fern.supper;
  for (int i : {0, 2}) d.fern.seats[i].live.supper = d.fern.supper;
  d.go(400);
  TEST_ASSERT_TRUE(d.supper.takeSettlement());
  TEST_ASSERT_UINT32_WITHIN(700, 22000, sharedWith(d.supper, kPip));
  d.go(21000);
  leave(d);
  TEST_ASSERT_UINT32_WITHIN(700, 21000, sharedWith(d.supper, kPip));  // counted anew
}

}  // namespace

void run_company_tests() {
  UnitySetTestFile(__FILE__);
  RUN_TEST(test_a_host_knows_all_who_ate);
  RUN_TEST(test_a_guest_knows_them_too);
  RUN_TEST(test_a_friend_that_has_gone_home_still_counts);
  RUN_TEST(test_who_only_watches_has_not_eaten_with_me);
  RUN_TEST(test_time_in_the_mist_is_not_shared);
  RUN_TEST(test_a_change_of_host_does_not_start_it_again);
  RUN_TEST(test_a_board_that_restarts_is_the_same_friend);
  RUN_TEST(test_a_full_list_forgets_the_shortest_visit);
  RUN_TEST(test_the_next_supper_does_not_hide_who_was_at_the_last);
}
