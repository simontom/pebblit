// Phone portal HTTP (Feature 5b): our own minimal server instead of the framework WebServer, so nothing
// a client sends before it is authenticated is parsed by code we do not control (the framework reads
// whole multipart bodies before any handler runs). One request per connection, "Connection: close":
// - the head is parsed by pet::parseHttpHead (pure, tested): at most 1536 bytes within kHeadMs;
// - GET / is the public shell; POST /x is a sealed request: application/octet-stream, a size in
//   [kMinSealed, kMaxSealed], Host and Origin ours, the whole body within kBodyMs; everything else
//   is refused before any body byte is read.
#include <Arduino.h>
#include <WiFi.h>
#include <lwip/sockets.h>

#include <cerrno>

#include <cstdio>
#include <cstring>

#include "hal/net.h"
#include "pair_key.h"
#include "portal_auth.h"
#include "portal_internal.h"
#include "sha256.h"
#include "time_math.h"

namespace app {
namespace portal {
namespace {

constexpr uint32_t kHeadMs = 1000;       // the whole head: a slow client must not freeze the pet
constexpr uint32_t kBodyMs = 1000;       // <= 1441 bytes: one or two TCP segments (+ a retransmit)
constexpr uint32_t kConnMs = 4000;       // everything, including sending the reply to a slow reader
constexpr uint32_t kDrainMs = 100;       // after replying: read leftovers so the close is not a reset
constexpr uint32_t kAlertGapMs = 30000;  // "wrong key" toasts at most this often

const char* reason(int code) {
  switch (code) {
    case 200: return "OK";
    case 302: return "Found";
    case 400: return "Bad Request";
    case 401: return "Unauthorized";
    case 403: return "Forbidden";
    case 404: return "Not Found";
    case 405: return "Method Not Allowed";
    case 409: return "Conflict";
    default: return "Error";
  }
}

void plain(int code, const char* text) {
  sendHead(code, "text/plain");
  sendBytes(text, std::strlen(text));
}

// Sent everything: half-close and read leftovers briefly (unread input would turn the close into a
// reset that can destroy the reply). A failed or stalled send: abortive close, buffers freed now.
void finishConnection(NetworkClient& c) {
  int fd = c.fd();
  if (fd < 0) return;
  if (g->aborted) {
    linger l{1, 0};
    setsockopt(fd, SOL_SOCKET, SO_LINGER, &l, sizeof(l));
    return;
  }
  shutdown(fd, SHUT_WR);
  uint32_t until = deadlineIn(millis(), kDrainMs);
  uint8_t tmp[64];
  size_t drained = 0;
  while (drained < 2048 && !pet::timeReached(millis(), until)) {
    int a = c.available();
    if (a > 0) {
      int got = c.read(tmp, size_t(a) < sizeof(tmp) ? size_t(a) : sizeof(tmp));
      drained += got > 0 ? size_t(got) : 0;
    } else if (!c.connected()) {
      break;
    } else {
      delay(1);
    }
  }
}

// Reads until `want` bytes are in `buf` (from `have`), the client leaves, or the deadline passes.
bool readUntil(uint8_t* buf, size_t& have, size_t want, uint32_t ms) {
  uint32_t until = deadlineIn(millis(), ms);
  NetworkClient& c = conn();
  while (have < want) {
    int a = c.available();
    if (a > 0) {
      int got = c.read(buf + have, want - have < size_t(a) ? want - have : size_t(a));
      if (got > 0) have += size_t(got);
      continue;
    }
    if (!c.connected() || pet::timeReached(millis(), until)) return false;
    delay(1);
  }
  return true;
}

// Head bytes until the blank line (or a verdict). The body may already have started in g->head.
pet::HeadParse readHead(pet::HttpHead& h, size_t& have) {
  uint32_t until = deadlineIn(millis(), kHeadMs);
  NetworkClient& c = conn();
  have = 0;
  for (;;) {
    pet::HeadParse r = pet::parseHttpHead(g->head, have, h);
    if (r != pet::HeadParse::NeedMore) return r;
    int a = c.available();
    if (a > 0) {
      size_t room = sizeof(g->head) - have;
      int got = c.read(reinterpret_cast<uint8_t*>(g->head) + have, size_t(a) < room ? size_t(a) : room);
      if (got > 0) have += size_t(got);
      continue;
    }
    if (!c.connected() || pet::timeReached(millis(), until)) return pet::HeadParse::Bad;
    delay(1);
  }
}

// Wrong key / tampered: 401, counted and shown on the device (rate-limited). Replays: 409 with the
// last counter so a second tab can resync. Malformed: 400, not counted (no key was even tried).
void refuse(pet::SealOpen why) {
  if (why == pet::SealOpen::Malformed) return plain(400, "bad request");
  if (why == pet::SealOpen::Stale) {
    char last[12];
    std::snprintf(last, sizeof(last), "%lu", (unsigned long)g->lastCtr);
    return plain(409, last);
  }
  if (g->rejected < 0xffff) ++g->rejected;
  uint32_t now = millis();
  if (!g->lastAlertMs || now - g->lastAlertMs >= kAlertGapMs) {
    g->rejectAlert = true;
    g->lastAlertMs = pet::stamp(now);
  }
  plain(401, "key");
}

void servePost(const pet::HttpHead& h, size_t have) {
  if (std::strcmp(h.path, "/x") != 0) return plain(404, "not found");
  if (std::strcmp(h.contentType, "application/octet-stream") != 0 || h.contentLength < long(kMinSealed) ||
      h.contentLength > long(kMaxSealed)) {
    return plain(400, "bad request");
  }
  if (!pet::originAllowed(h.origin, net::localIp())) return plain(403, "forbidden");
  size_t early = have - h.headLen, want = size_t(h.contentLength);
  if (early > want) return plain(400, "bad request");  // no pipelining
  std::memcpy(g->body, g->head + h.headLen, early);
  g->bodyLen = early;
  if (!readUntil(g->body, g->bodyLen, want, kBodyMs)) {
    g->aborted = true;  // too slow or gone: just close
    return;
  }
  pet::SealOpen v = pet::openRequest(g->keys, g->body, g->bodyLen, g->lastCtr, g->req);
  if (v != pet::SealOpen::Ok) return refuse(v);
  g->lastCtr = g->req.ctr;
  touch();
  handleSealed(g->req.inner);
}

void serveGet(const pet::HttpHead& h) {
  if (!std::strcmp(h.path, "/") && g->csp[0]) {
    sendHead(200, "text/html; charset=utf-8", "Content-Security-Policy", g->csp);
    ClientOut out;
    sendShell(out);
    out.flush();
  } else if (g->home) {
    plain(404, "not found");  // home network: no captive redirect
  } else {
    sendHead(302, "text/plain", "Location", "http://192.168.4.1/");  // direct mode: captive probes land here
  }
}

}  // namespace

void sendBytes(const void* p, size_t n) {
  if (!g || !g->client || g->aborted) return;
  const uint8_t* b = static_cast<const uint8_t*>(p);
  int fd = g->client->fd();
  while (n) {
    int r = fd < 0 ? -1 : lwip_send(fd, b, n, MSG_DONTWAIT);
    if (r > 0) {
      b += r;
      n -= size_t(r);
    } else if ((r < 0 && errno != EAGAIN && errno != EWOULDBLOCK) || pet::timeReached(millis(), g->sendUntil)) {
      g->aborted = true;  // gone, or reads too slowly: never let it hold the loop
      return;
    } else {
      delay(1);
    }
  }
}

void sendHead(int code, const char* type, const char* extraName, const char* extraValue) {
  char h[640];
  int n = std::snprintf(h, sizeof(h),
                        "HTTP/1.1 %d %s\r\nContent-Type: %s\r\nCache-Control: no-store\r\nX-Frame-Options: DENY\r\n"
                        "Referrer-Policy: no-referrer\r\nX-Content-Type-Options: nosniff\r\nConnection: close\r\n"
                        "%s: %s\r\n\r\n",
                        code, reason(code), type, extraName ? extraName : "Content-Security-Policy",
                        extraName ? extraValue : "default-src 'none'; frame-ancestors 'none'");
  if (n > 0 && size_t(n) < sizeof(h)) sendBytes(h, size_t(n));
  else g->aborted = true;
}

void beginSession(bool home) {
  if (!g) return;
  g->home = home;
  for (size_t i = 0; i < sizeof(g->key); i += 4) {  // the radio is on: esp_random is a true RNG
    uint32_t r = esp_random();
    std::memcpy(g->key + i, &r, sizeof(g->key) - i < 4 ? sizeof(g->key) - i : 4);
  }
  pet::encodePairKey(g->key, g->keyText);
  g->keys.derive(g->key, sizeof(g->key));
  g->lastCtr = 0;
  if (!portalCsp(g->csp, sizeof(g->csp))) g->csp[0] = '\0';  // the shell is then refused
}

void serveClient(NetworkClient& c) {
  if (!g) return;
  g->client = &c;
  g->aborted = false;
  g->sendUntil = deadlineIn(millis(), kConnMs);
  pet::HttpHead h;
  size_t have = 0;
  pet::HeadParse r = readHead(h, have);
  if (r == pet::HeadParse::Ok && !pet::hostAllowed(h.host, net::localIp())) {
    plain(403, "forbidden");
  } else if (r == pet::HeadParse::Ok && h.method == pet::HttpMethod::Get) {
    serveGet(h);
  } else if (r == pet::HeadParse::Ok && h.method == pet::HttpMethod::Post) {
    servePost(h, have);
  } else if (r == pet::HeadParse::Ok) {
    plain(405, "method not allowed");
  } else if (r == pet::HeadParse::TooBig) {
    plain(400, "bad request");
  } else {
    g->aborted = true;  // Bad / slow: close without a word
  }
  finishConnection(c);
  wipeBody();
  g->client = nullptr;
}

}  // namespace portal
}  // namespace app
