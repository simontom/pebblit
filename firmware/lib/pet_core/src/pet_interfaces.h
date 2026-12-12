// Pebblit core <-> hardware boundary (PLAN.md 4.4). pet_core sees hardware ONLY through these.
// No Arduino headers here: this compiles on the PC for `pio test -e native`.
#pragma once
#include <cstddef>
#include <cstdint>

namespace pet {

// Wall time (may be unset or jump) and monotonic time (never jumps).
class IClock {
 public:
  virtual ~IClock() = default;
  virtual uint32_t epochSeconds() const = 0;  // 0 = wall time not known yet
  virtual uint32_t monotonicMs() const = 0;
};

// Key/blob store (NVS on the device, a map in tests).
class IStore {
 public:
  virtual ~IStore() = default;
  virtual bool read(const char* key, void* buf, size_t len) = 0;  // false if missing or wrong size
  virtual bool write(const char* key, const void* buf, size_t len) = 0;
  virtual bool erase(const char* key) = 0;
};

class IRng {
 public:
  virtual ~IRng() = default;
  virtual uint32_t next() = 0;
  // Uniform in [0, bound) without modulo bias. bound 0 returns 0.
  uint32_t below(uint32_t bound);
};

enum class Cue : uint8_t { None, Chirp, Happy, Sad, Call, Eat, Wash, Sleep, Wake, Evolve };

class ISound {
 public:
  virtual ~ISound() = default;
  virtual void play(Cue cue) = 0;
  virtual void stop() = 0;
  virtual bool busy() const = 0;
};

// Mood light: backend 1 = green LED on GPIO22 (colour ignored), backend 2 = RGB LED on GPIO26.
struct Rgb {
  uint8_t r, g, b;
};

class MoodLight {
 public:
  virtual ~MoodLight() = default;
  // pulsePeriodMs 0 = steady.
  virtual void setMood(Rgb colour, uint16_t pulsePeriodMs) = 0;
  virtual void off() = 0;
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
