#include "pals.h"

namespace pet {

namespace {

constexpr uint8_t kVersion = 1;

}  // namespace

size_t encodePals(const Pals& pals, uint8_t* out, size_t cap) {
  if (!out || cap < kPalsBytes) return 0;
  out[0] = kVersion;
  out[1] = 0;
  for (int i = 0; i < 4; ++i) out[2 + i] = uint8_t(pals.supperKey >> (8 * i));
  return kPalsBytes;
}

bool decodePals(const uint8_t* data, size_t len, Pals& out) {
  out = {};
  if (!data || len < kPalsBytes || data[0] != kVersion) return false;
  for (int i = 0; i < 4; ++i) out.supperKey |= uint32_t(data[2 + i]) << (8 * i);
  return true;
}

}  // namespace pet
