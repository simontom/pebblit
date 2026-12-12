// Buttons: polled every 5 ms, 20 ms integrator debounce (PLAN.md 4.5). Active-low, input-only pins.
#pragma once
#include <cstdint>

namespace buttons {

enum Id : uint8_t { LEFT = 0, MID = 1, RIGHT = 2, COUNT = 3 };

void begin();
void poll(uint32_t nowMs);          // call every ~5 ms
bool held(Id b);
bool pressedEdge(Id b);             // true once per debounced press
bool releasedEdge(Id b);
uint32_t heldMs(Id b, uint32_t nowMs);
uint16_t lastBounce(Id b);          // raw level changes seen during the last press (check 6)

}  // namespace buttons
