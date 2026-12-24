// Feature 7: whom the host waits for, when a supper starts by itself, and when it ends too early.
#include <unity.h>

#include "party_suites.h"
#include "supper_bench.h"

namespace {

using namespace bench;

// --- whom a course waits for

// PIP sits down while everybody else has acted already.
uint32_t bringWith(uint32_t pipComesAt, uint32_t pipActsAt) {
  Dinner d;
  d.invite({kFern});
  d.supper.start(d.now);
  d.reach(Course::Bring);
  d.go(200 - d.now % 200);  // from here on in step with the frames
  const uint32_t begun = d.now;
  d.supper.bring(d.now, Dish::Berry);
  d.liveOf(kFern).setBrought(Dish::Cracker);
  d.go(pipComesAt);
  d.sit(kPip);
  while (d.in(Course::Bring)) {
    TEST_ASSERT_TRUE_MESSAGE(d.now - begun < 90000, "the course never ends");
    if (d.now - begun == pipActsAt) d.liveOf(kPip).setBrought(Dish::Berry);
    d.go(10);
  }
  return d.now - begun;
}

void test_nobody_waits_for_a_guest_that_has_just_come() {
  TEST_ASSERT_UINT32_WITHIN(200, 6000, bringWith(3000, 9000));  // sat for 3 s then
  TEST_ASSERT_UINT32_WITHIN(210, 9000, bringWith(1000, 9000));
}

void test_nobody_waits_for_one_that_cannot_act() {
  for (int why = 0; why < 3; ++why) {
    Dinner d;
    d.watches[kPip] = why == 0;  // came too late
    d.invite({kFern, kPip});
    d.supper.start(d.now);
    d.reach(Course::Thanks);
    d.supper.thank(d.now, ThankYou::Hop);
    d.liveOf(kFern).setThanks(ThankYou::Hop);
    if (why == 1) d.liveOf(kPip).setRoundState(RoundState::Playing);
    if (why == 2) d.friends[kPip].want = SeatWant::Knock;  // falls silent
    TEST_ASSERT_EQUAL_UINT32(4000, d.lasts(Course::Thanks));
  }
}

// FERN fed me, and I her. OLGA sits down now: she watches, and nobody has to feed her.
void test_a_late_guest_does_not_make_serve_longer() {
  Dinner d;
  d.watches[kOlga] = true;
  d.invite({kFern});
  d.supper.start(d.now);
  d.reach(Course::Serve);
  d.sit(kOlga);
  d.supper.serve(d.now, 1);
  d.liveOf(kFern).servedMask = 1;
  TEST_ASSERT_EQUAL_UINT32(6000, d.lasts(Course::Serve));

  Dinner idle;  // OLGA is here when Serve begins, but her pet does not eat, and FERN's never serves
  idle.watches[kOlga] = true;
  idle.invite({kFern, kOlga});
  idle.supper.start(idle.now);
  idle.reach(Course::Serve);
  TEST_ASSERT_EQUAL_UINT32(12000, idle.lasts(Course::Serve));
}

// One eager friend has fed everybody. PIP has nobody left to serve, and nobody waits for him.
void test_serve_is_over_when_nobody_is_left_to_serve() {
  Dinner d;
  d.invite({kFern, kPip});
  d.supper.start(d.now);
  d.reach(Course::Bring);
  d.liveOf(kFern).setBrought(Dish::Cracker);
  d.reach(Course::Serve);
  d.supper.serve(d.now, 1);
  d.liveOf(kFern).servedMask = 0b101;  // me and PIP
  TEST_ASSERT_EQUAL_UINT32(10000, d.lasts(Course::Serve));
}

// --- a handover

// FERN keeps the table, and goes home `intoCourse` ms after this course began. I am next, PIP stays.
void takeOverIn(Dinner& d, Course course, uint32_t intoCourse, uint32_t leftMs) {
  TableFrame t = tableOf({kFern, kMe, kPip});
  t.phase = PartyPhase::Supper;
  t.supper = 1;
  d.visit(t);
  d.fernSays(course, intoCourse + leftMs);
  d.go(intoCourse - 10);
  d.fern.left10ms = left10(leftMs);
  d.hear(kFern, goodbye(d.fern));
  d.visiting = false;
  d.friends[kPip] = seatOf(kPip, SeatWant::Sit);
  d.go(100);
  TEST_ASSERT_TRUE(d.party.hosting());
}

void test_a_new_host_goes_on_in_the_same_course() {
  Dinner d;
  takeOverIn(d, Course::Bring, 1000, 11000);
  TEST_ASSERT_TRUE(d.in(Course::Bring));
  TEST_ASSERT_TRUE(d.supper.eating());
  TEST_ASSERT_TRUE(d.supper.bring(d.now, Dish::Berry));
  // It waits for PIP, who has been heard for 4 s when the shortest time is over.
  TEST_ASSERT_UINT32_WITHIN(20, 10900, d.lasts(Course::Bring));
  TEST_ASSERT_EQUAL_UINT8(1, d.party.table().supper);

  Dinner late;  // here he has not: only I count
  takeOverIn(late, Course::Bring, 4000, 8000);
  late.supper.bring(late.now, Dish::Berry);
  TEST_ASSERT_UINT32_WITHIN(20, 1900, late.lasts(Course::Bring));

  Dinner over;  // the time ran out while nobody kept the table
  takeOverIn(over, Course::Look, 2450, 50);
  TEST_ASSERT_TRUE(over.in(Course::Serve));
}

// The old host has sent no end, and PIP talks but never picks a dish.
void test_a_course_without_an_end_has_one_under_a_new_host() {
  Dinner d;
  takeOverIn(d, Course::Bring, 1000, kNoEndMs);
  uint32_t end = 0;
  TEST_ASSERT_FALSE(d.party.deadline(end));
  TEST_ASSERT_UINT32_WITHIN(20, 10900, d.lasts(Course::Bring));
}

// --- too few

void test_a_supper_ends_when_fewer_than_two_are_here_for_8_s() {
  Dinner d;
  d.invite({kFern, kPip});
  d.supper.start(d.now);
  d.reach(Course::Bring);
  d.go(200 - d.now % 200);
  d.friends[kFern].want = d.friends[kPip].want = SeatWant::Knock;  // both fall silent
  d.go(2500 + 7900);
  TEST_ASSERT_TRUE(d.party.table().phase == PartyPhase::Supper);
  d.go(100);
  TEST_ASSERT_TRUE(d.party.table().phase == PartyPhase::Gather);

  Dinner back;
  back.invite({kFern, kPip});
  back.supper.start(back.now);
  back.reach(Course::Bring);
  back.go(200 - back.now % 200);
  back.friends[kFern].want = back.friends[kPip].want = SeatWant::Knock;
  back.go(2500 + 7700);
  back.friends[kPip].want = SeatWant::Sit;
  back.go(2000);
  TEST_ASSERT_TRUE(back.party.table().phase == PartyPhase::Supper);
}

// --- by itself

// FERN sits down at my leaf. Milliseconds until a supper starts; `each` is called every 100 ms with the time so far.
template <class Each>
uint32_t startsAfter(Dinner& d, uint32_t limitMs, Each each) {
  d.host();
  d.go(30000 - d.now % 200);
  d.sit(kFern);
  const uint32_t sat = d.now;
  while (d.party.hereCount() < 2) {
    TEST_ASSERT_TRUE_MESSAGE(d.now - sat < 1000, "she never sits down");
    d.go(10);
  }
  const uint32_t came = d.now;
  while (d.party.table().phase == PartyPhase::Gather && d.now - came < limitMs) {
    if ((d.now - came) % 100 == 0) each(d.now - came);
    d.go(10);
  }
  return d.now - came;
}

void test_a_supper_starts_60_s_after_the_last_guest_came() {
  Dinner d;
  TEST_ASSERT_EQUAL_UINT32(60000, startsAfter(d, 90000, [](uint32_t) {}));
  Dinner two;
  const uint32_t late = startsAfter(two, 190000, [&two](uint32_t ms) {
    if (ms == 50000) two.sit(kPip);
    if (ms == 80000) two.friends[kPip].want = SeatWant::Knock;  // in the mist and back: that is no new guest
    if (ms == 84000) two.friends[kPip].want = SeatWant::Sit;
  });
  TEST_ASSERT_UINT32_WITHIN(200, 110000, late);

  d.reach(Course::Card);  // and 60 s after the last supper, because nobody has said that it had one today
  d.lasts(Course::Card);
  const uint32_t over = d.now;
  d.reach(Course::Hello);
  TEST_ASSERT_EQUAL_UINT32(60000, d.now - over);
}

void test_no_supper_starts_when_everybody_had_one_today() {
  Dinner d;
  d.supper.setFedToday(true);
  TEST_ASSERT_EQUAL_UINT32(200000, startsAfter(d, 200000, [&d](uint32_t) { d.liveOf(kFern).setFedToday(true); }));
  TEST_ASSERT_TRUE(d.table.seats[0].live.fedToday());
  d.supper.setFedToday(false);  // a new day
  d.go(10);
  TEST_ASSERT_TRUE(d.in(Course::Hello));
}

void test_a_supper_waits_for_one_that_chooses_a_game() {
  Dinner d;  // Play pressed after 10 s: 60 s more, and 20 s because the list is still open
  TEST_ASSERT_UINT32_WITHIN(200, 90000, startsAfter(d, 190000, [&d](uint32_t ms) {
                              if (ms == 10000) d.liveOf(kFern).setChoosing(true);
                            }));
  Dinner mist;  // she vanishes for 4 s meanwhile: that is no new press
  TEST_ASSERT_UINT32_WITHIN(200, 90000, startsAfter(mist, 190000, [&mist](uint32_t ms) {
                              if (ms == 10000) mist.liveOf(kFern).setChoosing(true);
                              if (ms == 60000) mist.friends[kFern].want = SeatWant::Knock;
                              if (ms == 64000) mist.friends[kFern].want = SeatWant::Sit;
                            }));
  Dinner done;  // closed before
  TEST_ASSERT_UINT32_WITHIN(200, 75000, startsAfter(done, 190000, [&done](uint32_t ms) {
                              if (ms == 10000) done.party.live().setChoosing(true);
                              if (ms == 75000) done.party.live().setChoosing(false);
                            }));
  Dinner busy;  // still in the last game
  TEST_ASSERT_UINT32_WITHIN(200, 100000, startsAfter(busy, 190000, [&busy](uint32_t ms) {
                              busy.liveOf(kFern).setRoundState(ms < 100000 ? RoundState::Playing : RoundState::Done);
                            }));
}

void test_a_new_host_starts_the_60_s_again() {
  Dinner d;
  d.visit(tableOf({kFern, kMe, kPip}));
  d.go(50000);
  d.hear(kFern, goodbye(d.fern));
  d.visiting = false;
  d.friends[kPip] = seatOf(kPip, SeatWant::Sit);
  d.go(100);
  TEST_ASSERT_TRUE(d.party.hosting());
  d.go(59900);
  TEST_ASSERT_TRUE(d.party.table().phase == PartyPhase::Gather);
  d.go(400);
  TEST_ASSERT_TRUE(d.in(Course::Hello));
}

// --- the console

void test_skip_ends_the_course() {
  Dinner d;
  d.host();
  d.supper.skip(d.now);  // nobody is here
  TEST_ASSERT_TRUE(d.party.table().phase == PartyPhase::Gather);
  d.sit(kFern);
  d.go(300);
  for (Course course : {Course::Hello, Course::Bring, Course::Look, Course::Serve, Course::Thanks, Course::Finale,
                        Course::Card}) {
    d.supper.skip(d.now);
    TEST_ASSERT_TRUE(d.in(course));
    d.go(300);
  }
  TEST_ASSERT_TRUE(d.party.live().brought() == Dish::Cracker);  // though Bring was so short
  d.supper.skip(d.now);
  TEST_ASSERT_TRUE(d.party.table().phase == PartyPhase::Gather);
  d.party.setPhase(d.now, PartyPhase::Playing, 90000);
  d.supper.skip(d.now);
  TEST_ASSERT_TRUE(d.party.table().phase == PartyPhase::Playing);

  Dinner guest;
  guest.visit(tableOf({kFern, kMe}));
  guest.fernSays(Course::Hello, 4000);
  guest.supper.skip(guest.now);
  TEST_ASSERT_TRUE(guest.in(Course::Hello));
}

}  // namespace

void run_supper_host_tests() {
  UnitySetTestFile(__FILE__);
  RUN_TEST(test_nobody_waits_for_a_guest_that_has_just_come);
  RUN_TEST(test_nobody_waits_for_one_that_cannot_act);
  RUN_TEST(test_a_late_guest_does_not_make_serve_longer);
  RUN_TEST(test_serve_is_over_when_nobody_is_left_to_serve);
  RUN_TEST(test_a_new_host_goes_on_in_the_same_course);
  RUN_TEST(test_a_course_without_an_end_has_one_under_a_new_host);
  RUN_TEST(test_a_supper_ends_when_fewer_than_two_are_here_for_8_s);
  RUN_TEST(test_a_supper_starts_60_s_after_the_last_guest_came);
  RUN_TEST(test_no_supper_starts_when_everybody_had_one_today);
  RUN_TEST(test_a_supper_waits_for_one_that_chooses_a_game);
  RUN_TEST(test_a_new_host_starts_the_60_s_again);
  RUN_TEST(test_skip_ends_the_course);
}
