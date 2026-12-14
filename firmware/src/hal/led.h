// Green LED on GPIO22 (LEDC ch2): the glow-seam "seen through the shell" (PLAN.md 1.4, 3.6).
// Soft fades only; the board has no speaker, so the LED is the call signal when the screen is off.
#pragma once
#include <cstdint>

namespace led {

enum class Pattern : uint8_t {
  Off,
  NeedPulse,   // 2 soft fade pulses (~300 ms each), repeated every 12 s
  SickPulse,   // 3 quick pulses, repeated every 12 s
  Breathe,     // slow steady breathing (dormant glow, hatching)
  Blink,       // one short blink, then Off
  StormPulse,  // gentle one-shot sky-flash pulse (~260 ms, ~25% peak), then Off
  Test,        // full on (console `led`)
};

void begin();
void set(Pattern p);
Pattern get();
void update(uint32_t nowMs);  // call often (every loop)

}  // namespace led
