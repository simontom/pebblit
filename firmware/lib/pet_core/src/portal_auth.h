// Phone-portal pairing & request checks (Feature 5). Pure C++17, no Arduino; the HAL maps verdicts
// to HTTP. Threat model: LAN peers calling endpoints, and hostile web pages in the user's own browser
// (CSRF, DNS rebinding). The 6-digit code is only ever shown on the device screen.
#pragma once
#include <cstddef>
#include <cstdint>

#include "pet_interfaces.h"

namespace pet {

// Fixed-time compare of exactly `n` bytes (no early exit).
bool constEq(const char* a, const char* b, size_t n);
// Value of cookie `name` in a Cookie header ("a=1; pbs=abc"), matched on token boundaries.
bool cookieValue(const char* header, const char* name, char* out, size_t cap);
// Host header (optional ":port", any case) is the board's IP, pebblit.local or the direct-mode address.
bool hostAllowed(const char* host, const char* ip);
// Origin header: absent/empty is allowed (same-origin navigations may omit it); else "http://<allowed host>".
bool originAllowed(const char* origin, const char* ip);

enum class LoginVerdict : uint8_t { Ok, Wrong, Locked, Rotated };

class PortalAuth {
 public:
  static constexpr uint8_t kMaxWrong = 5;
  static constexpr uint8_t kSessions = 2;
  static constexpr size_t kTokenHex = 32;  // 128-bit session token
  static constexpr uint32_t kLockMs = 30000;

  void reset(IRng& rng);  // fresh code, no sessions, no lockout
  const char* code() const { return code_; }
  // Ok: tokenOut (kTokenHex + 1) holds a new session and the code rotates. Wrong: try again.
  // Rotated: too many wrong tries, new code + lockout. Locked: refused without checking.
  LoginVerdict login(const char* code, uint32_t nowMs, IRng& rng, char* tokenOut);
  bool sessionValid(const char* cookieHeader) const;

 private:
  void newCode(IRng& rng);
  char code_[7] = {};
  uint8_t wrong_ = 0;
  uint32_t lockUntil_ = 0;  // 0 = not locked
  char tokens_[kSessions][kTokenHex + 1] = {};
  uint8_t next_ = 0;
};

}  // namespace pet
