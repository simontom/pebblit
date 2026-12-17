// Hardware-independent mood-light interface (pure C++17, zero Arduino headers, zero heap).
// Soft fades only; the board has no speaker, so the mood light is the call signal when the screen is off.
#pragma once
#include <cstdint>

namespace hal {

enum class MoodPattern : uint8_t {
  Off,
  NeedPulse,   // 2 soft fade pulses (~500 ms each), repeated every 8 s
  SickPulse,   // 3 quick pulses, repeated every 6 s
  Breathe,     // slow steady breathing (dormant glow, hatching)
  Blink,       // one short blink, then Off
  StormPulse,  // gentle one-shot sky-flash pulse (~260 ms, ~25% peak), then Off
  Test,        // full on (console `led`)
};

struct MoodColor {
  uint8_t r = 0, g = 255, b = 0;
};

class IMoodLight {
 public:
  virtual ~IMoodLight() = default;
  virtual void begin() = 0;
  virtual void set(MoodPattern p, MoodColor color = {}) = 0;
  virtual MoodPattern get() const = 0;
  virtual void update(uint32_t nowMs) = 0;
};

IMoodLight& moodLight();

}  // namespace hal
