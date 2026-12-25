// No buttons: open pins would press keys by themselves. The console's `btn` does it. In place of hal/buttons.cpp.
#include "hal/buttons.h"

namespace buttons {

void begin() {}
void poll(uint32_t) {}
bool held(Id) { return false; }
bool pressedEdge(Id) { return false; }
bool releasedEdge(Id) { return false; }
uint32_t heldMs(Id, uint32_t) { return 0; }
uint16_t lastBounce(Id) { return 0; }

}  // namespace buttons
