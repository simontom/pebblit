// Suppers of several boards on one bad link. Each player presses keys now and then, or nothing at all. Whatever goes
// wrong: no board settles one supper twice.
#pragma once
#include <unity.h>

#include <optional>

#include "party_world.h"
#include "supper.h"

namespace world {

constexpr uint8_t kCourses = 7;
constexpr Course kAllCourses[kCourses] = {Course::Hello,  Course::Bring,  Course::Look, Course::Serve,
                                          Course::Thanks, Course::Finale, Course::Card};
#ifdef PET_NATIVE
constexpr uint32_t kEvenings = 10;  // a supper is a minute of radio traffic
#else
constexpr uint32_t kEvenings = 1;
#endif
constexpr uint32_t kLongestMs = 60500 + 6000 + 2000;  // a supper of four, its card, and what frames need

class Evening {
 public:
  explicit Evening(World& w) : w_(&w) {
    for (uint8_t i = 0; i < kAirBoards; ++i) supper_[i].emplace(w.party[i]);
  }
  Supper& supper(uint8_t i) { return *supper_[i]; }
  const Party& party(uint8_t i) const { return w_->party[i]; }
  void eager(uint8_t i) { eager_ |= 1u << i; }  // it presses keys; the others are left to themselves

  void tick() {
    w_->tick();
    for (uint8_t i = 0; i < kAirBoards; ++i) {
      if (w_->time < awayUntil_[i]) continue;
      if (((eager_ >> i) & 1u) != 0 && w_->rng.below(50) == 0) press(i);
      supper(i).step(w_->now(i));
      noteSettlement(i);
    }
  }
  void run(uint32_t ms) {
    for (const uint32_t end = w_->time + ms; w_->time < end;) tick();
  }

  void stall(uint8_t i, uint32_t ms) {
    w_->stall(i, ms);
    awayUntil_[i] = w_->time + ms;
  }
  void unplug(uint8_t i) {
    w_->unplug(i);
    awayUntil_[i] = kForever;
  }

  uint32_t settled(uint8_t i) const { return settled_[i]; }  // suppers that counted

  bool in(uint8_t i, Course course) const {
    return party(i).table().phase == PartyPhase::Supper && party(i).table().course == course;
  }
  void start(uint8_t host) {
    TEST_ASSERT_TRUE_MESSAGE(supper(host).start(w_->now(host)), w_->label("no supper"));
  }
  // Until board `i` sees that course.
  void reach(uint8_t i, Course course) {
    for (const uint32_t since = w_->time; !in(i, course); tick()) {
      TEST_ASSERT_TRUE_MESSAGE(w_->time - since < kLongestMs, w_->label("never reached that course"));
    }
  }
  // Until the boards of `mask` are back around the leaf.
  void reachGather(uint32_t mask, uint32_t limitMs) {
    for (const uint32_t since = w_->time; !allIn(mask, PartyPhase::Gather); tick()) {
      TEST_ASSERT_TRUE_MESSAGE(w_->time - since < limitMs, w_->label("the supper never ends"));
    }
  }
  bool allIn(uint32_t mask, PartyPhase phase) const {
    for (uint8_t i = 0; i < kAirBoards; ++i) {
      if (((mask >> i) & 1u) != 0 && party(i).table().phase != phase) return false;
    }
    return true;
  }

  // Every pet that eats has something on its plate, on the screen of every board of `mask`.
  void expectAllServed(uint32_t mask) {
    for (uint8_t i = 0; i < kAirBoards; ++i) {
      if (((mask >> i) & 1u) == 0) continue;
      for (uint8_t seat = 0; seat < kPartyMax; ++seat) {
        bool tea = false;
        const bool full = supper(i).plateOf(seat, tea) != Dish::None;
        TEST_ASSERT_TRUE_MESSAGE(full == supper(i).eats(seat), w_->label("an empty plate"));
      }
    }
  }

 private:
  struct Meal {
    uint32_t table = 0;
    uint8_t number = 0;
  };

  void noteSettlement(uint8_t i) {
    if (supper(i).takeSettlement()) {
      const bool again = paid_[i].table == meal_[i].table && paid_[i].number == meal_[i].number;
      TEST_ASSERT_FALSE_MESSAGE(again, w_->label("the same supper was settled twice"));
      paid_[i] = meal_[i];
      ++settled_[i];
    }
    if (supper(i).eating()) meal_[i] = {party(i).table().head.table, party(i).table().supper};
  }
  void press(uint8_t i) {
    const uint32_t now = w_->now(i);
    Supper& mine = supper(i);
    mine.bring(now, Dish(1 + w_->rng.below(3)));
    mine.serve(now, w_->rng.below(2) == 0 ? mine.nextUnserved(party(i).mySeat()) : uint8_t(w_->rng.below(kPartyMax)));
    mine.thank(now, ThankYou(1 + w_->rng.below(3)));
  }

  World* w_;
  uint32_t eager_ = 0;
  uint32_t awayUntil_[kAirBoards] = {};
  uint32_t settled_[kAirBoards] = {};
  Meal meal_[kAirBoards], paid_[kAirBoards];  // the last one each board ate, and the last one that counted
  std::optional<Supper> supper_[kAirBoards];
};

// Every case runs without loss and with 30 %.
template <class Case>
void inManyEvenings(Case one) {
  for (uint8_t loss : {0, 30}) {
    for (uint32_t run = 0; run < kEvenings; ++run) one(loss, run);
  }
}

}  // namespace world
