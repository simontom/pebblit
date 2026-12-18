// Phone portal routes (Features 4-5). Every handler runs behind the gate in portal.cpp: GETs check
// Host (+ session where needed) here; POST bodies arrive already size/Host/session/Origin-checked.
#include <Arduino.h>
#include <WebServer.h>

#include <cstdio>
#include <cstring>

#include "hal/net.h"
#include "hal/save.h"
#include "portal_internal.h"
#include "ui_internal.h"
#include "wifi_list.h"

namespace app {
namespace portal {
namespace {

constexpr uint8_t kMaxFields = 4;

struct Form {
  const char* key[kMaxFields] = {};
  char* val[kMaxFields] = {};
  uint8_t n = 0;
  const char* get(const char* k) const {
    for (uint8_t i = 0; i < n; ++i) {
      if (!std::strcmp(key[i], k)) return val[i];
    }
    return nullptr;
  }
};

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

// Splits g->body (NUL-terminated by the gate) into decoded fields, in place.
Form parseBody() {
  Form f;
  char* save = nullptr;
  for (char* p = strtok_r(g->body, "&", &save); p && f.n < kMaxFields; p = strtok_r(nullptr, "&", &save)) {
    char* eq = std::strchr(p, '=');
    if (!eq) continue;
    *eq = '\0';
    if (!urlDecodeInPlace(p) || !urlDecodeInPlace(eq + 1)) continue;
    f.key[f.n] = p;
    f.val[f.n++] = eq + 1;
  }
  return f;
}

void redirectHome(const char* extraHeaderName = nullptr, const char* extraHeaderValue = nullptr) {
  WebServer& s = srv();
  securityHeaders();
  if (extraHeaderName) s.sendHeader(extraHeaderName, extraHeaderValue);
  s.sendHeader("Location", "/", true);
  s.send(303, "text/plain", "");
}

void plain(int code, const char* text) {
  securityHeaders();
  srv().sendHeader("Connection", "close");
  srv().send(code, "text/plain; charset=utf-8", text);
}

void postLogin(const Form& f) {
  char token[pet::PortalAuth::kTokenHex + 1] = {};
  const char* code = f.get("code");
  switch (tryLogin(code ? code : "", token)) {
    case pet::LoginVerdict::Ok: {
      char cookie[96];
      std::snprintf(cookie, sizeof(cookie), "pbs=%s; HttpOnly; SameSite=Strict; Path=/; Max-Age=900", token);
      g->loginNotice = LoginNotice::None;
      touch();
      redirectHome("Set-Cookie", cookie);
      std::memset(cookie, 0, sizeof(cookie));
      std::memset(token, 0, sizeof(token));
      return;
    }
    case pet::LoginVerdict::Wrong: g->loginNotice = LoginNotice::Wrong; break;
    case pet::LoginVerdict::Rotated:
    case pet::LoginVerdict::Locked: g->loginNotice = LoginNotice::Locked; break;
  }
  redirectHome();
}

void postRestore(const Form& f) {
  touch();
  const char* confirm = f.get("confirm");
  if (!confirm || std::strcmp(confirm, "yes") != 0) return plain(400, "Tick the confirm box to restore.");
  const char* hex = f.get("hex");
  size_t n = hex ? pet::fromHex(hex, g->bin, sizeof(g->bin)) : 0;
  if (!n || !save::decode(g->bin, n, g->candidate) || uint8_t(g->candidate.stage) >= pet::kStageCount) {
    return plain(400, "That is not a Pebblit backup, or it is damaged.");
  }
  pet::sanitize(g->candidate);  // the confirm screen and the page show its name
  g->staged = true;
  g->notice = PortalNotice::Staged;
  redirectHome();
}

void postWifiAdd(const Form& f) {
  touch();
  const char* ssid = f.get("ssid");
  const char* pass = f.get("pass");
  bool valid = ssid && pet::wifiSsidOk(ssid) && pet::wifiPassOk(pass ? pass : "");
  if (!valid) {
    g->wifiNotice = WifiNotice::Invalid;
  } else if (!net::addCred(ssid, pass ? pass : "")) {
    g->wifiNotice = WifiNotice::Full;  // valid input fails only when 5 are saved (or flash refused)
  } else {
    g->wifiNotice = WifiNotice::Added;
    g_wifiChanged = true;
  }
  redirectHome();
}

void postWifiForget(const Form& f) {
  touch();
  const char* ssid = f.get("ssid");
  g->wifiNotice = ssid && net::forgetCred(ssid) ? WifiNotice::Forgotten : WifiNotice::None;
  redirectHome();
}

}  // namespace

void handleRoot() {
  if (!hostOk()) return plain(403, "forbidden");
  WebServer& s = srv();
  securityHeaders();
  if (!sessionOk()) {
    sendLoginPage(s, g->chunk, sizeof(g->chunk), g->loginNotice);
    return;
  }
  touch();
  AppContext& c = ctx();
  size_t n = save::encode(c.pet->s, g->bin, sizeof(g->bin));
  if (!n || !pet::toHex(g->bin, n, g->hex, sizeof(g->hex))) g->hex[0] = '\0';
  save::readPast(g->past, sizeof(g->past));
  PortalPage pg;
  pg.chunk = g->chunk;
  pg.chunkCap = sizeof(g->chunk);
  pg.past = g->past;
  pg.hex = g->hex;
  pg.staged = g->staged ? &g->candidate : nullptr;
  pg.notice = g->notice;
  pg.wifiNotice = g->wifiNotice;
  pg.home = g->home;
  sendPortalPage(s, c, pg);
  if (!g->staged) g->notice = PortalNotice::None;  // a result note is shown once
  g->wifiNotice = WifiNotice::None;
}

void handleBackup() {
  if (!hostOk() || !sessionOk()) return plain(403, "forbidden");
  touch();
  size_t n = save::encode(ctx().pet->s, g->bin, sizeof(g->bin));
  if (!n) return plain(500, "backup failed");
  WebServer& s = srv();
  securityHeaders();
  s.sendHeader("Content-Disposition", "attachment; filename=pebblit.pblt");  // fixed: no pet data in headers
  s.setContentLength(n);
  s.send(200, "application/octet-stream", "");
  s.sendContent(reinterpret_cast<const char*>(g->bin), n);
}

void handleNotFound() {
  if (g->home) return plain(404, "not found");  // home network: no captive redirect
  WebServer& s = srv();
  securityHeaders();
  s.sendHeader("Location", "http://192.168.4.1/", true);  // direct mode: captive probes land here
  s.sendHeader("Connection", "close");
  s.send(302, "text/plain", "");
}

void handlePost(const char* uri) {
  Form f = parseBody();
  if (!std::strcmp(uri, "/login")) postLogin(f);
  else if (!std::strcmp(uri, "/restore")) postRestore(f);
  else if (!std::strcmp(uri, "/wifi/add")) postWifiAdd(f);
  else if (!std::strcmp(uri, "/wifi/forget")) postWifiForget(f);
  else plain(404, "not found");
}

}  // namespace portal
}  // namespace app
