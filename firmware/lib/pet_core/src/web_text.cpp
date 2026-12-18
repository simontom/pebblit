#include "web_text.h"

#include <cstring>

namespace pet {
namespace {

int hexVal(char ch) {
  if (ch >= '0' && ch <= '9') return ch - '0';
  if (ch >= 'a' && ch <= 'f') return ch - 'a' + 10;
  if (ch >= 'A' && ch <= 'F') return ch - 'A' + 10;
  return -1;
}

}  // namespace

const char* FormFields::get(const char* k) const {
  for (uint8_t i = 0; i < n; ++i) {
    if (!std::strcmp(key[i], k)) return val[i];
  }
  return nullptr;
}

bool urlDecodeInPlace(char* s) {
  char* w = s;
  for (char* r = s; *r; ++r) {
    if (*r == '+') {
      *w++ = ' ';
    } else if (*r == '%') {
      int hi = hexVal(r[1]), lo = hi < 0 ? -1 : hexVal(r[2]);
      if (lo < 0) return false;
      *w++ = char((hi << 4) | lo);
      r += 2;
    } else {
      *w++ = *r;
    }
  }
  *w = '\0';
  return true;
}

FormFields parseForm(char* body) {
  FormFields f;
  char* p = body;
  while (p && *p && f.n < kMaxFormFields) {
    char* amp = std::strchr(p, '&');
    if (amp) *amp = '\0';
    char* eq = std::strchr(p, '=');
    if (eq) {
      *eq = '\0';
      if (urlDecodeInPlace(p) && urlDecodeInPlace(eq + 1)) {
        f.key[f.n] = p;
        f.val[f.n++] = eq + 1;
      }
    }
    p = amp ? amp + 1 : nullptr;
  }
  return f;
}

void escapeHtml(const char* in, char* out, size_t cap) {
  if (!out || !cap) return;
  size_t n = 0;
  for (; in && *in; ++in) {
    const char* rep = nullptr;
    switch (*in) {
      case '&': rep = "&amp;"; break;
      case '<': rep = "&lt;"; break;
      case '>': rep = "&gt;"; break;
      case '"': rep = "&quot;"; break;
      case '\'': rep = "&#39;"; break;
      default: break;
    }
    size_t len = rep ? std::strlen(rep) : 1;
    if (n + len >= cap) break;
    if (rep) std::memcpy(out + n, rep, len);
    else out[n] = (uint8_t(*in) >= 32 && *in != 127) ? *in : ' ';  // UTF-8 bytes pass (page is UTF-8)
    n += len;
  }
  out[n] = '\0';
}

bool base64Encode(const uint8_t* in, size_t n, char* out, size_t cap) {
  static const char kB64[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
  if (!out || !cap) return false;
  size_t need = (n + 2) / 3 * 4;
  if (need >= cap) {
    out[0] = '\0';
    return false;
  }
  size_t o = 0;
  for (size_t i = 0; i < n; i += 3) {
    uint32_t v = uint32_t(in[i]) << 16 | (i + 1 < n ? uint32_t(in[i + 1]) << 8 : 0) | (i + 2 < n ? in[i + 2] : 0);
    out[o++] = kB64[v >> 18 & 63];
    out[o++] = kB64[v >> 12 & 63];
    out[o++] = i + 1 < n ? kB64[v >> 6 & 63] : '=';
    out[o++] = i + 2 < n ? kB64[v & 63] : '=';
  }
  out[o] = '\0';
  return true;
}

}  // namespace pet
