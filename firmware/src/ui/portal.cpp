// Phone portal (Features 4-5): Field Journal, WiFi networks and backup/restore on the phone.
// - Link (home network or direct access point) is net's job; this file owns the heap session,
//   the security gate and the lifecycle. Route handlers live in portal_routes.cpp.
// - Security: a 6-digit pairing code shown only on the device -> HttpOnly SameSite=Strict session
//   cookie; Host checked on every route; Origin on every POST. All non-GET requests go through one
//   raw handler that checks Host / size / session as soon as the headers are parsed and drops bad
//   clients before their body is read (the WebServer would otherwise malloc Content-Length bytes).
// - Restore stays two-step: the pet changes only when the player holds OK on the device.
#include <Arduino.h>
#include <WebServer.h>

#include <cstring>
#include <new>

#include "hal/net.h"
#include "hal/save.h"
#include "portal_internal.h"
#include "ui_internal.h"

namespace app {
namespace portal {

Session* g = nullptr;
bool g_wifiChanged = false;  // outlives a session (Direct switch): sync the time after closing

namespace {

constexpr uint32_t kIdleMs = 5ul * 60ul * 1000ul;
constexpr uint32_t kHardCapMs = 15ul * 60ul * 1000ul;
constexpr uint32_t kBodyMaxMs = 1500;  // a slow-dripping client must not freeze the pet

class EspRng final : public pet::IRng {
 public:
  uint32_t next() override { return esp_random(); }  // the radio is on while the portal is open
};

uint32_t deadline(uint32_t now, uint32_t ms) {
  uint32_t d = now + ms;
  return d ? d : 1u;
}

void dropClient(WebServer& s) {
  g->bodyBad = true;
  s.client().stop();  // the raw read loop sees 0 bytes and aborts the request
}

// The framework's read restarts its 5 s timeout on every byte, so a dripping client could hold the
// loop for hours. Our bodies are tiny (one TCP window): wait for all of it up front, with a deadline.
bool bodyArrives(WebServer& s, size_t len) {
  uint32_t until = deadline(millis(), kBodyMaxMs);
  while (size_t(s.client().available()) < len) {
    if (!s.client().connected() || pet::timeReached(millis(), until)) return false;
    delay(1);
  }
  return true;
}

// Every non-GET request: checked at RAW_START (headers known), body streamed into a fixed buffer.
class PostGate : public RequestHandler {
 public:
  bool canHandle(WebServer&, HTTPMethod method, const String&) override {
    if (method == HTTP_GET) return false;
    if (g) g->rawSeen = false;
    return true;
  }
  bool canRaw(WebServer&, const String&) override { return true; }
  void raw(WebServer& s, const String& uri, HTTPRaw& r) override {
    if (!g) return;
    if (r.status == RAW_START) {
      g->rawSeen = true;
      g->bodyBad = false;
      g->bodyLen = 0;
      bool needSession = uri != "/login";
      int len = s.clientContentLength();
      if (len < 0 || size_t(len) > kMaxBodyChars || !hostOk() || (needSession && !sessionOk()) ||
          !bodyArrives(s, size_t(len))) {
        dropClient(s);
      }
    } else if (r.status == RAW_WRITE && !g->bodyBad) {
      if (g->bodyLen + r.currentSize > kMaxBodyChars) return dropClient(s);
      std::memcpy(g->body + g->bodyLen, r.buf, r.currentSize);
      g->bodyLen += r.currentSize;
    }
  }
  bool handle(WebServer& s, HTTPMethod method, const String& uri) override {
    if (!g) return true;
    if (method != HTTP_POST || !g->rawSeen || g->bodyBad) {  // multipart bypasses raw: refused here
      s.sendHeader("Connection", "close");
      s.send(400, "text/plain", "bad request");
    } else if (!pet::originAllowed(s.header("Origin").c_str(), net::localIp())) {
      s.send(403, "text/plain", "forbidden");
    } else {
      g->body[g->bodyLen] = '\0';
      handlePost(uri.c_str());
    }
    wipeBody();
    return true;
  }
};

void installRoutes(WebServer& s, bool home) {
  if (!g) return;
  g->server = &s;
  g->home = home;
  EspRng rng;
  g->auth.reset(rng);  // the code is drawn here: the radio is on
  static const char* kHeaders[] = {"Cookie", "Origin"};
  s.collectHeaders(kHeaders, 2);
  s.on("/", HTTP_GET, handleRoot);
  s.on("/backup", HTTP_GET, handleBackup);
  s.addHandler(new PostGate());  // owned (and deleted) by the WebServer
  s.onNotFound(handleNotFound);
}

}  // namespace

WebServer& srv() { return *g->server; }

void touch() { g->idleDeadlineMs = deadline(millis(), kIdleMs); }

void securityHeaders() {
  WebServer& s = srv();
  s.sendHeader("Cache-Control", "no-store");
  s.sendHeader("X-Frame-Options", "DENY");
  s.sendHeader("Content-Security-Policy", "frame-ancestors 'none'");
  s.sendHeader("Referrer-Policy", "no-referrer");
}

bool hostOk() { return pet::hostAllowed(srv().hostHeader().c_str(), net::localIp()); }

bool sessionOk() { return g && g->auth.sessionValid(srv().header("Cookie").c_str()); }

void wipeBody() {
  std::memset(g->body, 0, sizeof(g->body));
  g->bodyLen = 0;
}

pet::LoginVerdict tryLogin(const char* code, char* tokenOut) {
  EspRng rng;
  pet::LoginVerdict v = g->auth.login(code, millis(), rng, tokenOut);
  if (v == pet::LoginVerdict::Rotated) g->wrongCodeAlert = true;
  return v;
}

}  // namespace portal

using portal::g;

bool portalStart(bool preferHome, uint32_t now) {
  if (g) return false;
  g = new (std::nothrow) portal::Session();
  if (!g) return false;
  if (!net::startPortal(preferHome, portal::installRoutes, now)) {
    delete g;
    g = nullptr;
    return false;
  }
  g->idleDeadlineMs = portal::deadline(now, portal::kIdleMs);
  g->hardDeadlineMs = portal::deadline(now, portal::kHardCapMs);
  Serial.printf("portal: open (%s), free heap %lu\n", preferHome ? "home" : "direct", (unsigned long)ESP.getFreeHeap());
  return true;
}

bool portalActive() { return g != nullptr; }

void portalStop() {
  net::stopPortal();
  if (g) {
    g->auth = pet::PortalAuth();  // code and tokens: nothing lingers in freed heap
    portal::wipeBody();
    delete g;
  }
  g = nullptr;
  Serial.println("portal: closed");
}

void portalLoop(uint32_t now) {
  if (g) net::pollPortal(now);
}

bool portalTimedOut(uint32_t now) {
  return !g || pet::timeReached(now, g->idleDeadlineMs) || pet::timeReached(now, g->hardDeadlineMs);
}

uint32_t portalMinutesLeft(uint32_t now) {
  if (!g) return 0;
  uint32_t idle = g->idleDeadlineMs - now, hard = g->hardDeadlineMs - now;
  uint32_t left = idle < hard ? idle : hard;
  return left > portal::kHardCapMs ? 0 : (left + 59999u) / 60000u;
}

const char* portalCode() { return g ? g->auth.code() : ""; }

bool portalTakeAlert() {
  if (!g || !g->wrongCodeAlert) return false;
  g->wrongCodeAlert = false;
  return true;
}

bool portalTakeWifiChanged() {
  bool changed = portal::g_wifiChanged;
  portal::g_wifiChanged = false;
  return changed;
}

const pet::PetState* portalStaged() { return g && g->staged ? &g->candidate : nullptr; }

void portalDropStaged() {
  if (!g) return;
  g->staged = false;
  g->notice = PortalNotice::Cancelled;
}

bool portalApplyStaged(pet::Pet& p, uint32_t wallNow) {
  if (!g || !g->staged) return false;
  g->staged = false;
  g->oldPet = p;
  if (!p.restoreState(g->candidate, wallNow)) {
    g->notice = PortalNotice::Failed;
    return false;
  }
  if (!save::store(p.s)) {  // never leave a live pet that differs from NVS after a failed write
    p = g->oldPet;
    g->notice = PortalNotice::Failed;
    return false;
  }
  return true;
}

}  // namespace app
