// The timing of a pet's glow motif: five steps of colour, each ended by a short dip. Pure C++17.
#pragma once
#include <cstdint>

#include "party_wire.h"
#include "pet.h"

namespace pet {

constexpr uint32_t kMotifUnitMs = 100, kMotifDipMs = 60;

struct MotifGlow {
  bool on = false;  // false: the motif is over
  uint8_t colour = 0;
  bool dip = false;  // darker for a moment before the next step
};

constexpr MotifGlow motifAt(const Pet::MotifStep (&motif)[kMotifSteps], uint32_t sinceStartMs) {
  uint32_t left = sinceStartMs;
  for (const Pet::MotifStep& step : motif) {
    const uint32_t length = step.len * kMotifUnitMs;
    if (left < length) return {true, step.colour, left + kMotifDipMs >= length};
    left -= length;
  }
  return {};
}

}  // namespace pet
