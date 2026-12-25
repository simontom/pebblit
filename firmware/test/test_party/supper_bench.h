// A supper on one board under test. The test plays the friends: they speak five times a second.
#pragma once
#include "party_bench.h"
#include "supper.h"

namespace bench {

constexpr uint32_t kNoEndMs = kNoLimit * 10u;
inline uint16_t left10(uint32_t ms) { return uint16_t(std::min<uint32_t>(ms / 10, kNoLimit)); }

struct Dinner : Bench {
  // These friends sit at my leaf, for long enough that nobody is new.
  void invite(std::initializer_list<uint8_t> boards) {
    host(boards);
    for (uint8_t board : boards) sit(board);
    go(kNewGuestMs + 100);
  }
  void sit(uint8_t board) { friends[board] = seatOf(board, SeatWant::Sit, kMyNonce, party.table().head.table); }

  // I sit at the table of FERN. The test changes `fern`, and she sends it.
  void visit(const TableFrame& t) {
    sitWithFern(t);
    fern = t;
    visiting = true;
    go(10);
  }
  void fernSays(Course course, uint32_t leftMs) {
    fern.phase = PartyPhase::Supper;
    fern.course = course;
    fern.left10ms = left10(leftMs);
    hear(kFern, fern);
    go(10);
  }

  PartyLive& liveOf(uint8_t board) { return friends[board].live; }

  // Everybody does at once what the course asks for.
  void allAct() {
    for (uint8_t board = kFern; board <= kPartyMax; ++board) {
      liveOf(board).setBrought(Dish::Berry);
      liveOf(board).setThanks(ThankYou::Hop);
      liveOf(board).servedMask = uint8_t(1u << party.mySeat());
    }
    speak();
  }

  void go(uint32_t ms) {
    for (const uint32_t end = now + ms; now != end;) {
      now += 10;
      if (now % 200 == 0) speak();
      party.step(now);
      supper.step(now);
    }
  }
  bool in(Course course) const {
    return party.table().phase == PartyPhase::Supper && party.table().course == course;
  }
  void reach(Course course) {
    for (const uint32_t since = now; !in(course); go(10)) {
      TEST_ASSERT_TRUE_MESSAGE(now - since < 90000, "never reached that course");
    }
  }
  // Milliseconds from now until this course is over.
  uint32_t lasts(Course course) {
    TEST_ASSERT_TRUE_MESSAGE(in(course), "not in that course");
    const uint32_t since = now;
    while (in(course)) {
      go(10);
      TEST_ASSERT_TRUE_MESSAGE(now - since < 90000, "the course never ends");
    }
    return now - since;
  }

  Supper supper{party};
  SeatFrame friends[kPartyMax + 1];  // by board; one that does not `want` to sit says nothing
  bool watches[kPartyMax + 1] = {};  // it came too late for this supper
  bool visiting = false;
  TableFrame fern;

 private:
  void speak() {
    if (visiting) hear(kFern, fern);
    for (uint8_t board = kFern; board <= kPartyMax; ++board) {
      SeatFrame& s = friends[board];
      if (s.want != SeatWant::Sit) continue;
      const uint8_t supperNow = party.table().supper;
      if (party.table().phase == PartyPhase::Supper && s.live.supper != supperNow && !watches[board]) {
        s.live = {};
        s.live.supper = supperNow;
      }
      hear(board, s);
    }
  }
};

// The table of FERN in the middle of its supper 1. All but me have joined it, with a cracker.
inline TableFrame supperOf(TableFrame t, Course course) {
  t.phase = PartyPhase::Supper;
  t.course = course;
  t.supper = 1;
  t.left10ms = 1000;
  for (SeatRecord& record : t.seats) {
    if (record.state == SeatState::Empty || record.nonce == kMyNonce) continue;
    record.live.supper = 1;
    record.live.setBrought(Dish::Cracker);
  }
  return t;
}

}  // namespace bench
