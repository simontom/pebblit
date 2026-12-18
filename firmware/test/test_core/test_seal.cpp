// Feature 5b: SHA-256 / HMAC vectors, sealed request/response protocol and pairing-key text.
// The golden request/response hex is produced by the independent Python reference (tools/seal_ref.py)
// and pinned again in tools/portal_js_test.mjs for the page script.
#include <unity.h>

#include <cstdio>
#include <cstring>
#include <string>

#include "core_suites.h"
#include "pair_key.h"
#include "seal.h"
#include "sha256.h"

namespace {

std::string hex(const uint8_t* p, size_t n) {
  std::string s;
  char b[3];
  for (size_t i = 0; i < n; ++i) {
    std::snprintf(b, sizeof(b), "%02x", p[i]);
    s += b;
  }
  return s;
}

std::string sha(const std::string& m) {
  pet::Sha256 h;
  h.update(m.data(), m.size());
  uint8_t d[32];
  h.finish(d);
  return hex(d, 32);
}

void test_sha256_fips_vectors() {
  TEST_ASSERT_EQUAL_STRING("e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855", sha("").c_str());
  TEST_ASSERT_EQUAL_STRING("ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad", sha("abc").c_str());
  TEST_ASSERT_EQUAL_STRING("248d6a61d20638b8e5c026930c3e6039a33ce45964ff2167f6ecedd419db06c1",
                           sha("abcdbcdecdefdefgefghfghighijhijkijkljklmklmnlmnomnopnopq").c_str());
  pet::Sha256 h;  // one million 'a', fed in uneven pieces
  std::string chunk(997, 'a');
  size_t left = 1000000;
  while (left) {
    size_t n = left < chunk.size() ? left : chunk.size();
    h.update(chunk.data(), n);
    left -= n;
  }
  uint8_t d[32];
  h.finish(d);
  TEST_ASSERT_EQUAL_STRING("cdc76e5c9914fb9281a1c7e284d73e67f1809a48a497200e046d39ccc7112cd0", hex(d, 32).c_str());
}

void test_hmac_rfc4231_vectors() {
  uint8_t key[131], out[32];
  std::memset(key, 0x0b, 20);
  pet::hmacSha256(key, 20, "Hi There", 8, out);
  TEST_ASSERT_EQUAL_STRING("b0344c61d8db38535ca8afceaf0bf12b881dc200c9833da726e9376c2e32cff7", hex(out, 32).c_str());
  pet::hmacSha256(reinterpret_cast<const uint8_t*>("Jefe"), 4, "what do ya want for nothing?", 28, out);
  TEST_ASSERT_EQUAL_STRING("5bdcc146bf60754e6a042426089575c75a003f089d2739839dec58b964ec3843", hex(out, 32).c_str());
  std::memset(key, 0xaa, sizeof(key));  // case 6: key longer than the block
  const char* m = "Test Using Larger Than Block-Size Key - Hash Key First";
  pet::hmacSha256(key, sizeof(key), m, std::strlen(m), out);
  TEST_ASSERT_EQUAL_STRING("60e431591ee0b67f0d8a26aacbf5b77f8e0bc6213728c5140546040f0ee37f54", hex(out, 32).c_str());
}

const uint8_t kKey[10] = {1, 2, 3, 4, 5, 6, 7, 8, 9, 10};
const uint8_t kNonce[12] = {0xa0, 0xa1, 0xa2, 0xa3, 0xa4, 0xa5, 0xa6, 0xa7, 0xa8, 0xa9, 0xaa, 0xab};
const char kInner[] = "/wifi/add\nssid=Home&pass=secret+pass";
const char kGoldenReq[] =
    "01a0a1a2a3a4a5a6a7a8a9aaab00000007ad6b06472e4588979a3b60edb22a9c3e3986fac21b616a4b1eed8d9bc015231975"
    "adf0482bda45c1c51443d89484889f2e1d5e3e43ce7fe32135b650f54a2ba366bb8cc5f499b10707d53fcbb23218c80c9a53"
    "90c66e4d4499dd5f0d4d4603f6cecf19af51c2cd2d6fa4f2d3ad67ea0a16200806e4e1b7bbf1990e36d9ecd51240b8fcc9ac"
    "d84a8213d68b8231de1202";

void test_seal_golden_request_and_open() {
  pet::SealKeys k;
  k.derive(kKey, sizeof(kKey));
  TEST_ASSERT_EQUAL_STRING("26528bee493cc5c826b75439b4c54c771d1e413cd6d101d3a3e9775037f4296e",
                           hex(k.encQ, 32).c_str());
  uint8_t buf[400];
  size_t n = pet::sealRequest(k, kNonce, 7, kInner, std::strlen(kInner), buf, sizeof(buf));
  TEST_ASSERT_EQUAL(pet::kSealHeader + 128 + pet::kSealTag, n);  // padded to one 128-byte bucket
  TEST_ASSERT_EQUAL_STRING(kGoldenReq, hex(buf, n).c_str());
  pet::OpenedRequest r;
  TEST_ASSERT_EQUAL(int(pet::SealOpen::Ok), int(pet::openRequest(k, buf, n, 6, r)));
  TEST_ASSERT_EQUAL_UINT32(7, r.ctr);
  TEST_ASSERT_EQUAL_STRING(kInner, r.inner);
  TEST_ASSERT_EQUAL(std::strlen(kInner), r.innerLen);
}

void test_seal_rejects_tamper_replay_and_junk() {
  pet::SealKeys k;
  k.derive(kKey, sizeof(kKey));
  uint8_t buf[400];
  pet::OpenedRequest r;
  size_t n = pet::sealRequest(k, kNonce, 7, kInner, std::strlen(kInner), buf, sizeof(buf));
  TEST_ASSERT_EQUAL(int(pet::SealOpen::Stale), int(pet::openRequest(k, buf, n, 7, r)));  // replay
  for (size_t i : {size_t(0), size_t(5), size_t(14), size_t(40), n - 1}) {
    pet::sealRequest(k, kNonce, 7, kInner, std::strlen(kInner), buf, sizeof(buf));
    buf[i] ^= 0x01;
    pet::SealOpen want = i == 0 ? pet::SealOpen::Malformed : pet::SealOpen::BadTag;
    TEST_ASSERT_EQUAL(int(want), int(pet::openRequest(k, buf, n, 0, r)));
  }
  pet::sealRequest(k, kNonce, 7, kInner, std::strlen(kInner), buf, sizeof(buf));
  TEST_ASSERT_EQUAL(int(pet::SealOpen::Malformed), int(pet::openRequest(k, buf, n - 1, 0, r)));  // not a bucket
  TEST_ASSERT_EQUAL(int(pet::SealOpen::Malformed), int(pet::openRequest(k, buf, 20, 0, r)));
  pet::SealKeys other;
  uint8_t otherKey[10] = {9};
  other.derive(otherKey, sizeof(otherKey));
  TEST_ASSERT_EQUAL(int(pet::SealOpen::BadTag), int(pet::openRequest(other, buf, n, 0, r)));
}

void test_seal_request_sizes_hide_lengths() {
  pet::SealKeys k;
  k.derive(kKey, sizeof(kKey));
  uint8_t buf[2000];
  pet::OpenedRequest r;
  std::string a(10, 'x'), b(126, 'y'), c(127, 'z');
  size_t na = pet::sealRequest(k, kNonce, 1, a.data(), a.size(), buf, sizeof(buf));
  size_t nb = pet::sealRequest(k, kNonce, 1, b.data(), b.size(), buf, sizeof(buf));
  size_t nc = pet::sealRequest(k, kNonce, 1, c.data(), c.size(), buf, sizeof(buf));
  TEST_ASSERT_EQUAL(na, nb);
  TEST_ASSERT_EQUAL(nb + 128, nc);
  TEST_ASSERT_EQUAL(int(pet::SealOpen::Ok), int(pet::openRequest(k, buf, nc, 0, r)));
  TEST_ASSERT_EQUAL(c.size(), r.innerLen);
  TEST_ASSERT_EQUAL(0, pet::sealRequest(k, kNonce, 1, c.data(), c.size(), buf, 100));  // no room
}

void test_seal_response_golden_and_streaming() {
  pet::SealKeys k;
  k.derive(kKey, sizeof(kKey));
  uint8_t req[400];
  size_t n = pet::sealRequest(k, kNonce, 7, kInner, std::strlen(kInner), req, sizeof(req));
  pet::OpenedRequest r;
  TEST_ASSERT_EQUAL(int(pet::SealOpen::Ok), int(pet::openRequest(k, req, n, 0, r)));
  uint8_t out[1200];
  size_t len = 0;
  pet::ResponseSealer s;
  s.begin(k, r, 0, out);
  len = 1;
  const char* parts[] = {"<p>", "ok</p>"};  // streamed in pieces
  for (const char* p : parts) {
    std::memcpy(out + len, p, std::strlen(p));
    s.write(out + len, std::strlen(p));
    len += std::strlen(p);
  }
  len += s.finish(out + len, sizeof(out) - len);
  TEST_ASSERT_EQUAL(528, len);
  TEST_ASSERT_EQUAL_STRING("f4fc862485997ae32b20672af8f1f8de", hex(out, 16).c_str());
  TEST_ASSERT_EQUAL_STRING("96143b9680901575fbb034cc783d8acf", hex(out + len - 16, 16).c_str());
  uint8_t status = 0;
  const uint8_t* content = nullptr;
  size_t clen = 0;
  TEST_ASSERT_TRUE(pet::openResponse(k, r, out, len, status, content, clen));
  TEST_ASSERT_EQUAL_UINT8(0, status);
  TEST_ASSERT_EQUAL(9, clen);
  TEST_ASSERT_EQUAL_MEMORY("<p>ok</p>", content, 9);
}

void test_seal_response_rejects_tamper_and_bucket_edges() {
  pet::SealKeys k;
  k.derive(kKey, sizeof(kKey));
  pet::OpenedRequest r;
  std::memcpy(r.nonce, kNonce, sizeof(kNonce));
  static uint8_t out[1200];
  for (size_t content : {size_t(0), size_t(507), size_t(508)}) {
    pet::ResponseSealer s;
    s.begin(k, r, 4, out);
    std::memset(out + 1, 'q', content);
    s.write(out + 1, content);
    size_t len = 1 + content + s.finish(out + 1 + content, sizeof(out) - 1 - content);
    TEST_ASSERT_EQUAL(content == 508 ? 1024 + 16 : 512 + 16, len);
    uint8_t st = 0;
    const uint8_t* c = nullptr;
    size_t cl = 0;
    out[len / 2] ^= 0x80;
    TEST_ASSERT_FALSE(pet::openResponse(k, r, out, len, st, c, cl));
    out[len / 2] ^= 0x80;
    TEST_ASSERT_TRUE(pet::openResponse(k, r, out, len, st, c, cl));
    TEST_ASSERT_EQUAL(content, cl);
    TEST_ASSERT_EQUAL_UINT8(4, st);
  }
  pet::ResponseSealer s;
  s.begin(k, r, 200, out);
  TEST_ASSERT_EQUAL(0, s.finish(out, 10));  // caller's buffer too small
}

void test_pair_key_text_and_payloads() {
  char text[17];
  pet::encodePairKey(kKey, text);
  TEST_ASSERT_EQUAL_STRING("041061050R3GG28A", text);
  uint8_t back[10];
  TEST_ASSERT_TRUE(pet::decodePairKey("041o-61o5 0r3g-g28a", back));  // case, dashes, O->0
  TEST_ASSERT_EQUAL_MEMORY(kKey, back, 10);
  TEST_ASSERT_FALSE(pet::decodePairKey("041061050R3GG28", back));    // 15
  TEST_ASSERT_FALSE(pet::decodePairKey("041061050R3GG28AA", back));  // 17
  TEST_ASSERT_FALSE(pet::decodePairKey("041061050R3GG28U", back));   // U not in the alphabet
  TEST_ASSERT_FALSE(pet::decodePairKey(nullptr, back));
  char url[64];
  TEST_ASSERT_TRUE(pet::portalUrl("192.168.100.200", text, url, sizeof(url)));
  TEST_ASSERT_EQUAL_STRING("http://192.168.100.200/#041061050R3GG28A", url);
  TEST_ASSERT_TRUE(std::strlen(url) <= 42);  // QR version 3, byte mode, ECC M
  TEST_ASSERT_FALSE(pet::portalUrl("192.168.100.200", text, url, 30));
  char wifi[96];
  TEST_ASSERT_TRUE(pet::wifiJoinText("Pebblit-portal", "a;b:c", wifi, sizeof(wifi)));
  TEST_ASSERT_EQUAL_STRING("WIFI:T:WPA;S:Pebblit-portal;P:a\\;b\\:c;;", wifi);
  TEST_ASSERT_FALSE(pet::wifiJoinText("Pebblit-portal", "12345678", wifi, 20));
  TEST_ASSERT_EQUAL_STRING("", wifi);
}

// An authentic request whose length prefix is wrong, and the exact-fit boundary.
void test_seal_length_prefix_edges() {
  pet::SealKeys k;
  k.derive(kKey, sizeof(kKey));
  uint8_t buf[400];
  pet::OpenedRequest r;
  std::string fit(126, 'f');  // 126 + 2 = 128: the inner fills the bucket, NUL lands on the tag
  size_t n = pet::sealRequest(k, kNonce, 3, fit.data(), fit.size(), buf, sizeof(buf));
  TEST_ASSERT_EQUAL(pet::kSealHeader + 128 + pet::kSealTag, n);
  TEST_ASSERT_EQUAL(int(pet::SealOpen::Ok), int(pet::openRequest(k, buf, n, 0, r)));
  TEST_ASSERT_EQUAL(126, r.innerLen);
  TEST_ASSERT_EQUAL(126, std::strlen(r.inner));
  // Forge a prefix of 127 (> body - 2) with a valid tag: the sender has the key but lies about the length.
  n = pet::sealRequest(k, kNonce, 4, fit.data(), fit.size(), buf, sizeof(buf));
  pet::Keystream ks(k.encQ, kNonce);
  uint8_t* p = buf + pet::kSealHeader;
  ks.apply(p, 128);  // decrypt
  p[1] = 127;
  pet::Keystream ks2(k.encQ, kNonce);
  ks2.apply(p, 128);  // re-encrypt
  uint8_t tag[32];
  pet::HmacSha256 h(k.mac, sizeof(k.mac));
  h.update("Q", 1);
  h.update(buf, n - pet::kSealTag);
  h.finish(tag);
  std::memcpy(buf + n - pet::kSealTag, tag, pet::kSealTag);
  TEST_ASSERT_EQUAL(int(pet::SealOpen::Malformed), int(pet::openRequest(k, buf, n, 0, r)));
}

void test_open_response_rejects_long_length_field() {
  pet::SealKeys k;
  k.derive(kKey, sizeof(kKey));
  pet::OpenedRequest r;
  std::memcpy(r.nonce, kNonce, sizeof(kNonce));
  uint8_t out[600];
  pet::ResponseSealer s;
  s.begin(k, r, 0, out);
  size_t len = 1 + s.finish(out + 1, sizeof(out) - 1);
  TEST_ASSERT_EQUAL(528, len);
  // Rewrite the length field to 600 (> body) and re-MAC, as a key holder could: still refused.
  pet::Keystream ks(k.encR, kNonce);
  ks.apply(out, 512);
  out[510] = 0x02;
  out[511] = 0x58;
  pet::Keystream ks2(k.encR, kNonce);
  ks2.apply(out, 512);
  uint8_t tag[32];
  pet::HmacSha256 h(k.mac, sizeof(k.mac));
  h.update("R", 1);
  h.update(r.tag, pet::kSealTag);
  h.update(out, 512);
  h.finish(tag);
  std::memcpy(out + 512, tag, pet::kSealTag);
  uint8_t st = 0;
  const uint8_t* c = nullptr;
  size_t cl = 0;
  TEST_ASSERT_FALSE(pet::openResponse(k, r, out, len, st, c, cl));
}

}  // namespace

void run_seal_tests() {
  UnitySetTestFile(__FILE__);
  RUN_TEST(test_sha256_fips_vectors);
  RUN_TEST(test_hmac_rfc4231_vectors);
  RUN_TEST(test_seal_golden_request_and_open);
  RUN_TEST(test_seal_rejects_tamper_replay_and_junk);
  RUN_TEST(test_seal_request_sizes_hide_lengths);
  RUN_TEST(test_seal_response_golden_and_streaming);
  RUN_TEST(test_seal_response_rejects_tamper_and_bucket_edges);
  RUN_TEST(test_pair_key_text_and_payloads);
  RUN_TEST(test_seal_length_prefix_edges);
  RUN_TEST(test_open_response_rejects_long_length_field);
}
