#include "pair_key.h"

#include <cstdio>
#include <cstring>

namespace pet {
namespace {

const char kAlphabet[] = "0123456789ABCDEFGHJKMNPQRSTVWXYZ";

int symbolValue(char c) {
  if (c >= 'a' && c <= 'z') c = char(c - 'a' + 'A');
  if (c == 'O') c = '0';
  if (c == 'I' || c == 'L') c = '1';
  const char* p = c ? std::strchr(kAlphabet, c) : nullptr;
  return p ? int(p - kAlphabet) : -1;
}

bool appendEscaped(const char* s, char* out, size_t cap, size_t& n) {
  for (; s && *s; ++s) {
    bool esc = std::strchr("\\;,:\"", *s) != nullptr;
    if (n + (esc ? 2 : 1) >= cap) return false;
    if (esc) out[n++] = '\\';
    out[n++] = *s;
  }
  return true;
}

bool appendText(const char* s, char* out, size_t cap, size_t& n) {
  size_t len = std::strlen(s);
  if (n + len >= cap) return false;
  std::memcpy(out + n, s, len);
  n += len;
  return true;
}

}  // namespace

void encodePairKey(const uint8_t key[kPairKeyBytes], char out[kPairKeyChars + 1]) {
  uint32_t acc = 0;
  int bits = 0;
  size_t n = 0;
  for (size_t i = 0; i < kPairKeyBytes; ++i) {
    acc = (acc << 8) | key[i];
    bits += 8;
    while (bits >= 5) {
      bits -= 5;
      out[n++] = kAlphabet[(acc >> bits) & 31];
    }
  }
  out[n] = '\0';
}

bool decodePairKey(const char* text, uint8_t key[kPairKeyBytes]) {
  uint32_t acc = 0;
  int bits = 0;
  size_t chars = 0, n = 0;
  for (; text && *text; ++text) {
    if (*text == ' ' || *text == '-') continue;
    int v = symbolValue(*text);
    if (v < 0 || ++chars > kPairKeyChars) return false;
    acc = (acc << 5) | uint32_t(v);
    bits += 5;
    if (bits >= 8) {
      bits -= 8;
      key[n++] = uint8_t(acc >> bits);
    }
  }
  return chars == kPairKeyChars && n == kPairKeyBytes;
}

bool portalUrl(const char* ip, const char* keyText, char* out, size_t cap) {
  int n = std::snprintf(out, cap, "http://%s/#%s", ip ? ip : "", keyText ? keyText : "");
  return n > 0 && size_t(n) < cap;
}

bool wifiJoinText(const char* ssid, const char* pass, char* out, size_t cap) {
  size_t n = 0;
  bool ok = cap && appendText("WIFI:T:WPA;S:", out, cap, n) && appendEscaped(ssid, out, cap, n) &&
            appendText(";P:", out, cap, n) && appendEscaped(pass, out, cap, n) && appendText(";;", out, cap, n);
  if (cap) out[ok ? n : 0] = '\0';
  return ok;
}

}  // namespace pet
