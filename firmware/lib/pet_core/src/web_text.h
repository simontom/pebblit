// Pure text helpers for the phone portal: form decoding and HTML escaping (no Arduino headers).
#pragma once

#include <cstddef>
#include <cstdint>

namespace pet {

constexpr uint8_t kMaxFormFields = 4;

// Decoded application/x-www-form-urlencoded fields; pointers into the caller's buffer.
struct FormFields {
  const char* key[kMaxFormFields] = {};
  char* val[kMaxFormFields] = {};
  uint8_t n = 0;
  const char* get(const char* k) const;
};

// In-place form decode ('+' -> ' ', %XX). False on a bad escape (the text is then undefined).
bool urlDecodeInPlace(char* s);

// Splits `body` on '&' into at most kMaxFormFields decoded key=value pairs, in place.
// Pairs without '=' or with a bad escape are skipped.
FormFields parseForm(char* body);

// HTML-escapes `in` into `out` (always NUL-terminated, truncated at a whole entity). UTF-8 bytes
// pass through; control characters and DEL become spaces.
void escapeHtml(const char* in, char* out, size_t cap);

// Standard base64 with padding (for CSP hashes). False (out = "") if it does not fit.
bool base64Encode(const uint8_t* in, size_t n, char* out, size_t cap);

}  // namespace pet
