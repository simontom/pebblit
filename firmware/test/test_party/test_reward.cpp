// Feature 7: when a supper counts, and what the pet gets for it. Once per supper, and paid once per day of its life.
#include <unity.h>

#include "../pet_test_helpers.h"
#include "party_suites.h"
#include "supper_bench.h"
#include "supper_pay.h"

namespace {

using namespace bench;

struct Counted : Dinner {
  // How often a supper counts while `ms` pass.
  int settled(uint32_t ms) {
    int times = 0;
    for (const uint32_t end = now + ms; now != end;) {
      go(10);
      times += supper.takeSettlement();
    }
    return times;
  }
  void untilItCounts() {
    for (int i = 0; !supper.takeSettlement(); ++i) {
      TEST_ASSERT_TRUE_MESSAGE(i < 100, "it never counts");
      go(10);
    }
  }
  int settledBy(uint32_t leaveAfterMs) {
    const int before = settled(leaveAfterMs);
    TEST_ASSERT_EQUAL_INT(0, before);
    party.leave(now);
    return settled(1000);
  }
};

// FERN is here, and a supper has just begun.
struct Begun : Counted {
  Begun() {
    invite({kFern});
    TEST_ASSERT_TRUE(supper.start(now));
  }
};

// The table of FERN, with a supper that has lasted for `ms`.
struct AtFerns : Counted {
  explicit AtFerns(uint32_t ms) {
    TableFrame t = tableOf({kFern, kMe, kPip});
    t.phase = PartyPhase::Supper;
    t.supper = 1;
    visit(t);
    TEST_ASSERT_EQUAL_INT(0, settled(ms));
  }
  // I went to the list. Now I join this table, where seat 1 is free, and sit down there.
  void comeTo(const TableFrame& t) {
    fern = t;
    fern.seats[1] = {};
    go(4000);
    TEST_ASSERT_TRUE(party.join(now, 0));
    go(100);
    fern.seats[1] = recordOf(kMe);
    fern.seats[1].nonce = seat.head.from;
    go(100);
    TEST_ASSERT_TRUE(party.state() == PartyState::Seated);
  }
};

const TableFrame kFullWithoutMe = tableOf({kFern, kPip, 6, 7});

// --- when it counts

void test_a_supper_counts_once_at_its_card() {
  Begun d;
  int times = 0;
  while (!d.in(Course::Card)) {
    TEST_ASSERT_TRUE_MESSAGE(d.now < 200000, "the supper never ends");
    TEST_ASSERT_EQUAL_INT(0, times);
    times = d.settled(10);
  }
  TEST_ASSERT_EQUAL_INT(1, times);  // at once: the first picture of the card says what the pet got
  TEST_ASSERT_EQUAL_INT(0, d.settled(20000));
  d.party.leave(d.now);
  TEST_ASSERT_EQUAL_INT(0, d.settled(1000));
}

void test_who_leaves_after_20_s_has_earned_it() {
  Begun early, late;
  TEST_ASSERT_EQUAL_INT(0, early.settledBy(19990));
  TEST_ASSERT_EQUAL_INT(1, late.settledBy(20000));
}

// Only time with a friend whose frames I hear. FERN is silent for 7 s: the first 2.5 of them still count.
void test_time_without_a_friend_does_not_count() {
  for (uint32_t ms : {24300u, 24900u}) {
    Begun d;
    d.go(200 - d.now % 200);
    d.settled(5000);
    d.friends[kFern].want = SeatWant::Knock;
    d.settled(7000);
    d.friends[kFern].want = SeatWant::Sit;
    TEST_ASSERT_EQUAL_INT(ms > 24500 ? 1 : 0, d.settledBy(ms - 12000));
  }
  Begun alone;  // she is gone for good after 10 s, and the supper ends without a reward
  alone.settled(10000);
  alone.friends[kFern].want = SeatWant::Knock;
  TEST_ASSERT_EQUAL_INT(0, alone.settled(30000));
  TEST_ASSERT_TRUE(alone.party.table().phase == PartyPhase::Gather);
}

// Afterwards the radio hands over what FERN has said meanwhile, so she is heard in the very first step.
void test_my_own_standstill_does_not_count() {
  Begun d, more;
  for (Begun* it : {&d, &more}) {
    it->settled(9800);
    it->go(390 - it->now % 200);  // the next step is one in which she speaks
    it->now += 6000;
  }
  TEST_ASSERT_EQUAL_INT(0, d.settledBy(9700));
  TEST_ASSERT_EQUAL_INT(1, more.settledBy(10300));
}

void test_a_standstill_at_the_leaf_of_a_friend_does_not_count() {
  AtFerns d(10000);
  d.go(390 - d.now % 200);
  d.now += 15000;
  TEST_ASSERT_EQUAL_INT(0, d.settled(10));
  TEST_ASSERT_TRUE(d.party.confirmedFriends(d.now) > 0);  // she is heard in that very step
  TEST_ASSERT_EQUAL_INT(0, d.settledBy(100));
}

void test_a_lost_host_settles_too() {
  AtFerns d(21000);
  d.visiting = false;
  TEST_ASSERT_EQUAL_INT(0, d.settled(12000));  // I keep the table, and may still find company
  TEST_ASSERT_TRUE(d.party.hosting());
  TEST_ASSERT_EQUAL_INT(1, d.settled(10000));
  TEST_ASSERT_TRUE(d.party.table().phase == PartyPhase::Gather);
}

void test_a_lost_seat_settles_too() {
  AtFerns d(21000);  // somebody else has my seat
  TableFrame other = d.fern;
  d.fern = kFullWithoutMe;
  TEST_ASSERT_EQUAL_INT(1, d.settled(1000));
  TEST_ASSERT_TRUE(d.party.state() == PartyState::Looking);
  other.head.table = kTable + 1;  // the first supper of another table is a new one
  d.comeTo(other);
  TEST_ASSERT_EQUAL_INT(0, d.settled(19000));
  d.fern.course = Course::Card;
  TEST_ASSERT_EQUAL_INT(1, d.settled(2000));
}

// I heard nothing between the two.
void test_the_next_supper_settles_the_last_one() {
  AtFerns d(21000);
  d.fern.supper = 2;
  TEST_ASSERT_EQUAL_INT(1, d.settled(19000));
  TEST_ASSERT_TRUE(d.supper.eating());
  d.fern.course = Course::Card;
  TEST_ASSERT_EQUAL_INT(1, d.settled(5000));
}

void test_a_new_host_that_knows_no_supper_settles_it() {
  AtFerns d(21000);
  d.fern.phase = PartyPhase::Gather;
  d.fern.supper = 0;
  TEST_ASSERT_EQUAL_INT(1, d.settled(1000));
}

// 20 s of one supper earn nothing for the next one.
void test_each_supper_needs_its_own_20_s() {
  AtFerns d(21000);
  d.fern.course = Course::Card;
  TEST_ASSERT_EQUAL_INT(1, d.settled(1000));
  d.fern.supper = 2;
  d.fern.course = Course::Hello;
  d.settled(210);
  TEST_ASSERT_TRUE(d.supper.eating());
  TEST_ASSERT_EQUAL_INT(0, d.settledBy(1000));
}

// After 255 comes 1.
void test_the_numbers_of_suppers_wrap() {
  Counted d;
  TableFrame t = tableOf({kFern, kMe, kPip});
  t.phase = PartyPhase::Supper;
  t.supper = 255;
  d.visit(t);
  TEST_ASSERT_TRUE(d.supper.eating());
  TEST_ASSERT_EQUAL_INT(0, d.settled(21000));
  d.fern.supper = 1;
  TEST_ASSERT_EQUAL_INT(1, d.settled(210));  // the supper before
  TEST_ASSERT_TRUE(d.supper.eating());
  TEST_ASSERT_EQUAL_INT(0, d.settled(21000));
  d.fern.course = Course::Card;
  TEST_ASSERT_EQUAL_INT(1, d.settled(210));
}

// A new host can have an older copy of the table. What counted once never counts again.
void test_the_same_supper_never_counts_twice() {
  AtFerns d(21000);
  d.fern.course = Course::Card;
  TEST_ASSERT_EQUAL_INT(1, d.settled(1000));
  d.fern.phase = PartyPhase::Gather;
  TEST_ASSERT_EQUAL_INT(0, d.settled(1000));
  d.fern.phase = PartyPhase::Supper;
  d.fern.course = Course::Bring;
  TEST_ASSERT_EQUAL_INT(0, d.settled(30000));
  TEST_ASSERT_TRUE(d.supper.eating());
  d.fern.course = Course::Card;
  TEST_ASSERT_EQUAL_INT(0, d.settled(1000));

  TableFrame again = d.fern;  // not even when I go to the list and join again
  again.course = Course::Look;
  d.fern = kFullWithoutMe;
  TEST_ASSERT_EQUAL_INT(0, d.settled(1000));
  d.comeTo(again);
  TEST_ASSERT_EQUAL_INT(0, d.settled(30000));
  TEST_ASSERT_TRUE(d.supper.eating());
  d.fern.supper = 2;
  d.fern.course = Course::Hello;
  TEST_ASSERT_EQUAL_INT(0, d.settled(21000));
  d.fern.course = Course::Card;
  TEST_ASSERT_EQUAL_INT(1, d.settled(1000));
}

// --- the card

void expectLine(const Supper& supper, CardLine line, bool fedBefore, const SupperGain& gain) {
  TEST_ASSERT_EQUAL_INT(int(line), int(supper.cardLine(fedBefore, gain)));
}

void test_the_card_says_what_the_pet_got() {
  AtFerns d(21000);
  TEST_ASSERT_FALSE(d.supper.cardUp());
  d.fern.course = Course::Card;
  d.settled(1000);
  TEST_ASSERT_TRUE(d.supper.cardUp());
  expectLine(d.supper, CardLine::Gain, false, {8, 3});
  expectLine(d.supper, CardLine::Gain, false, {0, 1});
  expectLine(d.supper, CardLine::Gain, false, {1, 0});
  expectLine(d.supper, CardLine::LovelyEvening, false, {0, 0});
  expectLine(d.supper, CardLine::HappyAgain, true, {0, 0});
  d.fern.phase = PartyPhase::Gather;
  d.settled(210);
  TEST_ASSERT_FALSE(d.supper.cardUp());

  Dinner late;
  TableFrame t = d.fern;
  t.phase = PartyPhase::Supper;
  t.course = Course::Finale;
  late.visit(t);
  TEST_ASSERT_FALSE(late.supper.cardUp());
  late.fernSays(Course::Card, 6000);
  TEST_ASSERT_TRUE(late.supper.cardUp());
  expectLine(late.supper, CardLine::NextIsYours, false, {0, 0});
  expectLine(late.supper, CardLine::NextIsYours, true, {0, 0});
}

void test_a_board_that_missed_the_card_shows_it_for_6_s() {
  AtFerns d(21000);
  d.fern.phase = PartyPhase::Gather;
  d.untilItCounts();
  TEST_ASSERT_TRUE(d.supper.cardUp());
  expectLine(d.supper, CardLine::Gain, false, {8, 3});
  d.go(5990);
  TEST_ASSERT_TRUE(d.supper.cardUp());
  d.go(10);
  TEST_ASSERT_FALSE(d.supper.cardUp());
}

void test_the_next_supper_goes_before_a_missed_card() {
  AtFerns d(21000);
  d.fern.supper = 2;
  d.untilItCounts();
  TEST_ASSERT_FALSE(d.supper.cardUp());
}

// It belongs to those who ate with me.
void test_a_missed_card_is_not_shown_at_the_next_leaf() {
  AtFerns d(21000);
  d.fern = kFullWithoutMe;
  d.untilItCounts();
  TEST_ASSERT_FALSE(d.supper.cardUp());
  d.visiting = false;
  TableFrame olga = tableOf({kOlga});
  olga.head.table = kTable + 1;
  d.hear(kOlga, olga);
  TEST_ASSERT_TRUE(d.party.join(d.now, 1));  // after the full leaf of FERN
  d.go(300);  // first she is told goodbye three times
  olga.seats[1] = recordOf(kMe);
  olga.seats[1].nonce = d.seat.head.from;
  d.hear(kOlga, olga);
  d.go(10);
  TEST_ASSERT_TRUE(d.party.state() == PartyState::Seated);
  TEST_ASSERT_FALSE(d.supper.cardUp());
}

// The strip has told what it gave, as news.
void test_a_missed_card_is_not_shown_when_i_come_back() {
  AtFerns d(21000);
  d.fern = kFullWithoutMe;
  d.untilItCounts();
  d.comeTo(tableOf({kFern, kMe, kPip}));
  TEST_ASSERT_FALSE(d.supper.cardUp());
}

void test_who_goes_home_sees_no_card() {
  AtFerns d(21000);
  d.party.leave(d.now);
  TEST_ASSERT_EQUAL_INT(1, d.settled(10));
  TEST_ASSERT_FALSE(d.supper.cardUp());
}

void test_the_way_home_ends_the_card() {
  AtFerns d(21000);
  d.fern.phase = PartyPhase::Gather;
  d.untilItCounts();
  TEST_ASSERT_TRUE(d.supper.cardUp());
  d.party.leave(d.now);
  d.go(10);
  TEST_ASSERT_FALSE(d.supper.cardUp());
}

// --- what it gives

// The flash of the board: it remembers what the pet looked like when the stamp was written.
struct Flash final : IPalsStore {
  bool storePals(const Pals& pals) override {
    ++writes;
    joyThen = pet->s.joy;
    if (works) stored = pals;
    return works;
  }
  bool works = true;
  int writes = 0;
  Pals stored;
  const Pet* pet = nullptr;
  uint8_t joyThen = 0;
};
Flash flash;

struct Guest {
  Guest() {
    th::freshPet(pet);
    pet.s.joy = 50;
    pet.s.dew = pet.s.dewToday = 0;
    flash = Flash();
    flash.pet = &pet;
  }
  SupperPay pay() { return paySupper(pet, pals, flash); }
  Pet pet;
  Pals pals;
};

void expectPay(const SupperPay& pay, bool paid, bool fedBefore, uint8_t joy, uint8_t dew) {
  TEST_ASSERT_EQUAL(paid, pay.paid);
  TEST_ASSERT_EQUAL(fedBefore, pay.fedBefore);
  TEST_ASSERT_EQUAL_UINT8(joy, pay.gain.joy);
  TEST_ASSERT_EQUAL_UINT8(dew, pay.gain.dew);
}

void test_the_stamp_is_written_before_the_pet_is_paid() {
  Guest g;
  TEST_ASSERT_FALSE(fedToday(g.pet, g.pals));
  expectPay(g.pay(), true, false, 8, 3);
  TEST_ASSERT_EQUAL_UINT8(50, flash.joyThen);
  TEST_ASSERT_EQUAL_UINT8(58, g.pet.s.joy);
  TEST_ASSERT_EQUAL_UINT32(g.pet.dayKey(), flash.stored.supperKey);
  TEST_ASSERT_TRUE(fedToday(g.pet, g.pals));
}

void test_one_reward_a_day_also_after_a_restart() {
  Guest g;
  g.pay();
  expectPay(g.pay(), false, true, 0, 0);
  uint8_t bytes[kPalsBytes];
  encodePals(flash.stored, bytes, sizeof(bytes));
  g.pals = {};
  TEST_ASSERT_TRUE(decodePals(bytes, sizeof(bytes), g.pals));
  expectPay(g.pay(), false, true, 0, 0);
  TEST_ASSERT_EQUAL_INT(1, flash.writes);
  TEST_ASSERT_EQUAL_UINT8(58, g.pet.s.joy);
  g.pet.s.tick += 1440;
  TEST_ASSERT_FALSE(fedToday(g.pet, g.pals));
  expectPay(g.pay(), true, false, 8, 3);
}

void test_no_stamp_no_reward() {
  Guest g;
  flash.works = false;
  g.pals.supperKey = 7;
  expectPay(g.pay(), false, false, 0, 0);
  TEST_ASSERT_EQUAL_UINT8(50, g.pet.s.joy);
  TEST_ASSERT_EQUAL_UINT32(7, g.pals.supperKey);
  flash.works = true;  // the next supper tries again
  expectPay(g.pay(), true, false, 8, 3);
}

void test_a_pet_in_deep_sleep_gets_nothing_and_loses_nothing() {
  Guest g;
  g.pet.s.dormant = true;
  expectPay(g.pay(), false, false, 0, 0);
  g.pet.s.dormant = false;
  g.pet.s.stage = Stage::Dewstone;
  expectPay(g.pay(), false, false, 0, 0);
  TEST_ASSERT_EQUAL_INT(0, flash.writes);
  TEST_ASSERT_EQUAL_UINT32(0, g.pals.supperKey);
}

void test_the_reward_stays_within_its_limits() {
  Guest g;
  g.pet.s.joy = 95;
  g.pet.addDew(15);
  expectPay(g.pay(), true, false, 5, 1);
  g.pet.s.tick += 1440;
  g.pet.addDew(16);
  expectPay(g.pay(), true, false, 0, 0);  // that is the lovely evening
}

}  // namespace

void run_supper_reward_tests() {
  UnitySetTestFile(__FILE__);
  RUN_TEST(test_a_supper_counts_once_at_its_card);
  RUN_TEST(test_who_leaves_after_20_s_has_earned_it);
  RUN_TEST(test_time_without_a_friend_does_not_count);
  RUN_TEST(test_my_own_standstill_does_not_count);
  RUN_TEST(test_a_standstill_at_the_leaf_of_a_friend_does_not_count);
  RUN_TEST(test_a_lost_host_settles_too);
  RUN_TEST(test_a_lost_seat_settles_too);
  RUN_TEST(test_the_next_supper_settles_the_last_one);
  RUN_TEST(test_a_new_host_that_knows_no_supper_settles_it);
  RUN_TEST(test_each_supper_needs_its_own_20_s);
  RUN_TEST(test_the_numbers_of_suppers_wrap);
  RUN_TEST(test_the_same_supper_never_counts_twice);
  RUN_TEST(test_the_card_says_what_the_pet_got);
  RUN_TEST(test_a_board_that_missed_the_card_shows_it_for_6_s);
  RUN_TEST(test_the_next_supper_goes_before_a_missed_card);
  RUN_TEST(test_a_missed_card_is_not_shown_at_the_next_leaf);
  RUN_TEST(test_a_missed_card_is_not_shown_when_i_come_back);
  RUN_TEST(test_who_goes_home_sees_no_card);
  RUN_TEST(test_the_way_home_ends_the_card);
  RUN_TEST(test_the_stamp_is_written_before_the_pet_is_paid);
  RUN_TEST(test_one_reward_a_day_also_after_a_restart);
  RUN_TEST(test_no_stamp_no_reward);
  RUN_TEST(test_a_pet_in_deep_sleep_gets_nothing_and_loses_nothing);
  RUN_TEST(test_the_reward_stays_within_its_limits);
}
