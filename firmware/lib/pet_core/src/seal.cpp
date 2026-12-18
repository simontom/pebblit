#include "seal.h"

#include <cstring>

namespace pet {
namespace {

void putBe32(uint8_t* p, uint32_t v) {
  p[0] = uint8_t(v >> 24);
  p[1] = uint8_t(v >> 16);
  p[2] = uint8_t(v >> 8);
  p[3] = uint8_t(v);
}

uint32_t getBe32(const uint8_t* p) {
  return uint32_t(p[0]) << 24 | uint32_t(p[1]) << 16 | uint32_t(p[2]) << 8 | p[3];
}

void requestTag(const SealKeys& k, const uint8_t* msg, size_t n, uint8_t tag[kSealTag]) {
  HmacSha256 h(k.mac, sizeof(k.mac));
  h.update("Q", 1);
  h.update(msg, n);
  uint8_t full[Sha256::kDigest];
  h.finish(full);
  std::memcpy(tag, full, kSealTag);
  secureWipe(full, sizeof(full));
}

}  // namespace

void SealKeys::derive(const uint8_t* key, size_t n) {
  static const char kQ[] = "pebblit/v1/enc-q", kR[] = "pebblit/v1/enc-r", kM[] = "pebblit/v1/mac";
  hmacSha256(key, n, kQ, sizeof(kQ) - 1, encQ);
  hmacSha256(key, n, kR, sizeof(kR) - 1, encR);
  hmacSha256(key, n, kM, sizeof(kM) - 1, mac);
}

void SealKeys::wipe() {
  secureWipe(encQ, sizeof(encQ));
  secureWipe(encR, sizeof(encR));
  secureWipe(mac, sizeof(mac));
}

void Keystream::init(const uint8_t key[32], const uint8_t nonce[kSealNonce]) {
  std::memcpy(key_, key, sizeof(key_));
  std::memcpy(nonce_, nonce, sizeof(nonce_));
  index_ = 0;
  used_ = sizeof(block_);
}

Keystream::~Keystream() {
  secureWipe(key_, sizeof(key_));
  secureWipe(block_, sizeof(block_));
}

void Keystream::apply(uint8_t* p, size_t n) {
  for (size_t i = 0; i < n; ++i) {
    if (used_ == sizeof(block_)) {
      uint8_t in[kSealNonce + 4];
      std::memcpy(in, nonce_, kSealNonce);
      putBe32(in + kSealNonce, index_++);
      hmacSha256(key_, sizeof(key_), in, sizeof(in), block_);
      used_ = 0;
    }
    p[i] ^= block_[used_++];
  }
}

SealOpen openRequest(const SealKeys& k, uint8_t* buf, size_t len, uint32_t lastCtr, OpenedRequest& out) {
  size_t body = len >= kSealHeader + kSealTag ? len - kSealHeader - kSealTag : 0;
  if (!buf || !body || body % kSealReqPad || buf[0] != kSealVersion) return SealOpen::Malformed;
  uint8_t tag[kSealTag];
  requestTag(k, buf, len - kSealTag, tag);
  bool ok = ctEqual(tag, buf + len - kSealTag, kSealTag);
  secureWipe(tag, sizeof(tag));
  if (!ok) return SealOpen::BadTag;
  uint32_t ctr = getBe32(buf + 1 + kSealNonce);
  if (ctr <= lastCtr) return SealOpen::Stale;
  out.ctr = ctr;
  std::memcpy(out.nonce, buf + 1, kSealNonce);
  std::memcpy(out.tag, buf + len - kSealTag, kSealTag);
  uint8_t* p = buf + kSealHeader;
  Keystream ks(k.encQ, out.nonce);
  ks.apply(p, body);
  size_t inner = size_t(p[0]) << 8 | p[1];
  if (inner + 2 > body) return SealOpen::Malformed;
  p[2 + inner] = 0;  // inside the padding or over the (already copied) tag
  out.inner = reinterpret_cast<char*>(p + 2);
  out.innerLen = inner;
  return SealOpen::Ok;
}

size_t sealRequest(const SealKeys& k, const uint8_t nonce[kSealNonce], uint32_t ctr, const char* inner,
                   size_t innerLen, uint8_t* out, size_t cap) {
  if (innerLen > 0xffff) return 0;
  size_t body = (innerLen + 2 + kSealReqPad - 1) / kSealReqPad * kSealReqPad;
  size_t len = kSealHeader + body + kSealTag;
  if (!out || len > cap) return 0;
  out[0] = kSealVersion;
  std::memcpy(out + 1, nonce, kSealNonce);
  putBe32(out + 1 + kSealNonce, ctr);
  uint8_t* p = out + kSealHeader;
  std::memset(p, 0, body);
  p[0] = uint8_t(innerLen >> 8);
  p[1] = uint8_t(innerLen);
  if (innerLen) std::memcpy(p + 2, inner, innerLen);
  Keystream ks(k.encQ, nonce);
  ks.apply(p, body);
  requestTag(k, out, len - kSealTag, out + len - kSealTag);
  return len;
}

void ResponseSealer::begin(const SealKeys& k, const OpenedRequest& req, uint8_t status, uint8_t* statusOut) {
  ks_.init(k.encR, req.nonce);
  mac_.init(k.mac, sizeof(k.mac));
  mac_.update("R", 1);
  mac_.update(req.tag, kSealTag);
  content_ = 0;
  total_ = 0;
  *statusOut = status;
  seal(statusOut, 1);
}

void ResponseSealer::seal(uint8_t* p, size_t n) {
  ks_.apply(p, n);
  mac_.update(p, n);
  total_ += uint32_t(n);
}

void ResponseSealer::write(uint8_t* p, size_t n) {
  seal(p, n);
  content_ += uint32_t(n);
}

size_t ResponseSealer::finish(uint8_t* out, size_t cap) {
  size_t pad = (kSealRespPad - (total_ + 4) % kSealRespPad) % kSealRespPad;
  size_t n = pad + 4 + kSealTag;
  if (!out || n > cap) return 0;
  std::memset(out, 0, pad);
  putBe32(out + pad, content_);
  seal(out, pad + 4);
  uint8_t full[Sha256::kDigest];
  mac_.finish(full);
  std::memcpy(out + pad + 4, full, kSealTag);
  secureWipe(full, sizeof(full));
  return n;
}

bool openResponse(const SealKeys& k, const OpenedRequest& req, uint8_t* buf, size_t len, uint8_t& status,
                  const uint8_t*& content, size_t& contentLen) {
  if (!buf || len < kSealTag + kSealRespPad || (len - kSealTag) % kSealRespPad) return false;
  size_t body = len - kSealTag;
  HmacSha256 h(k.mac, sizeof(k.mac));
  h.update("R", 1);
  h.update(req.tag, kSealTag);
  h.update(buf, body);
  uint8_t full[Sha256::kDigest];
  h.finish(full);
  bool ok = ctEqual(full, buf + body, kSealTag);
  secureWipe(full, sizeof(full));
  if (!ok) return false;
  Keystream ks(k.encR, req.nonce);
  ks.apply(buf, body);
  uint32_t n = getBe32(buf + body - 4);
  if (size_t(n) + 5 > body) return false;
  status = buf[0];
  content = buf + 1;
  contentLen = n;
  return true;
}

}  // namespace pet
