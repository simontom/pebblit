#include "pcg32.h"

namespace pet {

void Pcg32::seed_(uint64_t seed, uint64_t seq) {
  state_ = 0u;
  inc_ = (seq << 1u) | 1u;
  step();
  state_ += seed;
  step();
}

uint32_t Pcg32::step() {
  uint64_t old = state_;
  state_ = old * 6364136223846793005ULL + inc_;
  uint32_t xorshifted = static_cast<uint32_t>(((old >> 18u) ^ old) >> 27u);
  uint32_t rot = static_cast<uint32_t>(old >> 59u);
  return (xorshifted >> rot) | (xorshifted << ((32u - rot) & 31u));
}

uint32_t Pcg32::next() { return step(); }

uint32_t IRng::below(uint32_t bound) {
  if (bound == 0) return 0;
  uint32_t threshold = (0u - bound) % bound;  // rejection sampling, no modulo bias
  for (;;) {
    uint32_t r = next();
    if (r >= threshold) return r % bound;
  }
}

}  // namespace pet
