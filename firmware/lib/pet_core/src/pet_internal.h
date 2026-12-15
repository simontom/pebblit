// Internal helpers shared across pet_core domain translation units.
#pragma once
#include <cstdint>

#include "pet.h"

namespace pet::detail {

// Decay accumulators count in 1/32 minute: awake = 32/min, half rate = 16, bedtime = 12 (3/8), Sniffles x1.25.
constexpr uint16_t kUnit = 32;
constexpr uint16_t kBedtimeUnit = kUnit * 3 / 8;

inline uint8_t clampAdd(uint8_t v, int d, int hi = 100) {
  int r = int(v) + d;
  if (r < 0) r = 0;
  if (r > hi) r = hi;
  return uint8_t(r);
}

inline Reaction blocked(const PetState& s) {
  if (s.dormant) return Reaction::Dormant;
  if (s.sleep != Sleep::Awake) return Reaction::Asleep;
  return Reaction::Ok;
}

}  // namespace pet::detail
