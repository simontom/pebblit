// Small integer helpers shared by the motion detectors (motion.cpp, motion_tap.cpp). Internal header.
#pragma once
#include <cstdint>

namespace pet {
namespace motion_math {

inline int32_t isqrt(uint32_t v) {
  uint32_t r = 0, b = 1u << 30;
  while (b > v) b >>= 2;
  while (b) {
    if (v >= r + b) {
      v -= r + b;
      r = (r >> 1) + b;
    } else {
      r >>= 1;
    }
    b >>= 2;
  }
  return int32_t(r);
}

inline uint32_t makeDeadline(uint32_t now, uint32_t ms) {  // never 0: 0 means "no deadline"
  uint32_t u = now + ms;
  return u ? u : 1u;
}

}  // namespace motion_math
}  // namespace pet
