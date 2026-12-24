// Feature 7: finding a leaf and sitting down, with up to five boards on a bad link.
#include <unity.h>

#include "party_suites.h"
#include "party_world.h"

namespace {

using namespace pet;
using world::everybody;
using world::inManyRuns;
using world::World;

// The spec's figures count from the first knock. Here each player also has to see the leaf before pressing Join.
void test_everybody_finds_a_seat() {
  struct Limit {
    uint8_t loss;
    uint32_t medianMs, worstMs;
  };
  for (const Limit& limit : {Limit{0, 1000, 2000}, Limit{30, 1500, 4000}, Limit{60, 2500, 8000}}) {
    for (uint8_t boards = 2; boards <= 4; ++boards) {
      world::Times times;
      for (uint32_t run = 0; run < world::kRuns; ++run) {
        world::World& w = world::fresh(boards, run * 7 + boards, world::badLink(limit.loss));
        w.gather();
        const uint32_t took = w.until(everybody(boards), limit.worstMs);
        TEST_ASSERT_TRUE_MESSAGE(took != world::kNever, w.label("not seated"));
        times.add(took);
      }
      if (world::kRuns < 100) continue;  // the middle of two runs on the board says nothing
      TEST_ASSERT_LESS_OR_EQUAL_UINT32(limit.medianMs, times.median());
    }
  }
}

// Two players press Set leaf at the same moment, see each other's leaf and both press Join.
void test_both_hosts_press_join() {
  for (uint8_t loss : {0, 30}) {
    for (uint32_t run = 0; run < world::kRuns; ++run) {
      world::World& w = world::fresh(2, run * 29 + 1, world::badLink(loss));
      for (uint8_t i : {0, 1}) w.party[i].setLeaf(w.now(i));
      w.run(1500);
      for (uint8_t i : {0, 1}) {
        TEST_ASSERT_TRUE_MESSAGE(w.party[i].hosting(), w.label("two leaves are two tables"));
        w.wish[i] = 1 - i;
      }
      w.tick();
      TEST_ASSERT_TRUE_MESSAGE(w.until(everybody(2), 20000) != world::kNever, w.label("not together"));
    }
  }
}

void test_a_ring_of_three_joins_leaves_a_host() {
  for (uint8_t loss : {0, 30}) {
    for (uint32_t run = 0; run < world::kRuns; ++run) {
      world::World& w = world::fresh(3, run * 13 + 1, world::badLink(loss));
      for (uint8_t i = 0; i < 3; ++i) w.party[i].setLeaf(w.now(i));
      w.run(1500);
      for (uint8_t i = 0; i < 3; ++i) w.wish[i] = (i + 1) % 3;
      w.run(7000);
      int hosts = 0, looking = 0;
      for (uint8_t i = 0; i < 3; ++i) {
        hosts += w.party[i].hosting();
        looking += w.party[i].state() == PartyState::Looking;
      }
      TEST_ASSERT_TRUE_MESSAGE(hosts > 0 && looking == 0, w.label("no host left"));
    }
  }
}

void test_the_fifth_goes_back_to_the_list() {
  inManyRuns([](uint8_t loss, uint32_t run) {
    World& w = world::fresh(5, run * 7 + 21, world::badLink(loss));
    w.gather();
    w.run(12000);
    uint32_t seated = 0;
    for (uint8_t i = 0; i < 5; ++i) {
      if (w.party[i].state() != PartyState::Looking) seated |= 1u << i;
    }
    TEST_ASSERT_TRUE_MESSAGE(w.whole(seated), w.label("not whole"));
    TEST_ASSERT_EQUAL_UINT8_MESSAGE(4, w.party[0].hereCount(), w.label("not four"));
  });
}

// Whatever is still on its way when the player presses Back: no seat pulls the pet in, and none stays taken.
void test_back_races_the_seat() {
  inManyRuns([](uint8_t loss, uint32_t run) {
    World& w = world::fresh(2, run * 7 + 22, world::badLink(loss));
    w.gather();
    while (w.party[1].state() != PartyState::Joining) w.tick();
    w.run(run * 20 % 600);
    if (w.party[1].state() != PartyState::Joining) return;  // it had its seat already
    w.party[1].cancelJoin(w.now(1));
    w.run(9500);
    TEST_ASSERT_TRUE_MESSAGE(w.party[1].state() == PartyState::Looking, w.label("pulled in"));
    TEST_ASSERT_TRUE_MESSAGE(w.whole(1u << 0), w.label("a ghost at the leaf"));
  });
}

// Two players press Set leaf, and a third joins one of them. These are two tables, and they stay two.
void test_a_third_joins_one_of_two_leaves() {
  inManyRuns([](uint8_t loss, uint32_t run) {
    World& w = world::fresh(3, run * 7 + 23, world::badLink(loss));
    for (uint8_t i : {0, 1}) w.party[i].setLeaf(w.now(i));
    const uint8_t chosen = uint8_t(run % 2);
    w.wish[2] = chosen;
    w.expectWhole((1u << chosen) | (1u << 2), 8000, "not seated");
    w.run(1000);
    w.expectStaysWhole((1u << chosen) | (1u << 2), 5000, "not for long");
    TEST_ASSERT_TRUE_MESSAGE(w.whole(1u << (1 - chosen)), w.label("the other leaf changed"));
  });
}

// The table that I want to join gets a new host at that very moment.
void test_join_while_the_host_goes_home() {
  inManyRuns([](uint8_t loss, uint32_t run) {
    World& w = world::atTheLeaf(4, run * 7 + 24, loss, 3);
    w.wish[3] = 0;
    while (w.party[3].state() != PartyState::Joining) w.tick();
    w.run(run * 20 % 400);
    w.party[0].leave(w.now(0));
    w.expectWhole(everybody(4) & ~1u, 14000, "not whole");
    TEST_ASSERT_TRUE_MESSAGE(world::takeoversFit(w.takeovers, 1, loss), w.label("takeovers"));
  });
}

void test_leave_and_come_back_at_once() {
  inManyRuns([](uint8_t loss, uint32_t run) {
    World& w = world::atTheLeaf(3, run * 7 + 25, loss, 3);
    w.party[1].leave(w.now(1));
    w.tick();
    w.open(1);  // waits for the goodbyes
    w.run(400);
    TEST_ASSERT_TRUE_MESSAGE(w.party[1].state() == PartyState::Looking, w.label("not open again"));
    w.wish[1] = 0;
    w.expectWhole(everybody(3), 12000, "not seated again");
  });
}

// My pet grew, or has another name: the others see it at once.
void test_a_new_card_is_shown_to_everybody() {
  PartyCard card = bench::cardOf(bench::kMe);
  std::snprintf(card.name, sizeof(card.name), "NEW");
  bench::Bench host;
  host.host({bench::kPip});
  host.party.setCard(card);
  host.run(70);
  TEST_ASSERT_EQUAL_STRING("NEW", host.table.seats[0].card.name);
  bench::Bench guest;
  guest.sitWithFern(bench::tableOf({bench::kFern, bench::kMe}));
  guest.run(100);
  guest.party.setCard(card);
  guest.run(70);
  TEST_ASSERT_EQUAL_STRING("NEW", guest.seat.card.name);
}

// For the console: how well do I hear each of them? A guest hears the other guests as well as its host.
void test_loss_and_signal_of_every_seat() {
  bench::Bench b;
  const TableFrame t = bench::tableOf({bench::kFern, bench::kMe, bench::kPip});
  b.sitWithFern(t);
  b.seqOf[bench::kFern] += 2;  // of five frames so far two were lost
  b.hear(bench::kFern, t);
  SeatFrame his = bench::seatOf(bench::kPip, SeatWant::Sit, bench::nonceOf(bench::kFern));
  uint8_t bytes[kFrameMax];
  b.party.onFrame(b.now, b.now, bench::Mac(bench::kPip).bytes, -83, bytes, encode(his, bytes, sizeof(bytes)));
  TEST_ASSERT_EQUAL_UINT8(40, b.party.lossPercent(0));
  TEST_ASSERT_EQUAL_INT8(-50, b.party.rssi(0));
  TEST_ASSERT_EQUAL_UINT8(0, b.party.lossPercent(2));
  TEST_ASSERT_EQUAL_INT8(-83, b.party.rssi(2));
  for (const uint8_t nothing : {uint8_t(1), uint8_t(3), kNoSeat}) {  // my own seat, an empty one, none
    TEST_ASSERT_EQUAL_UINT8(0, b.party.lossPercent(nothing));
    TEST_ASSERT_EQUAL_INT8(0, b.party.rssi(nothing));
  }
}

}  // namespace

void run_seating_tests() {
  UnitySetTestFile(__FILE__);
  RUN_TEST(test_everybody_finds_a_seat);
  RUN_TEST(test_both_hosts_press_join);
  RUN_TEST(test_a_ring_of_three_joins_leaves_a_host);
  RUN_TEST(test_the_fifth_goes_back_to_the_list);
  RUN_TEST(test_back_races_the_seat);
  RUN_TEST(test_a_third_joins_one_of_two_leaves);
  RUN_TEST(test_join_while_the_host_goes_home);
  RUN_TEST(test_leave_and_come_back_at_once);
  RUN_TEST(test_a_new_card_is_shown_to_everybody);
  RUN_TEST(test_loss_and_signal_of_every_seat);
}
