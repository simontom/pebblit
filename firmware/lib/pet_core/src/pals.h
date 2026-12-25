// What the board remembers of its visits (Feature 7): the day of the last supper that was paid. It has its own
// NVS key, because unplugging the board belongs to visiting and nothing about friends belongs in the pet's save.
#pragma once
#include <cstddef>
#include <cstdint>

namespace pet {

struct Pals {
  uint32_t supperKey = 0;  // Pet::dayKey() of that day, 0 = no supper yet
};

// NVS record: [version 1][reserved 0][supperKey u32, little-endian]. Append only: the longer record of a later
// firmware is read too, so whoever reads the key from NVS needs room for more than kPalsBytes.
constexpr size_t kPalsBytes = 6;
size_t encodePals(const Pals& pals, uint8_t* out, size_t cap);  // 0 when it does not fit
bool decodePals(const uint8_t* data, size_t len, Pals& out);    // false: `out` says "no supper yet"

}  // namespace pet
