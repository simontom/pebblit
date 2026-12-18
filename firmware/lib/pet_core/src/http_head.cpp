#include "http_head.h"

#include <cstring>

namespace pet {
namespace {

char lower(char c) { return (c >= 'A' && c <= 'Z') ? char(c - 'A' + 'a') : c; }

bool nameIs(const char* p, size_t n, const char* name) {
  if (std::strlen(name) != n) return false;
  for (size_t i = 0; i < n; ++i) {
    if (lower(p[i]) != name[i]) return false;
  }
  return true;
}

// Copies [p, p+n) into out (cap incl. NUL) after trimming spaces/tabs; false if it does not fit.
bool copyTrimmed(const char* p, size_t n, char* out, size_t cap, bool toLower) {
  while (n && (*p == ' ' || *p == '\t')) ++p, --n;
  while (n && (p[n - 1] == ' ' || p[n - 1] == '\t')) --n;
  if (n >= cap) {
    out[0] = '\0';
    return false;
  }
  for (size_t i = 0; i < n; ++i) out[i] = toLower ? lower(p[i]) : p[i];
  out[n] = '\0';
  return true;
}

bool parseLength(const char* p, size_t n, long& out) {
  char tmp[12];
  if (!copyTrimmed(p, n, tmp, sizeof(tmp), false) || !tmp[0]) return false;
  long v = 0;
  for (const char* c = tmp; *c; ++c) {
    if (*c < '0' || *c > '9' || v > 100000000L) return false;
    v = v * 10 + (*c - '0');
  }
  out = v;
  return true;
}

bool parseRequestLine(const char* p, size_t n, HttpHead& out) {
  const char* sp1 = static_cast<const char*>(std::memchr(p, ' ', n));
  if (!sp1) return false;
  const char* tgt = sp1 + 1;
  const char* sp2 = static_cast<const char*>(std::memchr(tgt, ' ', size_t(p + n - tgt)));
  if (!sp2 || size_t(p + n - sp2 - 1) < 8 || std::strncmp(sp2 + 1, "HTTP/1.", 7) != 0) return false;
  size_t m = size_t(sp1 - p);
  out.method = (m == 3 && !std::strncmp(p, "GET", 3)) ? HttpMethod::Get
             : (m == 4 && !std::strncmp(p, "POST", 4)) ? HttpMethod::Post : HttpMethod::Other;
  if (tgt == sp2 || *tgt != '/') return false;
  size_t plen = size_t(sp2 - tgt);
  const char* q = static_cast<const char*>(std::memchr(tgt, '?', plen));
  if (q) plen = size_t(q - tgt);
  if (plen < sizeof(out.path)) {
    std::memcpy(out.path, tgt, plen);
    out.path[plen] = '\0';
  }
  return true;
}

struct Seen {
  bool length = false, host = false, origin = false;
};

bool parseHeader(const char* p, size_t n, HttpHead& out, Seen& seen) {
  const char* colon = static_cast<const char*>(std::memchr(p, ':', n));
  if (!colon || colon == p) return false;
  size_t nameLen = size_t(colon - p);
  for (size_t i = 0; i < nameLen; ++i) {
    if (p[i] == ' ' || p[i] == '\t') return false;  // no "Name :", no folded continuation lines
  }
  const char* v = colon + 1;
  size_t vn = n - nameLen - 1;
  if (nameIs(p, nameLen, "transfer-encoding")) return false;  // bodies are Content-Length only
  if (nameIs(p, nameLen, "content-length")) {
    if (seen.length) return false;
    seen.length = true;
    return parseLength(v, vn, out.contentLength);
  }
  if (nameIs(p, nameLen, "host")) {
    if (seen.host) return false;
    seen.host = true;
    copyTrimmed(v, vn, out.host, sizeof(out.host), false);
  }
  if (nameIs(p, nameLen, "origin")) {
    if (seen.origin) return false;
    seen.origin = true;
    copyTrimmed(v, vn, out.origin, sizeof(out.origin), false);
  }
  if (nameIs(p, nameLen, "content-type")) {
    const char* semi = static_cast<const char*>(std::memchr(v, ';', vn));
    copyTrimmed(v, semi ? size_t(semi - v) : vn, out.contentType, sizeof(out.contentType), true);
  }
  return true;  // an oversized Host/Origin stays "" and fails the allowlist later
}

// Only CRLF line ends, tabs and printable bytes (UTF-8 allowed): no NUL, bare CR/LF or other controls.
bool cleanBytes(const char* buf, size_t end) {
  for (size_t i = 0; i < end; ++i) {
    uint8_t c = uint8_t(buf[i]);
    if (c == '\r') {
      if (i + 1 >= end || buf[i + 1] != '\n') return false;
      ++i;
    } else if ((c < 0x20 && c != '\t') || c == 0x7f) {
      return false;
    }
  }
  return true;
}

}  // namespace

HeadParse parseHttpHead(const char* buf, size_t len, HttpHead& out) {
  out = HttpHead();
  size_t end = 0;
  for (size_t i = 0; i + 3 < len && i + 4 <= kHttpMaxHead; ++i) {
    if (buf[i] == '\r' && buf[i + 1] == '\n' && buf[i + 2] == '\r' && buf[i + 3] == '\n') {
      end = i + 4;
      break;
    }
  }
  if (!end) return len >= kHttpMaxHead ? HeadParse::TooBig : HeadParse::NeedMore;
  out.headLen = end;
  if (!cleanBytes(buf, end)) return HeadParse::Bad;
  bool first = true;
  Seen seen;
  for (size_t pos = 0; pos + 2 < end;) {
    const char* eol = static_cast<const char*>(std::memchr(buf + pos, '\r', end - pos));
    size_t n = size_t(eol - (buf + pos));
    bool ok = first ? parseRequestLine(buf + pos, n, out) : parseHeader(buf + pos, n, out, seen);
    if (!ok) return HeadParse::Bad;
    first = false;
    pos += n + 2;
  }
  return HeadParse::Ok;
}

}  // namespace pet
