// Phone portal (Feature 4): on-demand WPA2 access point "Pebblit-portal" serving the Field Journal
// and a backup / restore card on http://192.168.4.1/.
// - All buffers live in one heap PortalSession, allocated on open and freed on close: zero idle RAM
//   and a tiny stack frame inside WebServer handlers (they run on the 8 KB loopTask).
// - Restore is two-step: POST /restore only validates and stages; the pet changes only when the
//   player holds OK on the device (scene_portal.cpp).
// - The idle deadline resets only on real pages (not captive probes); a hard cap closes it anyway.
// - POST /restore is streamed by a raw RequestHandler into a fixed buffer: the WebServer never
//   allocates a body sized by the client's Content-Length (its default urlencoded path would).
#include <Arduino.h>
#include <WebServer.h>

#include <cstring>
#include <new>

#include "hal/net.h"
#include "hal/save.h"
#include "pet_save.h"
#include "portal_page.h"
#include "ui_internal.h"

namespace app {
namespace {

constexpr const char* kPortalSsid = "Pebblit-portal";
constexpr uint32_t kIdleMs = 5ul * 60ul * 1000ul;
constexpr uint32_t kHardCapMs = 15ul * 60ul * 1000ul;
constexpr size_t kMaxBodyChars = 1400;  // "hex=" + 2 * kSaveMaxBytes + "&confirm=yes" + slack
static_assert(kMaxBodyChars > pet::kSaveMaxBytes * 2 + 64, "restore body cap must fit a full backup");

struct PortalSession {
  uint8_t bin[pet::kSaveMaxBytes] = {};
  char hex[pet::kSaveMaxBytes * 2 + 1] = {};
  char body[kMaxBodyChars + 1] = {};
  size_t bodyLen = 0;
  bool bodyOverflow = false;
  char past[400] = {};
  char chunk[256] = {};
  pet::PetState candidate;
  pet::Pet oldPet;  // whole Pet (incl. ephemeral daily state) for an exact rollback
  uint32_t idleDeadlineMs = 0, hardDeadlineMs = 0;
  bool staged = false;
  PortalNotice notice = PortalNotice::None;
};

PortalSession* g_s = nullptr;

uint32_t deadline(uint32_t now, uint32_t ms) {
  uint32_t d = now + ms;
  return d ? d : 1u;
}

void touch() { g_s->idleDeadlineMs = deadline(millis(), kIdleMs); }

WebServer& srv() { return *net::apServer(); }

void handleRoot() {
  touch();
  AppContext& c = ctx();
  size_t n = save::encode(c.pet->s, g_s->bin, sizeof(g_s->bin));
  if (!n || !pet::toHex(g_s->bin, n, g_s->hex, sizeof(g_s->hex))) g_s->hex[0] = '\0';
  save::readPast(g_s->past, sizeof(g_s->past));
  PortalPage pg;
  pg.chunk = g_s->chunk;
  pg.chunkCap = sizeof(g_s->chunk);
  pg.past = g_s->past;
  pg.hex = g_s->hex;
  pg.staged = g_s->staged ? &g_s->candidate : nullptr;
  pg.notice = g_s->notice;
  sendPortalPage(srv(), c, pg);
  if (!g_s->staged) g_s->notice = PortalNotice::None;  // a result note is shown once
}

void handleBackup() {
  touch();
  size_t n = save::encode(ctx().pet->s, g_s->bin, sizeof(g_s->bin));
  if (!n) {
    srv().send(500, "text/plain", "backup failed");
    return;
  }
  srv().sendHeader("Content-Disposition", "attachment; filename=pebblit.pblt");  // fixed: no pet data in headers
  srv().sendHeader("Cache-Control", "no-store");
  srv().setContentLength(n);
  srv().send(200, "application/octet-stream", "");
  srv().sendContent(reinterpret_cast<const char*>(g_s->bin), n);
}

void reject(const char* why) {
  srv().sendHeader("Connection", "close");
  srv().send(400, "text/plain; charset=utf-8", why);
}

int hexVal(char ch) {
  if (ch >= '0' && ch <= '9') return ch - '0';
  if (ch >= 'a' && ch <= 'f') return ch - 'a' + 10;
  if (ch >= 'A' && ch <= 'F') return ch - 'A' + 10;
  return -1;
}

// In-place application/x-www-form-urlencoded decode ('+' -> ' ', %XX). False on a bad escape.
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

// Splits the streamed body into fields; `hex` points into g_s->body (decoded) or stays null.
void parseRestoreBody(bool& confirm, char*& hex) {
  confirm = false;
  hex = nullptr;
  g_s->body[g_s->bodyLen] = '\0';
  char* save = nullptr;
  for (char* f = strtok_r(g_s->body, "&", &save); f; f = strtok_r(nullptr, "&", &save)) {
    char* eq = std::strchr(f, '=');
    if (!eq) continue;
    *eq = '\0';
    char* v = eq + 1;
    if (!std::strcmp(f, "confirm")) confirm = !std::strcmp(v, "yes");
    else if (!std::strcmp(f, "hex") && urlDecodeInPlace(v)) hex = v;
  }
}

void handleRestore() {
  touch();
  if (g_s->bodyOverflow) return reject("That backup is too large.");
  bool confirm = false;
  char* hex = nullptr;
  parseRestoreBody(confirm, hex);
  if (!confirm) return reject("Tick the confirm box to restore.");
  size_t n = hex ? pet::fromHex(hex, g_s->bin, sizeof(g_s->bin)) : 0;
  if (!n || !save::decode(g_s->bin, n, g_s->candidate) || uint8_t(g_s->candidate.stage) >= pet::kStageCount) {
    return reject("That is not a Pebblit backup, or it is damaged.");
  }
  pet::sanitize(g_s->candidate);  // the confirm screen and the page show its name
  g_s->staged = true;
  g_s->notice = PortalNotice::Staged;
  srv().sendHeader("Location", "/", true);
  srv().send(303, "text/plain", "");
}

class RestoreHandler : public RequestHandler {
 public:
  bool canHandle(WebServer&, HTTPMethod method, const String& uri) override {
    return method == HTTP_POST && uri == "/restore";
  }
  bool canRaw(WebServer&, const String& uri) override { return uri == "/restore"; }
  void raw(WebServer&, const String&, HTTPRaw& r) override {
    if (!g_s) return;
    if (r.status == RAW_START) {
      g_s->bodyLen = 0;
      g_s->bodyOverflow = false;
    } else if (r.status == RAW_WRITE) {
      if (g_s->bodyLen + r.currentSize > kMaxBodyChars) {
        g_s->bodyOverflow = true;  // keep draining, store nothing more
        return;
      }
      std::memcpy(g_s->body + g_s->bodyLen, r.buf, r.currentSize);
      g_s->bodyLen += r.currentSize;
    }
  }
  bool handle(WebServer&, HTTPMethod, const String&) override {
    if (g_s) handleRestore();
    return true;
  }
};

void handleRedirect() {  // captive probes and stray paths: no idle reset
  srv().sendHeader("Location", "http://192.168.4.1/", true);
  srv().sendHeader("Connection", "close");
  srv().send(302, "text/plain", "");
}

}  // namespace

bool portalStart(uint32_t now) {
  if (g_s) return false;
  g_s = new (std::nothrow) PortalSession();
  if (!g_s) return false;
  if (!net::acquireAp(net::State::PortalAp, kPortalSsid, false)) {
    delete g_s;
    g_s = nullptr;
    return false;
  }
  WebServer& s = srv();
  s.on("/", HTTP_GET, handleRoot);
  s.on("/backup", HTTP_GET, handleBackup);
  g_s->bodyLen = 0;
  s.addHandler(new RestoreHandler());  // owned (and deleted) by the WebServer
  s.onNotFound(handleRedirect);
  s.begin();
  g_s->idleDeadlineMs = deadline(now, kIdleMs);
  g_s->hardDeadlineMs = deadline(now, kHardCapMs);
  Serial.printf("portal: open, free heap %lu\n", (unsigned long)ESP.getFreeHeap());
  return true;
}

bool portalActive() { return g_s != nullptr; }

void portalStop() {
  net::releaseAp();
  delete g_s;
  g_s = nullptr;
  Serial.println("portal: closed");
}

void portalLoop(uint32_t now) {
  (void)now;
  if (g_s) net::pollAp();
}

bool portalTimedOut(uint32_t now) {
  return !g_s || pet::timeReached(now, g_s->idleDeadlineMs) || pet::timeReached(now, g_s->hardDeadlineMs);
}

uint32_t portalMinutesLeft(uint32_t now) {
  if (!g_s) return 0;
  uint32_t idle = g_s->idleDeadlineMs - now, hard = g_s->hardDeadlineMs - now;
  uint32_t left = idle < hard ? idle : hard;
  return left > kHardCapMs ? 0 : (left + 59999u) / 60000u;
}

const pet::PetState* portalStaged() { return g_s && g_s->staged ? &g_s->candidate : nullptr; }

void portalDropStaged() {
  if (!g_s) return;
  g_s->staged = false;
  g_s->notice = PortalNotice::Cancelled;
}

bool portalApplyStaged(pet::Pet& p, uint32_t wallNow) {
  if (!g_s || !g_s->staged) return false;
  g_s->staged = false;
  g_s->oldPet = p;
  if (!p.restoreState(g_s->candidate, wallNow)) {
    g_s->notice = PortalNotice::Failed;
    return false;
  }
  if (!save::store(p.s)) {  // never leave a live pet that differs from NVS after a failed write
    p = g_s->oldPet;
    g_s->notice = PortalNotice::Failed;
    return false;
  }
  return true;
}

}  // namespace app
