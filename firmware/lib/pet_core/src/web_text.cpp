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

}  // namespace pet
