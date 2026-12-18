// Sealed phone-portal messages (Feature 5b): encrypt-then-MAC with HMAC-SHA256 only, so the pairing key,
// WiFi passwords and pet data never cross the network in clear. The page script (ui/portal_script.cpp)
// is the twin of this file; both are pinned by the same test vectors.
//
// Keys from the 10-byte pairing key K: encQ/encR/mac = HMAC(K, "pebblit/v1/enc-q" | "/enc-r" | "/mac").
// Keystream block i = HMAC(enc, nonce(12) || be32(i)).
// Request  = 0x01 || nonce(12, random) || ctr(be32) || C || tag(16)
//            P = be16(len) || "path\ninner form" || zero pad to a multiple of 128; C = P ^ ks(encQ, nonce)
//            tag = HMAC(mac, "Q" || all preceding bytes)[0:16]
// Response = C' || tag'(16), C' = P' ^ ks(encR, request nonce), tag' = HMAC(mac, "R" || request tag || C')
//            P' = status(1) || content || zero pad || be32(content length); |P'| a multiple of 512.
#pragma once

#include <cstddef>
#include <cstdint>

#include "sha256.h"

namespace pet {

constexpr size_t kPairKeyBytes = 10;  // 80 bits
constexpr size_t kSealNonce = 12;
constexpr size_t kSealTag = 16;
constexpr size_t kSealHeader = 1 + kSealNonce + 4;
constexpr size_t kSealReqPad = 128;
constexpr size_t kSealRespPad = 512;
constexpr uint8_t kSealVersion = 1;

struct SealKeys {
  uint8_t encQ[32] = {}, encR[32] = {}, mac[32] = {};
  void derive(const uint8_t* key, size_t n);
  void wipe();
};

// HMAC-SHA256 counter-mode keystream; apply() XORs in place and may be called in pieces.
class Keystream {
 public:
  Keystream() = default;
  Keystream(const uint8_t key[32], const uint8_t nonce[kSealNonce]) { init(key, nonce); }
  ~Keystream();
  void init(const uint8_t key[32], const uint8_t nonce[kSealNonce]);
  void apply(uint8_t* p, size_t n);

 private:
  uint8_t key_[32] = {};
  uint8_t nonce_[kSealNonce] = {};
  uint8_t block_[32] = {};
  uint32_t index_ = 0;
  size_t used_ = 32;
};

enum class SealOpen : uint8_t { Ok, Malformed, BadTag, Stale };

struct OpenedRequest {
  uint32_t ctr = 0;
  uint8_t nonce[kSealNonce] = {};
  uint8_t tag[kSealTag] = {};
  char* inner = nullptr;  // NUL-terminated, inside the caller's buffer
  size_t innerLen = 0;
};

// Checks the tag (constant time) before anything else, then the counter (must exceed lastCtr), then
// decrypts in place. Stale = authentic but replayed / out of order.
SealOpen openRequest(const SealKeys& k, uint8_t* buf, size_t len, uint32_t lastCtr, OpenedRequest& out);

// Client side (page script twin; used by tests and the PC test client): returns bytes written or 0.
size_t sealRequest(const SealKeys& k, const uint8_t nonce[kSealNonce], uint32_t ctr, const char* inner,
                   size_t innerLen, uint8_t* out, size_t cap);

// Streams a sealed response: begin, write content in any pieces (encrypted in place), then finish.
class ResponseSealer {
 public:
  static constexpr size_t kFinishMax = kSealRespPad + 4 + kSealTag;  // pad + length + tag
  // Writes the sealed status byte to *statusOut (the response's first byte).
  void begin(const SealKeys& k, const OpenedRequest& req, uint8_t status, uint8_t* statusOut);
  void write(uint8_t* p, size_t n);         // encrypts content in place
  size_t finish(uint8_t* out, size_t cap);  // pad + length + tag; returns bytes or 0 if cap too small

 private:
  void seal(uint8_t* p, size_t n);
  Keystream ks_;
  HmacSha256 mac_;
  uint32_t content_ = 0;
  uint32_t total_ = 0;
};

// Client side mirror for tests: verifies and decrypts a whole response in place.
bool openResponse(const SealKeys& k, const OpenedRequest& req, uint8_t* buf, size_t len, uint8_t& status,
                  const uint8_t*& content, size_t& contentLen);

}  // namespace pet
