// Suppers of several boards on one bad link. Each player presses keys now and then, or nothing at all.
#pragma once
#include <unity.h>

#include <optional>

#include "party_world.h"
#include "supper.h"

namespace world {

constexpr uint8_t kCourses = 7;
constexpr Course kAllCourses[kCourses] = {Course::Hello,  Course::Bring,  Course::Look, Course::Serve,
                                          Course::Thanks, Course::Finale, Course::Card};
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
  std::optional<Supper> supper_[kAirBoards];
};

}  // namespace world
