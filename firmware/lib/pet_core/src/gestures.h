// Button gesture layer (PLAN.md 3.2). Pure C++17: no Arduino. Fed with *debounced* button levels
// (hal/buttons does the 20 ms integrator) plus a millisecond timestamp about every 5 ms; turns them
// into pet::InputEvent values that the UI polls with next().
//
// Grammar:
//   Down / Up      every debounced edge.
//   Short          on release, if no Long and no Repeat fired during that press.
//   Long           MIDDLE held kLongMs (600 ms); fires once while held; no Short afterwards.
//   Repeat         LEFT/RIGHT held kRepeatDelayMs (400 ms), then every kRepeatPeriodMs (125 ms = 8 Hz).
//   NuzzleStart    LEFT held more than kNuzzleMs (300 ms). NuzzleEnd on its release.
//                  LEFT is both a nuzzle and a repeat key: a long LEFT hold emits NuzzleStart at ~300 ms
//                  AND Repeat from 400 ms. The UI decides by context (Home = nuzzle, menus = repeat).
//                  A LEFT hold released between 300 and 400 ms emits Up, NuzzleEnd, Short (in that
//                  order). A UI that used the hold as a nuzzle calls useHold(): then there is no Short.
//   DevMenu        MIDDLE+RIGHT both already held at the very first sample (boot). Emitted once as
//                  {Button::Mid, Press::DevMenu}; devMenu() also reports it. Both buttons are then
//                  swallowed until released (no Long, Repeat, Up or Short from that hold).
// No other chords: buttons are independent, so the plan's 80 ms chord window is not needed (the L+R
// mute chord was dropped with the speaker). Any button held at the first sample has no Down edge and
// is swallowed until released (the press that woke the board never acts).
//
// Release order is Up, then NuzzleEnd, then Short. Timestamps are the sample time the event was
// detected; all time maths is wrap-safe (uint32_t millis rollover).
#pragma once
#include <cstdint>

#include "pet_interfaces.h"

namespace pet {

class InputGestures {
 public:
  static constexpr uint32_t kLongMs = 600;
  static constexpr uint32_t kRepeatDelayMs = 400;
  static constexpr uint32_t kRepeatPeriodMs = 125;
  static constexpr uint32_t kNuzzleMs = 300;
  static constexpr uint8_t kQueueSize = 8;

  // Debounced levels, true = pressed. Call about every 5 ms.
  void update(uint32_t nowMs, bool left, bool mid, bool right);

  // Pops the oldest pending event. False when the queue is empty.
  bool next(InputEvent& out);
  uint8_t pending() const { return count_; }
  uint16_t dropped() const { return dropped_; }  // events lost to a full queue (newest are dropped)

  bool devMenu() const { return devMenu_; }  // MIDDLE+RIGHT held at boot
  bool held(Button b) const { return keys_[uint8_t(b)].down; }

  // Ignore every button that is held right now until it is released: no Long/Repeat/Nuzzle/Up/Short.
  // For the UI, e.g. after the press that only woke the screen.
  void swallowHeld();
  // The LEFT hold that is going on was used as a nuzzle, so its release is not a tap as well.
  void useHold();
  void reset();  // forget everything, as if freshly constructed

 private:
  struct Key {
    bool down = false, swallowed = false, longFired = false, repeated = false, nuzzle = false, used = false;
    uint32_t downAt = 0, nextRepeat = 0;
  };
  Key keys_[3];
  bool started_ = false, devMenu_ = false;
  InputEvent queue_[kQueueSize] = {};
  uint8_t head_ = 0, count_ = 0;
  uint16_t dropped_ = 0;

  void step(Button b, bool level, uint32_t now);
  void push(Button b, Press p, uint32_t t);
};

}  // namespace pet
