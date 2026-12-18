// Minimal HTTP/1.x request-head parser for the phone portal (Feature 5b). Pure C++17: everything a
// client sends before it is authenticated is parsed here, with hard limits, and natively tested.
#pragma once

#include <cstddef>
#include <cstdint>

namespace pet {

constexpr size_t kHttpMaxHead = 1536;  // request line + headers, including the blank line

enum class HttpMethod : uint8_t { Get, Post, Other };
enum class HeadParse : uint8_t { NeedMore, Ok, Bad, TooBig };

struct HttpHead {
  HttpMethod method = HttpMethod::Other;
  char path[64] = {};        // without the query string; "" if longer than fits
  char host[64] = {};
  char origin[80] = {};
  char contentType[48] = {};  // lower case, parameters (";...") dropped
  long contentLength = -1;   // -1 = absent
  size_t headLen = 0;        // bytes up to and including the blank line
};

// `buf` holds the first `len` bytes received. NeedMore until the blank line arrives; TooBig once
// kHttpMaxHead bytes hold no complete head. Bad: malformed request line, duplicate or invalid
// Content-Length, duplicate Host / Origin, any Transfer-Encoding, a header line without ':' or with
// whitespace in its name, or any control byte (NUL, bare CR or LF, ...).
HeadParse parseHttpHead(const char* buf, size_t len, HttpHead& out);

}  // namespace pet
