// Lamb Crossing: help a lamb over the river on stepping stones that bob under and back up. Pure C++17.
// MIDDLE hops forward, LEFT hops back, hold MIDDLE to quit. A stone ripples just before it sinks; landing
// on a sunk stone, or standing on one as it sinks, is a splash: the lamb paddles back to the start (time
// lost, no lives). Each crossing scores 1 and makes the stones a little quicker. 45 s; 2 crossings win.
#pragma once
#include <cstdint>

#include "pet_games.h"

namespace pet::games {

class LambGame {
 public:
  static constexpr int kStones = 5, kGoal = kStones + 1;  // positions: 0 near bank, 1..5 stones, 6 far bank
  static constexpr uint32_t kRoundMs = 45000, kHopMs = 260, kSplashMs = 900, kWarnMs = 500, kCheerMs = 700;
  static constexpr int kWinCrossings = winLine(pet::Game::Lamb);
  enum Level : uint8_t { Under, Sinking, Up };  // Sinking: still safe, ripples (it goes under in < kWarnMs)

  void start(uint32_t nowMs, pet::IRng& rng);
  GameOutcome onButton(pet::Button btn, PressKind kind, uint32_t nowMs);
  GameOutcome step(uint32_t nowMs, pet::IRng& rng);

  int pos() const { return pos_; }
  int crossings() const { return crossings_; }
  Level stone(int i, uint32_t nowMs) const;  // i = 1..kStones
  bool hopping(uint32_t nowMs) const { return busyUntil_ && kind_ == Busy::Hop && !reached(nowMs, busyUntil_); }
  bool splashing(uint32_t nowMs) const { return busyUntil_ && kind_ == Busy::Splash && !reached(nowMs, busyUntil_); }
  bool cheering(uint32_t nowMs) const { return busyUntil_ && kind_ == Busy::Cheer && !reached(nowMs, busyUntil_); }
  int hopFrom() const { return from_; }
  uint32_t busyLeftMs(uint32_t nowMs) const {  // time left in the current hop / splash / cheer
    return busyUntil_ && !reached(nowMs, busyUntil_) ? busyUntil_ - nowMs : 0u;
  }
  uint32_t timeLeftMs(uint32_t nowMs) const;
  bool done() const { return done_; }
  uint32_t periodMs(int i) const { return period_[i]; }  // for tests

 private:
  enum class Busy : uint8_t { None, Hop, Splash, Cheer };
  static bool reached(uint32_t now, uint32_t deadline);
  void layStones(uint32_t nowMs, pet::IRng& rng);
  void hopTo(int to, uint32_t nowMs);
  GameOutcome finish(bool aborted);

  int pos_ = 0, from_ = 0, crossings_ = 0;
  bool done_ = false;
  Busy kind_ = Busy::None;
  uint32_t startMs_ = 0, busyUntil_ = 0;
  uint32_t period_[kStones + 1] = {}, offset_[kStones + 1] = {};
};

}  // namespace pet::games
