#pragma once
#include <cstddef>
#include <cstdint>

namespace pet {

// Where a session sends its frames: the radio of the board, or a simulated one.
class IPartyAir {
 public:
  virtual ~IPartyAir() = default;
  virtual void send(const uint8_t* data, size_t len) = 0;
};

}  // namespace pet
