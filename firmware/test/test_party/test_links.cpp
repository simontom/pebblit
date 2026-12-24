// Feature 7: four boards on a bad link, and somebody goes, is unplugged, stalls or hears only half of it.
#include <unity.h>

#include <cstdio>

#include "party_suites.h"
#include "party_world.h"

namespace {

using namespace pet;
using world::everybody;
using world::inManyRuns;
using world::World;

constexpr uint32_t without(uint32_t mask, uint8_t board) { return mask & ~(1u << board); }

// Half of all runs must be this fast. A goodbye that is lost or never sent costs 8 s.
void report(const char* what, world::Times& times, uint32_t medianMs) {
  char line[96];
  std::snprintf(line, sizeof(line), "%s: %lu / %lu ms", what, (unsigned long)times.median(),
                (unsigned long)times.worst());
  TEST_MESSAGE(line);
  if (world::kLongRuns < 40) return;  // the middle of two runs on the board says nothing
  TEST_ASSERT_LESS_OR_EQUAL_UINT32_MESSAGE(medianMs, times.median(), what);
}

// --- somebody goes

void test_a_guest_goes_and_never_haunts_the_leaf() {
  world::Times times;
  inManyRuns([&](uint8_t loss, uint32_t run) {
    World& w = world::atTheLeaf(4, run * 7 + 1, loss, 4);
    const uint8_t guest = uint8_t(1 + run % 3);
    w.party[guest].leave(w.now(guest));
    times.add(w.expectWhole(without(everybody(4), guest), 12000, "the others are not whole"));
    w.expectStaysWhole(without(everybody(4), guest), 3000, "a ghost");
    TEST_ASSERT_EQUAL_UINT32_MESSAGE(0, w.takeovers, w.label("takeovers"));
  });
  report("guest goes", times, 1000);
}

void test_a_guest_is_cut_off_and_comes_back() {
  world::Times gone, back;
  inManyRuns([&](uint8_t loss, uint32_t run) {
    World& w = world::atTheLeaf(4, run * 7 + 2, loss, 4);
    const uint8_t guest = uint8_t(1 + run % 3);
    const uint32_t others = without(everybody(4), guest);
    w.takeAway(guest, true);
    gone.add(w.expectWhole(others, 12000, "the others are not whole"));
    w.run(w.rng.below(20000));  // meanwhile it keeps the leaf for itself
    w.takeAway(guest, false);
    back.add(w.expectWhole(everybody(4), 12000, "not back without a press"));
    w.run(1000);  // the host may still wait for its first Sit
    w.expectStaysWhole(everybody(4), 3000, "not for long");
    TEST_ASSERT_TRUE_MESSAGE(w.takeovers <= 1, w.label("takeovers"));
  });
  report("guest cut", gone, 9000);
  report("guest back", back, 2000);
}

void test_a_guest_restarts() {
  world::Times times;
  inManyRuns([&](uint8_t loss, uint32_t run) {
    World& w = world::atTheLeaf(4, run * 7 + 3, loss, 4);
    const uint8_t guest = uint8_t(1 + run % 3);
    w.unplug(guest);
    w.run(1000 + w.rng.below(9000));
    w.plugIn(guest);
    w.wish[guest] = 0;
    times.add(w.expectWhole(everybody(4), 12000, "not seated again"));
    TEST_ASSERT_EQUAL_UINT32_MESSAGE(0, w.takeovers, w.label("takeovers"));
  });
  report("guest restarts", times, 4000);
}

void test_the_host_goes_and_one_guest_keeps_the_leaf() {
  world::Times times;
  inManyRuns([&](uint8_t loss, uint32_t run) {
    World& w = world::atTheLeaf(4, run * 7 + 4, loss, 4);
    w.party[0].leave(w.now(0));
    times.add(w.expectWhole(without(everybody(4), 0), 12000, "the others are not whole"));
    w.expectStaysWhole(without(everybody(4), 0), 3000, "a ghost or a second host");
    TEST_ASSERT_EQUAL_UINT32_MESSAGE(1, w.takeovers, w.label("takeovers"));
  });
  report("host goes", times, 1000);
}

void test_the_host_is_unplugged() {
  world::Times times;
  uint32_t twice = 0;
  inManyRuns([&](uint8_t loss, uint32_t run) {
    World& w = world::atTheLeaf(4, run * 7 + 5, loss, 4);
    w.unplug(0);
    times.add(w.expectWhole(without(everybody(4), 0), 14000, "the others are not whole"));
    w.expectStaysWhole(without(everybody(4), 0), 3000, "a second host");
    TEST_ASSERT_TRUE_MESSAGE(world::takeoversFit(w.takeovers, 1, loss), w.label("takeovers"));
    twice += w.takeovers == 2;
  });
  TEST_ASSERT_LESS_OR_EQUAL_UINT32(1, twice);
  report("host unplugged", times, 9000);
  char line[64];
  std::snprintf(line, sizeof(line), "two took over: %lu", (unsigned long)twice);
  TEST_MESSAGE(line);
}

void test_the_host_comes_back_as_a_guest() {
  world::Times times;
  inManyRuns([&](uint8_t loss, uint32_t run) {
    World& w = world::atTheLeaf(4, run * 7 + 6, loss, 4);
    const uint32_t others = without(everybody(4), 0);
    w.party[0].leave(w.now(0));
    w.open(0);  // at once
    w.expectWhole(others, 12000, "the others are not whole");
    w.wish[0] = w.hostAmong(others);
    times.add(w.expectWhole(everybody(4), 12000, "not seated again"));
    TEST_ASSERT_EQUAL_UINT32_MESSAGE(1, w.takeovers, w.label("takeovers"));
  });
  report("host back as a guest", times, 1500);
}

// The host does not hear the first in line, so its table shows that pet in the mist. It still comes first, and the
// next one waits for it.
void test_the_host_goes_while_the_first_in_line_is_in_the_mist() {
  world::Times times;
  inManyRuns([&](uint8_t loss, uint32_t run) {
    World& w = world::atTheLeaf(4, run * 7 + 7, loss, 4);
    uint8_t first = 1;
    for (uint8_t i = 2; i < 4; ++i) {
      if (w.party[i].mySeat() < w.party[first].mySeat()) first = i;
    }
    w.air.cut(first, 0, true);
    w.run(3200);
    TEST_ASSERT_TRUE_MESSAGE(w.party[0].seat(w.party[first].mySeat())->state == SeatState::Away, w.label("no mist"));
    w.party[0].leave(w.now(0));
    times.add(w.expectWhole(without(everybody(4), 0), 14000, "the others are not whole"));
    w.expectStaysWhole(without(everybody(4), 0), 3000, "a second host");
    TEST_ASSERT_EQUAL_UINT32_MESSAGE(1, w.takeovers, w.label("takeovers"));
  });
  report("host goes, first in mist", times, 1500);
}

void test_two_losses_in_a_row() {
  world::Times times;
  inManyRuns([&](uint8_t loss, uint32_t run) {
    World& w = world::atTheLeaf(4, run * 7 + 8, loss, 4);
    uint32_t left = without(everybody(4), 0);
    w.unplug(0);
    if (run % 2 == 0) {  // one after the other, or at once
      w.expectWhole(left, 14000, "the others are not whole");
    }
    const uint8_t second = run % 2 == 0 ? w.hostAmong(left) : uint8_t(1 + run % 3);
    w.unplug(second);
    left = without(left, second);
    times.add(w.expectWhole(left, 20000, "the last two are not whole"));
    w.expectStaysWhole(left, 3000, "not for long");
    TEST_ASSERT_TRUE_MESSAGE(world::takeoversFit(w.takeovers, run % 2 == 0 ? 2 : 1, loss), w.label("takeovers"));
  });
  report("two losses", times, 17000);
}

void test_everybody_but_one_is_gone() {
  world::Times times;
  inManyRuns([&](uint8_t loss, uint32_t run) {
    World& w = world::atTheLeaf(4, run * 7 + 9, loss, 4);
    const uint8_t last = uint8_t(run % 4);
    for (uint8_t i = 0; i < 4; ++i) {
      if (i == last) continue;
      if (run % 3 == 0) w.party[i].leave(w.now(i));
      else w.unplug(i);
    }
    times.add(w.expectWhole(1u << last, 20000, "the last one has no leaf"));
    w.expectStaysWhole(1u << last, 3000, "not for long");
  });
  report("all but one gone", times, 17000);
}

// --- one direction is lost

// It does not hear the host any more, and all others do. It ends up with a leaf of its own, and the host's table goes
// on without it.
void test_a_guest_is_deaf_to_the_host() {
  world::Times times;
  inManyRuns([&](uint8_t loss, uint32_t run) {
    World& w = world::atTheLeaf(4, run * 7 + 10, loss, 4);
    const uint8_t guest = uint8_t(1 + run % 3);
    w.air.cut(0, guest, true);
    w.run(30000);
    TEST_ASSERT_TRUE_MESSAGE(w.party[guest].hosting(), w.label("no leaf of its own"));
    TEST_ASSERT_TRUE_MESSAGE(w.whole(without(everybody(4), guest)), w.label("the others are not whole"));
    w.air.cut(0, guest, false);
    times.add(w.expectWhole(everybody(4), 40000, "still two tables"));
    TEST_ASSERT_EQUAL_UINT32_MESSAGE(1, w.takeovers, w.label("takeovers"));
  });
  report("deaf guest back", times, 2000);
}

// It hears nobody at all. Its guests lose their seats, though they hear it well: they go back to the list.
void test_the_host_is_deaf() {
  inManyRuns([&](uint8_t loss, uint32_t run) {
    World& w = world::atTheLeaf(4, run * 7 + 11, loss, 4);
    w.deafen(0, true);
    if (run % 2 == 0) {
      w.run(11000);
      w.deafen(0, false);
      w.expectWhole(everybody(4), 6000, "not whole again without a press");
    } else {
      w.run(30000);
      TEST_ASSERT_TRUE_MESSAGE(w.whole(1u << 0), w.label("the host does not sit alone"));
      for (uint8_t i = 1; i < 4; ++i) {
        TEST_ASSERT_TRUE_MESSAGE(w.party[i].state() == PartyState::Looking, w.label("not on the list"));
      }
    }
    TEST_ASSERT_EQUAL_UINT32_MESSAGE(0, w.takeovers, w.label("takeovers"));
  });
}

void test_a_guest_is_never_heard() {
  inManyRuns([&](uint8_t loss, uint32_t run) {
    World& w = world::atTheLeaf(4, run * 7 + 12, loss, 4);
    const uint8_t guest = uint8_t(1 + run % 3);
    if (run % 2 == 0) w.mute(guest, true);
    else w.air.cut(guest, 0, true);
    w.run(30000);
    TEST_ASSERT_TRUE_MESSAGE(w.party[guest].state() == PartyState::Looking, w.label("not on the list"));
    TEST_ASSERT_TRUE_MESSAGE(w.whole(without(everybody(4), guest)), w.label("the others are not whole"));
    TEST_ASSERT_EQUAL_UINT32_MESSAGE(0, w.takeovers, w.label("takeovers"));
  });
}

// Two boards, and the guest does not hear the host: one takeover. The old host goes to it, is never heard, and is
// back on the list.
void test_a_host_is_never_heard() {
  inManyRuns([&](uint8_t loss, uint32_t run) {
    World& w = world::atTheLeaf(2, run * 7 + 13, loss, 2);
    w.mute(0, true);
    w.run(40000);
    TEST_ASSERT_TRUE_MESSAGE(w.party[1].hosting(), w.label("the guest keeps no leaf"));
    TEST_ASSERT_TRUE_MESSAGE(w.party[0].state() == PartyState::Looking, w.label("the old host is not on the list"));
    TEST_ASSERT_EQUAL_UINT32_MESSAGE(1, w.takeovers, w.label("takeovers"));
  });
}

// Its seat is somebody else's when it comes back.
void test_a_displaced_guest_at_a_full_table() {
  inManyRuns([&](uint8_t loss, uint32_t run) {
    World& w = world::atTheLeaf(5, run * 7 + 14, loss, 4);
    const uint8_t guest = uint8_t(1 + run % 3);
    const uint32_t others = without(everybody(5), guest);
    const bool deaf = run % 2 == 0;
    w.mute(guest, true);
    w.deafen(guest, deaf);
    w.run(4000);
    w.wish[4] = 0;
    w.expectWhole(others, 12000, "the fifth has no seat");
    w.run(6000);
    w.takeAway(guest, false);
    w.run(1000);
    w.takeovers = 0;
    w.run(30000);
    TEST_ASSERT_TRUE_MESSAGE(w.whole(others), w.label("the table changed"));
    // A deaf one kept the table for itself, and moves when a seat is free. One that heard it all is on the list.
    const PartyState expected = deaf ? PartyState::Hosting : PartyState::Looking;
    TEST_ASSERT_TRUE_MESSAGE(w.party[guest].state() == expected, w.label("where is it?"));
    TEST_ASSERT_EQUAL_UINT32_MESSAGE(0, w.takeovers, w.label("takeovers"));
  });
}

// --- a board stands still, or somebody replays old frames

void test_four_seconds_of_standing_still_change_nothing() {
  inManyRuns([&](uint8_t loss, uint32_t run) {
    World& w = world::atTheLeaf(4, run * 7 + 15, loss, 4);
    const uint8_t who = uint8_t(run % 4);
    w.stall(who, 4000);
    w.run(3980);
    w.tick();  // its first loop
    for (uint8_t s = 0; s < 4; ++s) {
      // Only its own seat may be in the mist: the others did not hear it.
      const SeatRecord* seat = w.party[who].seat(s);
      TEST_ASSERT_NOT_NULL_MESSAGE(seat, w.label("a pet is missing"));
      const bool fine = seat->state == SeatState::Here || s == w.party[who].mySeat();
      TEST_ASSERT_TRUE_MESSAGE(fine, w.label("the board that stood still sees a friend in the mist"));
    }
    w.expectWhole(everybody(4), 3000, "not whole again");
    TEST_ASSERT_EQUAL_UINT32_MESSAGE(0, w.takeovers, w.label("takeovers"));
  });
}

void test_ten_seconds_of_standing_still_heal() {
  world::Times times;
  inManyRuns([&](uint8_t loss, uint32_t run) {
    World& w = world::atTheLeaf(4, run * 7 + 16, loss, 4);
    const uint8_t who = uint8_t(run % 4);
    w.stall(who, 10000);
    w.run(10000);
    times.add(w.expectWhole(everybody(4), 12000, "not whole again"));
    w.run(1000);
    w.expectStaysWhole(everybody(4), 3000, "not for long");
    TEST_ASSERT_EQUAL_UINT32_MESSAGE(who == 0 ? 1 : 0, w.takeovers, w.label("takeovers"));
  });
  report("10 s stall", times, 1500);
}

void test_replayed_frames_move_nobody() {
  inManyRuns([&](uint8_t loss, uint32_t run) {
    World& w = world::atTheLeaf(4, run * 7 + 17, loss, 4);
    w.party[0].leave(w.now(0));  // among the frames are the goodbyes of a host, and a table that lists it
    const uint32_t left = without(everybody(4), 0);
    w.expectWhole(left, 14000, "the others are not whole");
    const uint8_t host = w.hostAmong(left);
    for (int i = 0; i < 400; ++i) {
      w.replayOne();
      w.tick();
      TEST_ASSERT_TRUE_MESSAGE(w.party[host].hosting(), w.label("moved by a replay"));
    }
    w.expectWhole(left, 1000, "not whole any more");
    TEST_ASSERT_EQUAL_UINT32_MESSAGE(1, w.takeovers, w.label("takeovers"));
  });
}

// --- everything at once

// Three minutes in which every direction fails for a third of the time. Afterwards there is one table, and whoever is
// not there is on the list and may press Join.
void test_random_link_failures_never_leave_two_tables() {
  uint32_t whole = 0;
  inManyRuns([&](uint8_t loss, uint32_t run) {
    World& w = world::atTheLeaf(4, run * 7 + 18, loss, 4);
    for (int change = 0; change < 60; ++change) {
      for (uint8_t from = 0; from < 4; ++from) {
        for (uint8_t to = 0; to < 4; ++to) w.air.cut(from, to, w.rng.below(100) < 35);
      }
      w.run(1000 + w.rng.below(4000));
    }
    for (uint8_t i = 0; i < 4; ++i) w.takeAway(i, false);
    w.run(45000);
    uint32_t seated = 0;
    for (uint8_t i = 0; i < 4; ++i) {
      if (w.party[i].state() != PartyState::Looking) seated |= 1u << i;
    }
    TEST_ASSERT_TRUE_MESSAGE(w.whole(seated), w.label("not one table"));
    whole += seated == everybody(4);
  });
  TEST_ASSERT_GREATER_THAN_UINT32(world::kLongRuns / 2, whole);
  char line[64];
  std::snprintf(line, sizeof(line), "whole %lu of %lu", (unsigned long)whole, (unsigned long)(2 * world::kLongRuns));
  TEST_MESSAGE(line);
}

void test_a_guest_in_the_mist_comes_back_to_its_seat() {
  inManyRuns([](uint8_t loss, uint32_t run) {
    World& w = world::atTheLeaf(4, run * 7 + 19, loss, 4);
    const uint8_t guest = uint8_t(1 + run % 3), seat = w.party[guest].mySeat();
    w.takeAway(guest, true);
    w.run(3500 + w.rng.below(2500));
    TEST_ASSERT_TRUE_MESSAGE(w.party[0].seat(seat)->state == SeatState::Away, w.label("no mist"));
    w.takeAway(guest, false);
    w.expectWhole(everybody(4), 3000, "not whole again");
    TEST_ASSERT_EQUAL_UINT8_MESSAGE(seat, w.party[guest].mySeat(), w.label("another seat"));
    TEST_ASSERT_EQUAL_UINT32_MESSAGE(0, w.takeovers, w.label("takeovers"));
  });
}

// Meanwhile a guest keeps the table with the others, and the old host sits alone. It is the one that moves.
void test_the_host_is_cut_off_and_comes_back() {
  world::Times times;
  inManyRuns([&](uint8_t loss, uint32_t run) {
    World& w = world::atTheLeaf(4, run * 7 + 20, loss, 4);
    const uint32_t others = without(everybody(4), 0);
    w.takeAway(0, true);
    w.expectWhole(others, 14000, "the others are not whole");
    w.run(w.rng.below(20000));
    const uint8_t host = w.hostAmong(others);
    w.takeAway(0, false);
    times.add(w.expectWhole(everybody(4), 12000, "not back without a press"));
    w.run(1000);  // the host may still wait for its first Sit
    w.expectStaysWhole(everybody(4), 3000, "not for long");
    TEST_ASSERT_TRUE_MESSAGE(w.party[host].hosting(), w.label("the friends had to move"));
    TEST_ASSERT_TRUE_MESSAGE(world::takeoversFit(w.takeovers, 1, loss), w.label("takeovers"));
  });
  report("host cut and back", times, 2000);
}

}  // namespace

void run_link_tests() {
  UnitySetTestFile(__FILE__);
  RUN_TEST(test_a_guest_goes_and_never_haunts_the_leaf);
  RUN_TEST(test_a_guest_is_cut_off_and_comes_back);
  RUN_TEST(test_a_guest_restarts);
  RUN_TEST(test_the_host_goes_and_one_guest_keeps_the_leaf);
  RUN_TEST(test_the_host_is_unplugged);
  RUN_TEST(test_the_host_comes_back_as_a_guest);
  RUN_TEST(test_the_host_goes_while_the_first_in_line_is_in_the_mist);
  RUN_TEST(test_two_losses_in_a_row);
  RUN_TEST(test_everybody_but_one_is_gone);
  RUN_TEST(test_a_guest_is_deaf_to_the_host);
  RUN_TEST(test_the_host_is_deaf);
  RUN_TEST(test_a_guest_is_never_heard);
  RUN_TEST(test_a_host_is_never_heard);
  RUN_TEST(test_a_displaced_guest_at_a_full_table);
  RUN_TEST(test_four_seconds_of_standing_still_change_nothing);
  RUN_TEST(test_ten_seconds_of_standing_still_heal);
  RUN_TEST(test_replayed_frames_move_nobody);
  RUN_TEST(test_random_link_failures_never_leave_two_tables);
  RUN_TEST(test_a_guest_in_the_mist_comes_back_to_its_seat);
  RUN_TEST(test_the_host_is_cut_off_and_comes_back);
}
