#include "buttons.h"

#include <Arduino.h>

#include "board_pins.h"

namespace buttons {
namespace {

constexpr int kPins[COUNT] = {pins::BTN_LEFT, pins::BTN_MID, pins::BTN_RIGHT};
constexpr uint8_t kIntegratorMax = 4;  // 4 x 5 ms = 20 ms

struct State {
  uint8_t integ = 0;
  bool level = false, lastRaw = false;
  bool pressed = false, released = false;
  uint32_t downAt = 0;
  uint16_t bounce = 0, lastBounce = 0;
};
State st[COUNT];

}  // namespace

void begin() {
  for (int p : kPins) pinMode(p, INPUT);  // external pull-ups on the board (no internal on 34-39)
}

void poll(uint32_t nowMs) {
  for (int i = 0; i < COUNT; ++i) {
    State& s = st[i];
    bool raw = digitalRead(kPins[i]) == LOW;
    if (raw != s.lastRaw) {
      ++s.bounce;
      s.lastRaw = raw;
    }
    if (raw && s.integ < kIntegratorMax) ++s.integ;
    if (!raw && s.integ > 0) --s.integ;
    if (!s.level && s.integ == kIntegratorMax) {
      s.level = true;
      s.pressed = true;
      s.downAt = nowMs;
    } else if (s.level && s.integ == 0) {
      s.level = false;
      s.released = true;
      s.lastBounce = s.bounce;  // level changes from press start to release (2 = clean)
      s.bounce = 0;
    }
  }
}

bool held(Id b) { return st[b].level; }
bool pressedEdge(Id b) {
  bool r = st[b].pressed;
  st[b].pressed = false;
  return r;
}
bool releasedEdge(Id b) {
  bool r = st[b].released;
  st[b].released = false;
  return r;
}
uint32_t heldMs(Id b, uint32_t nowMs) { return st[b].level ? nowMs - st[b].downAt : 0; }
uint16_t lastBounce(Id b) { return st[b].lastBounce; }

}  // namespace buttons
