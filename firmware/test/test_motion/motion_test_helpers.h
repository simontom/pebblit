// Shared by the motion suites: feeding samples and synthetic knocks.
#pragma once

#include "motion.h"

using pet::Motion;
using pet::MotionGestures;

// Default cal: tilt = +x is right, up = +z.
inline Motion feed(MotionGestures& g, uint32_t& t, uint32_t ms, int16_t x, int16_t y, int16_t z) {
  Motion last = Motion::None;
  for (uint32_t e = 0; e < ms; e += 20, t += 20) {
    Motion m = g.update(t, x, y, z);
    if (m != Motion::None) last = m;
  }
  return last;
}

inline pet::ImuCal defaultValidCal() {
  pet::ImuCal c;
  c.valid = true;
  return c;
}

inline Motion feedDoubleTap(MotionGestures& g, uint32_t& t, int16_t bx, int16_t by, int16_t bz,
                            int16_t dx, int16_t dy, int16_t dz, uint32_t gapMs = 200) {
  Motion got = Motion::None;
  auto step = [&](uint32_t ms, int16_t x, int16_t y, int16_t z) {
    Motion m = feed(g, t, ms, x, y, z);
    if (m != Motion::None) got = m;
  };
  step(40, int16_t(bx + dx), int16_t(by + dy), int16_t(bz + dz));
  step(gapMs, bx, by, bz);
  step(40, int16_t(bx + dx), int16_t(by + dy), int16_t(bz + dz));
  step(560, bx, by, bz);  // the pat is confirmed once no third jolt follows (500 ms)
  return got;
}
