// A supper on one board under test, with what its player sees.
#pragma once
#include "supper_bench.h"
#include "supper_show.h"

namespace bench {

struct Theatre : Dinner {
  void go(uint32_t ms) {
    for (uint32_t left = ms; left > 0; left -= 10) {
      Dinner::go(10);
      show.step(now, party, supper);
    }
  }
  void reach(Course course) {
    for (int i = 0; i < 9000 && !in(course); ++i) go(10);
    TEST_ASSERT_TRUE_MESSAGE(in(course), "never reached that course");
  }
  void reach(PartyPhase phase) {
    for (int i = 0; i < 9000 && party.table().phase != phase; ++i) go(10);
    TEST_ASSERT_TRUE_MESSAGE(party.table().phase == phase, "never reached that phase");
  }
  void begin(std::initializer_list<uint8_t> boards) {
    invite(boards);
    show.step(now, party, supper);
    TEST_ASSERT_TRUE(supper.start(now));
    go(10);
  }
  void expectPage(PartyText strip, PartyText left, PartyText middle, PartyText right) {
    const PartyPage page = show.page(party, supper);
    char what[48];
    std::snprintf(what, sizeof(what), "course %d: %d | %d %d %d", int(party.table().course), int(page.strip),
                  int(page.keys[0]), int(page.keys[1]), int(page.keys[2]));
    TEST_ASSERT_TRUE_MESSAGE(page.strip == strip, what);
    TEST_ASSERT_TRUE_MESSAGE(page.keys[0] == left && page.keys[1] == middle && page.keys[2] == right, what);
  }
  void expectLine(const char* line) {
    char text[kStripChars + 1] = "";
    TEST_ASSERT_TRUE_MESSAGE(show.telling(now), line);
    show.text(now, text, sizeof(text));
    TEST_ASSERT_EQUAL_STRING(line, text);
  }
  bool cardShown() const { return show.on() && show.course() == Course::Card; }
  // `board` serves the pet on seat `guest` with what it brought.
  void serves(uint8_t board, uint8_t guest, Dish dish) {
    PartyLive& live = liveOf(board);
    live.setBrought(dish);
    live.servedMask |= uint8_t(1u << guest);
    live.setServes(uint8_t(live.serves() + 1));
    live.setServedSeat(guest);
    hear(board, friends[board]);
    go(10);
  }
  SupperShow show;
};

}  // namespace bench
