#include "portal_auth.h"

#include <cstring>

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

}  // namespace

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

}  // namespace pet
