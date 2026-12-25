// Feature 7: one supper on two to four boards at once, on a bad link: guests that arrive, vanish and hear nothing.
#include <unity.h>

#include "evening.h"
#include "party_suites.h"

namespace {

using namespace world;

constexpr uint8_t bit(uint8_t seat) { return uint8_t(1u << seat); }

// --- nobody interferes

// Every board sees every course, in order, and in the time of the spec.
void wholeSupper(uint8_t boards, uint8_t loss, uint32_t seed, bool eager) {
  World& w = atTheLeaf(boards, seed, loss, boards);
  Evening e(w);
  if (eager) {
    for (uint8_t i = 0; i < boards; ++i) e.eager(i);
  }
  e.start(0);
  const uint32_t begun = w.time;
  uint8_t seen[kPartyMax] = {};
  while (!e.in(0, Course::Card)) {
    e.tick();
    for (uint8_t i = 0; i < boards; ++i) {
      if (e.party(i).table().phase != PartyPhase::Supper) continue;
      TEST_ASSERT_TRUE_MESSAGE(e.supper(i).eating(), w.label("does not eat"));
      const uint8_t course = uint8_t(e.party(i).table().course);
      TEST_ASSERT_TRUE_MESSAGE((seen[i] >> course) <= 1, w.label("a course came back"));
      seen[i] |= bit(course);
      if (course == uint8_t(Course::Finale)) e.expectAllServed(1u << i);
    }
    TEST_ASSERT_TRUE_MESSAGE(w.time - begun < kLongestMs, w.label("the supper never ends"));
  }
  const uint32_t further = boards - 2u, took = w.time - begun;
  TEST_ASSERT_TRUE_MESSAGE(took >= 30500 + 4000 * further, w.label("too short"));
  TEST_ASSERT_TRUE_MESSAGE(took <= 48500 + 6000 * further + 200, w.label("too long"));
  if (!eager) {  // each pet has served its neighbour, and the river had nothing to do
    for (uint8_t i = 0; i < boards; ++i) {
      const uint8_t next = uint8_t((e.party(i).mySeat() + 1) % boards);
      TEST_ASSERT_EQUAL_HEX8_MESSAGE(bit(next), w.party[i].live().servedMask, w.label("not its neighbour"));
    }
  }
  e.reachGather(everybody(boards), 6000 + 2000);
  for (uint8_t i = 0; i < boards; ++i) {
    TEST_ASSERT_TRUE_MESSAGE((seen[i] & 0x3F) == 0x3F, w.label("missed a course"));
    TEST_ASSERT_EQUAL_UINT32_MESSAGE(1, e.settled(i), w.label("it did not count"));
  }
  e.start(0);  // once more
  e.reach(boards - 1, Course::Finale);
  e.expectAllServed(1u << (boards - 1));
  TEST_ASSERT_EQUAL_UINT8(2, e.party(boards - 1).table().supper);
}

void test_a_whole_supper_on_every_board() {
  inManyEvenings([](uint8_t loss, uint32_t run) {
    for (uint8_t boards = 2; boards <= kPartyMax; ++boards) wholeSupper(boards, loss, run + 1, run % 2 == 0);
  });
}

// --- somebody arrives

// The last board sits down `second` seconds after the supper began.
void arrival(uint8_t boards, uint8_t loss, uint32_t seed, uint32_t second) {
  const uint8_t late = uint8_t(boards - 1);
  World& w = atTheLeaf(boards, seed, loss, late);
  Evening e(w);
  e.start(0);
  const uint32_t begun = w.time;
  e.run(second * 1000);
  w.wish[late] = 0;
  while (e.party(late).state() != PartyState::Seated) {
    e.tick();
    TEST_ASSERT_TRUE_MESSAGE(w.time - begun < 100000, w.label("never seated"));
  }
  const bool supper = e.party(late).table().phase == PartyPhase::Supper;
  const bool inTime = supper && e.party(late).table().course < Course::Serve;
  TEST_ASSERT_EQUAL_MESSAGE(inTime, e.supper(late).eating(), w.label("eats, or not"));
  if (inTime) {
    e.reach(late, Course::Finale);
    e.expectAllServed(everybody(boards));
    TEST_ASSERT_TRUE_MESSAGE(e.supper(late).eating(), w.label("does not eat any more"));
  }
  e.reachGather(everybody(boards), kLongestMs);
  TEST_ASSERT_TRUE_MESSAGE(w.time - begun < 48500 + 6000 * (boards - 2u) + 8000 + 2000, w.label("it took longer"));
  for (uint8_t i = 0; i < boards; ++i) {  // who eats has earned it, however late it came
    TEST_ASSERT_EQUAL_UINT32_MESSAGE(i < late || inTime ? 1 : 0, e.settled(i), w.label("it counted, or not"));
  }
  e.start(0);
  e.reach(late, Course::Bring);
  TEST_ASSERT_TRUE_MESSAGE(e.supper(late).eating(), w.label("not even the next supper"));
}

void test_a_guest_arrives_in_each_second() {
  for (uint8_t loss : {0, 30}) {
    for (uint32_t second = 0; second < 58; ++second) {
      for (uint32_t run = 0; run < (kEvenings + 4) / 5; ++run) {
        for (uint8_t boards = 3; boards <= kPartyMax; ++boards) arrival(boards, loss, 100 * run + second + 1, second);
      }
    }
  }
}

// --- somebody goes

// `gone` boards vanish in this course: board 0, the host, among them or not, with a goodbye or without.
void vanish(uint8_t loss, uint32_t seed, Course course, uint8_t gone, bool hostToo) {
  World& w = atTheLeaf(kPartyMax, seed, loss, kPartyMax);
  Evening e(w);
  e.start(0);
  e.reach(0, course);
  e.run(w.rng.below(2000));
  uint32_t stay = everybody(kPartyMax);
  for (uint8_t k = 0; k < gone; ++k) {
    const uint8_t i = hostToo ? k : uint8_t(kPartyMax - 1 - k);
    stay &= ~(1u << i);
    if (seed % 2 == 0) e.unplug(i);
    else w.party[i].leave(w.now(i));
  }
  const uint32_t from = w.time;
  const bool alone = gone == kPartyMax - 1;
  bool finale = false;
  while (w.hostAmong(stay) == kNobody || !e.allIn(stay, PartyPhase::Gather)) {
    e.tick();
    const uint8_t host = w.hostAmong(stay);
    if (host != kNobody && e.in(host, Course::Finale)) finale = true;
    for (uint8_t i = 0; i < kPartyMax; ++i) {
      if (((stay >> i) & 1u) == 0 || !e.in(i, Course::Finale)) continue;
      TEST_ASSERT_TRUE_MESSAGE(e.supper(i).eating(), w.label("does not eat any more"));
      TEST_ASSERT_EQUAL_UINT8_MESSAGE(1, e.party(i).table().supper, w.label("another supper"));
      e.expectAllServed(1u << i);
    }
    TEST_ASSERT_TRUE_MESSAGE(w.time - from < kLongestMs + 12000, w.label("the supper never ends"));
  }
  if (!alone && course <= Course::Thanks) TEST_ASSERT_TRUE_MESSAGE(finale, w.label("no finale"));
  // The last one waits 11 s for the two before it, then 2.5 s for its guests, and 8 s alone. Then it may read its card.
  if (alone) TEST_ASSERT_TRUE_MESSAGE(w.time - from < 21500 + kCardMs + 500, w.label("alone at a supper"));
  if (alone) return;
  for (uint8_t i = 0; i < kPartyMax; ++i) {
    if (((stay >> i) & 1u) != 0) TEST_ASSERT_EQUAL_UINT32_MESSAGE(1, e.settled(i), w.label("it did not count"));
  }
  w.expectWhole(stay, 20000, "not whole again");
}

void test_friends_vanish_in_each_course() {
  inManyEvenings([](uint8_t loss, uint32_t run) {
    for (Course course : kAllCourses) {
      for (uint8_t gone = 1; gone < kPartyMax; ++gone) vanish(loss, run + 1, course, gone, false);
    }
  });
}

void test_the_host_vanishes_in_each_course() {
  inManyEvenings([](uint8_t loss, uint32_t run) {
    for (Course course : kAllCourses) {
      for (uint8_t gone = 1; gone < kPartyMax; ++gone) vanish(loss, run + 1, course, gone, true);
    }
  });
}

// --- somebody hears nothing

// How long a course takes when nobody presses a key.
uint32_t idleMs(Course course, uint8_t boards) {
  const uint32_t least = courseTime(course, boards).minMs;
  const bool acts = course == Course::Bring || course == Course::Serve || course == Course::Thanks;
  return acts ? std::max(least, kIdleActMs) : least;
}

// For 6 to 7.9 s, over the moment in which this course begins. Everybody else hears it all the time. The last frame
// before and the first one after it add up to 1.3 s to the silence, and nobody may take the table over (8 s).
void deaf(uint8_t boards, uint8_t loss, uint32_t seed, Course course, uint8_t who) {
  World& w = atTheLeaf(boards, seed, loss, boards);
  Evening e(w);
  const uint32_t silence = 5900 + w.rng.below(700);
  uint32_t from = 0;
  if (course == Course::Hello) {
    w.deafen(who, true);
    from = w.time;
    e.run(500 + w.rng.below(1000));  // the host starts while it still thinks that somebody is here
    e.start(0);
  } else {
    // Not earlier: a guest that is deaf for 2.5 s has its host in the mist and serves it no more.
    const Course last = Course(uint8_t(course) - 1);
    e.start(0);
    e.reach(0, last);
    e.run(idleMs(last, boards) - 500 - w.rng.below(1000));
    TEST_ASSERT_FALSE_MESSAGE(e.in(0, course), w.label("deaf too late"));
    w.deafen(who, true);
    from = w.time;
  }
  bool began = false;
  while (w.time - from < silence) {
    began = began || e.in(0, course);
    e.tick();
  }
  TEST_ASSERT_TRUE_MESSAGE(began, w.label("deaf too early"));
  w.deafen(who, false);
  if (course < Course::Finale) {
    e.reach(who, Course::Finale);
    e.run(1000);
    TEST_ASSERT_TRUE_MESSAGE(e.supper(who).eating(), w.label("does not eat any more"));
    e.expectAllServed(everybody(boards));
  }
  e.reachGather(everybody(boards), kLongestMs);
  if (loss == 0) TEST_ASSERT_EQUAL_UINT32_MESSAGE(0, w.takeovers, w.label("a takeover"));
  for (uint8_t i = 0; i < boards; ++i) TEST_ASSERT_EQUAL_UINT32_MESSAGE(1, e.settled(i), w.label("it did not count"));
  w.expectWhole(everybody(boards), 20000, "not whole");
}

void test_deaf_over_each_course_boundary() {
  inManyEvenings([](uint8_t loss, uint32_t run) {
    for (Course course : kAllCourses) {
      const uint8_t boards = uint8_t(2 + run % 3);
      deaf(boards, loss, run + 1, course, uint8_t(boards - 1));
      deaf(boards, loss, run + 1, course, 0);
    }
  });
}

// --- the claimer is one supper behind

// Board 1 does not hear that the second supper begins. Then the host is unplugged, and board 1 is the next in line.
void test_the_new_host_missed_the_beginning() {
  inManyEvenings([](uint8_t loss, uint32_t run) {
    World& w = atTheLeaf(3, run + 1, loss, 3);
    Evening e(w);
    e.start(0);
    e.reachGather(everybody(3), kLongestMs);
    w.air.cut(0, 1, true);
    e.run(500);
    e.start(0);
    e.run(2000);
    TEST_ASSERT_EQUAL_UINT8_MESSAGE(2, w.party[2].live().supper, w.label("board 2 eats"));
    TEST_ASSERT_EQUAL_UINT8_MESSAGE(1, w.party[1].live().supper, w.label("board 1 knows nothing"));
    e.unplug(0);
    e.run(14000);
    TEST_ASSERT_TRUE_MESSAGE(w.whole(0b110), w.label("not whole"));
    e.reachGather(0b110, kLongestMs);
    const uint8_t host = w.hostAmong(0b110);
    e.start(host);
    TEST_ASSERT_TRUE_MESSAGE(e.party(host).table().supper > 2, w.label("a number was used twice"));
    e.reach(2, Course::Look);
    TEST_ASSERT_TRUE_MESSAGE(e.supper(1).eating() && e.supper(2).eating(), w.label("somebody does not eat"));
    e.reach(1, Course::Finale);
    e.run(1000);
    e.expectAllServed(0b110);
  });
}

// --- everything at once

// Links fail in one direction or both, loops stand still, pets go home and come again, and somebody starts a supper
// whenever it is possible. No supper counts twice (Evening looks after that), and none stands still.
void test_no_accident_stops_a_supper_or_pays_twice() {
  inManyEvenings([](uint8_t loss, uint32_t run) {
    World& w = atTheLeaf(kPartyMax, run + 1, loss, kPartyMax);
    Evening e(w);
    Course course[kPartyMax] = {};
    uint32_t since[kPartyMax] = {}, settled = 0;
    while (w.time < 300000) {
      const uint8_t i = uint8_t(w.rng.below(kPartyMax)), k = uint8_t(w.rng.below(kPartyMax));
      const uint32_t event = w.rng.below(400);
      if (event < 8) w.air.cut(i, k, event < 3);  // more links are mended than cut
      if (event == 8) e.stall(i, w.rng.below(10000));
      if (event == 9 && w.rng.below(4) == 0) w.party[i].leave(w.now(i));
      if (event >= 380) {
        if (w.party[i].state() == PartyState::Off) w.open(i);
        else if (w.party[i].join(w.now(i), 0)) e.eager(i);
        else if (event == 399) w.party[i].setLeaf(w.now(i));
        else e.supper(i).start(w.now(i));
      }
      e.tick();
      for (uint8_t b = 0; b < kPartyMax; ++b) {
        const TableFrame& t = e.party(b).table();
        if (!e.party(b).hosting() || t.phase != PartyPhase::Supper || t.course != course[b]) since[b] = w.time;
        course[b] = t.course;
        TEST_ASSERT_TRUE_MESSAGE(w.time - since[b] < 24000 + 10000, w.label("a course never ends"));
      }
    }
    for (uint8_t b = 0; b < kPartyMax; ++b) settled += e.settled(b);
    TEST_ASSERT_TRUE_MESSAGE(settled >= 4, w.label("hardly anybody had a supper"));
  });
}

}  // namespace

void run_supper_table_tests() {
  UnitySetTestFile(__FILE__);
  RUN_TEST(test_a_whole_supper_on_every_board);
  RUN_TEST(test_a_guest_arrives_in_each_second);
  RUN_TEST(test_friends_vanish_in_each_course);
  RUN_TEST(test_the_host_vanishes_in_each_course);
  RUN_TEST(test_deaf_over_each_course_boundary);
  RUN_TEST(test_the_new_host_missed_the_beginning);
  RUN_TEST(test_no_accident_stops_a_supper_or_pays_twice);
}
