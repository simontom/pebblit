// Pebblit core <-> hardware boundary (PLAN.md 4.4). pet_core sees hardware ONLY through these.
// No Arduino headers here: this compiles on the PC for `pio test -e native`.
#pragma once
#include <cstdint>

namespace pet {

class IRng {
 public:
  virtual ~IRng() = default;
  virtual uint32_t next() = 0;
  // Uniform in [0, bound) without modulo bias. bound 0 returns 0.
  uint32_t below(uint32_t bound);
};

enum class Button : uint8_t { Left, Mid, Right };
// Down/Up: debounced edges. Short: released before any Long/Repeat. Long: MIDDLE held 600 ms (once).
// Repeat: LEFT/RIGHT held 400 ms, then every 125 ms. NuzzleStart/NuzzleEnd: LEFT held > 300 ms / its
// release (the UI decides by context whether a LEFT hold is a nuzzle or a repeat). DevMenu: MIDDLE+RIGHT
// already held at the first sample after boot (button = Mid). See gestures.h.
enum class Press : uint8_t { Down, Up, Short, Long, Repeat, NuzzleStart, NuzzleEnd, DevMenu };

struct InputEvent {
  Button button;
  Press press;
  uint32_t atMs;
};

}  // namespace pet
