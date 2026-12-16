// PCG32 (O'Neill, pcg-random.org, XSH-RR 64/32). Deterministic: the same seed gives the same pet.
#pragma once
#include <cstdint>

#include "pet_interfaces.h"

namespace pet {

class Pcg32 : public IRng {
 public:
  Pcg32(uint64_t seed = 0x853c49e6748fea9bULL, uint64_t seq = 0xda3e39cb94b95bdbULL) { seed_(seed, seq); }
  void seed_(uint64_t seed, uint64_t seq);
  uint32_t next() override;
  uint64_t state() const { return state_; }  // saved in PetState::rngState
  uint64_t inc() const { return inc_; }
  void restore(uint64_t state, uint64_t inc) { state_ = state; inc_ = inc | 1u; }

 private:
  uint32_t step();
  uint64_t state_ = 0, inc_ = 1;
};

}  // namespace pet
