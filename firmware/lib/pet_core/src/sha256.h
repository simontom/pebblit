// SHA-256 (FIPS 180-4) and HMAC-SHA256 (RFC 2104). Pure C++17; the phone portal's only primitive.
#pragma once

#include <cstddef>
#include <cstdint>

namespace pet {

class Sha256 {
 public:
  static constexpr size_t kDigest = 32;
  static constexpr size_t kBlock = 64;
  Sha256() { reset(); }
  void reset();
  void update(const void* data, size_t n);
  void finish(uint8_t out[kDigest]);  // the object must be reset() before reuse

 private:
  void compress(const uint8_t* block);
  uint32_t h_[8] = {};
  uint8_t buf_[kBlock] = {};
  uint64_t bits_ = 0;
  size_t used_ = 0;
};

// Incremental HMAC-SHA256.
class HmacSha256 {
 public:
  HmacSha256() = default;
  HmacSha256(const uint8_t* key, size_t keyLen) { init(key, keyLen); }
  void init(const uint8_t* key, size_t keyLen);
  ~HmacSha256();
  void update(const void* data, size_t n) { inner_.update(data, n); }
  void finish(uint8_t out[Sha256::kDigest]);

 private:
  Sha256 inner_;
  uint8_t okey_[Sha256::kBlock] = {};
};

void hmacSha256(const uint8_t* key, size_t keyLen, const void* msg, size_t n, uint8_t out[Sha256::kDigest]);

// Constant-time byte compare (no early exit).
bool ctEqual(const uint8_t* a, const uint8_t* b, size_t n);

// Overwrite that the optimizer may not drop.
void secureWipe(void* p, size_t n);

}  // namespace pet
