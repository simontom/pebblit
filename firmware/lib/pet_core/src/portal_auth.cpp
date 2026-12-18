#include "portal_auth.h"

#include <cstdio>
#include <cstring>

#include "time_math.h"

namespace pet {

namespace {

constexpr const char* kMdnsHost = "pebblit.local";
constexpr const char* kDirectHost = "192.168.4.1";

char lower(char ch) { return (ch >= 'A' && ch <= 'Z') ? char(ch - 'A' + 'a') : ch; }

// Case-insensitive equality of host[0..n) with a NUL-terminated name.
bool hostIs(const char* host, size_t n, const char* name) {
  if (!name || !name[0] || std::strlen(name) != n) return false;
  for (size_t i = 0; i < n; ++i) {
    if (lower(host[i]) != lower(name[i])) return false;
  }
  return true;
}

bool hostNameAllowed(const char* host, size_t n, const char* ip) {
  return hostIs(host, n, kMdnsHost) || hostIs(host, n, kDirectHost) || hostIs(host, n, ip);
}

bool skipSpaces(const char*& p) {
  while (*p == ' ' || *p == '\t') ++p;
  return *p != '\0';
}

}  // namespace

bool constEq(const char* a, const char* b, size_t n) {
  if (!a || !b) return false;
  uint8_t diff = 0;
  for (size_t i = 0; i < n; ++i) diff |= uint8_t(a[i] ^ b[i]);
  return diff == 0;
}

bool cookieValue(const char* header, const char* name, char* out, size_t cap) {
  if (!header || !name || !out || cap == 0) return false;
  size_t nameLen = std::strlen(name);
  const char* p = header;
  while (skipSpaces(p)) {
    const char* end = std::strchr(p, ';');
    size_t len = end ? size_t(end - p) : std::strlen(p);
    if (len > nameLen && std::strncmp(p, name, nameLen) == 0 && p[nameLen] == '=') {
      size_t vlen = len - nameLen - 1;
      while (vlen && (p[nameLen + 1 + vlen - 1] == ' ' || p[nameLen + 1 + vlen - 1] == '\t')) --vlen;
      if (vlen >= cap) return false;
      std::memcpy(out, p + nameLen + 1, vlen);
      out[vlen] = '\0';
      return true;
    }
    if (!end) break;
    p = end + 1;
  }
  return false;
}

bool hostAllowed(const char* host, const char* ip) {
  if (!host) return false;
  const char* colon = std::strchr(host, ':');
  size_t n = colon ? size_t(colon - host) : std::strlen(host);
  if (colon && std::strcmp(colon, ":80") != 0) return false;  // only the plain HTTP port
  return n > 0 && hostNameAllowed(host, n, ip);
}

bool originAllowed(const char* origin, const char* ip) {
  if (!origin || !origin[0]) return true;
  static const char kScheme[] = "http://";
  if (std::strncmp(origin, kScheme, sizeof(kScheme) - 1) != 0) return false;
  return hostAllowed(origin + sizeof(kScheme) - 1, ip);
}

void PortalAuth::newCode(IRng& rng) {
  std::snprintf(code_, sizeof(code_), "%06lu", (unsigned long)rng.below(1000000u));
}

void PortalAuth::reset(IRng& rng) {
  *this = PortalAuth();
  newCode(rng);
}

LoginVerdict PortalAuth::login(const char* code, uint32_t nowMs, IRng& rng, char* tokenOut) {
  if (lockUntil_ != 0) {
    if (!timeReached(nowMs, lockUntil_)) return LoginVerdict::Locked;
    lockUntil_ = 0;
  }
  bool ok = code && std::strlen(code) == 6 && constEq(code, code_, 6);
  if (!ok) {
    if (++wrong_ < kMaxWrong) return LoginVerdict::Wrong;
    wrong_ = 0;
    newCode(rng);
    uint32_t until = nowMs + kLockMs;
    lockUntil_ = until ? until : 1u;
    return LoginVerdict::Rotated;
  }
  char* slot = tokens_[next_];
  for (size_t i = 0; i < kTokenHex; i += 8) {
    std::snprintf(slot + i, 9, "%08lx", (unsigned long)rng.next());
  }
  next_ = uint8_t((next_ + 1) % kSessions);
  if (tokenOut) std::memcpy(tokenOut, slot, kTokenHex + 1);
  wrong_ = 0;
  newCode(rng);  // a code seen on the screen works once
  return LoginVerdict::Ok;
}

bool PortalAuth::sessionValid(const char* cookieHeader) const {
  char value[kTokenHex + 1] = {};
  if (!cookieValue(cookieHeader, "pbs", value, sizeof(value)) || std::strlen(value) != kTokenHex) return false;
  bool any = false;
  for (const auto& t : tokens_) any |= (t[0] != '\0') && constEq(value, t, kTokenHex);
  return any;
}

}  // namespace pet
