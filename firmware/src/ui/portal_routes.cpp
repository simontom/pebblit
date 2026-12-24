// Phone portal routes (Features 4-5b). GET / is the public shell; everything else arrives through the gate
// in portal.cpp as an authentic, decrypted "path\nform" and is answered sealed.
#include <Arduino.h>

#include <cstdio>
#include <cstring>

#include "hal/net.h"
#include "hal/save.h"
#include "name_rules.h"
#include "portal_internal.h"
#include "ui_internal.h"
#include "web_text.h"
#include "wifi_list.h"

namespace app {
namespace portal {
namespace {

using Form = pet::FormFields;

constexpr uint32_t kNameCloseMs = 2000;

void sendPage() {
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
  pg.naming = c.pet->needsName() && !g->staged;
  SealWriter w(Reply::Page);
  sendPortalPage(w, c, pg);
  w.end();
  if (!g->staged) g->notice = PortalNotice::None;  // a result note is shown once
  g->wifiNotice = WifiNotice::None;
  pet::secureWipe(g->hex, sizeof(g->hex));
}

void sendBackup() {
  size_t n = save::encode(ctx().pet->s, g->bin, sizeof(g->bin));
  SealWriter w(n ? Reply::File : Reply::NotFound);
  if (n) w.write(reinterpret_cast<const char*>(g->bin), n);
  w.end();
  pet::secureWipe(g->bin, sizeof(g->bin));
}

void postRestore(const Form& f) {
  const char* confirm = f.get("confirm");
  const char* hex = f.get("hex");
  size_t n = hex ? pet::fromHex(hex, g->bin, sizeof(g->bin)) : 0;
  if (!confirm || std::strcmp(confirm, "yes") != 0) {
    g->notice = PortalNotice::NoConfirm;
  } else if (!n || !save::decode(g->bin, n, g->candidate) || uint8_t(g->candidate.stage) >= pet::kStageCount) {
    g->notice = PortalNotice::BadBackup;
  } else {
    pet::sanitize(g->candidate);  // the confirm screen and the page show its name
    g->staged = true;
    g->notice = PortalNotice::Staged;
  }
  sendPage();
}

void postName(const Form& f) {
  AppContext& c = ctx();
  if (g->staged) return sendPage();  // the page asks for the restore's answer first
  const char* typed = f.get("name");
  char clean[sizeof(c.pet->s.name)] = {};
  if (!c.pet->needsName()) {
    // The same name again is a double tap or a retry; another one came from a slower phone.
    const bool again = c.phoneNamed && typed && pet::cleanName(typed, clean) && !std::strcmp(clean, c.pet->s.name);
    g->notice = again ? PortalNotice::Named : PortalNotice::HasName;
  } else if (c.pet->giveName(typed)) {
    c.phoneNamed = true;
    markDirty(true);
    g->notice = PortalNotice::Named;
  } else {
    g->notice = PortalNotice::BadName;
  }
  sendPage();
  if (c.phoneNamed) c.nameCloseMs = millis() + kNameCloseMs;  // counted from the reply, which may be slow
}

void postWifiAdd(const Form& f) {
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
  sendPage();
}

// Home mode only (see net::rescan); the page shows "Looking for networks" and asks again shortly.
void postWifiScan() {
  net::rescan();
  sendPage();
}

void postWifiForget(const Form& f) {
  const char* ssid = f.get("ssid");
  g->wifiNotice = ssid && net::forgetCred(ssid) ? WifiNotice::Forgotten : WifiNotice::None;
  sendPage();
}

}  // namespace

void handleSealed(char* inner) {
  char* nl = std::strchr(inner, '\n');
  if (nl) *nl = '\0';
  Form f = pet::parseForm(nl ? nl + 1 : inner + std::strlen(inner));
  if (!std::strcmp(inner, "/page")) sendPage();
  else if (!std::strcmp(inner, "/backup")) sendBackup();
  else if (!std::strcmp(inner, "/restore")) postRestore(f);
  else if (!std::strcmp(inner, "/name")) postName(f);
  else if (!std::strcmp(inner, "/wifi/add")) postWifiAdd(f);
  else if (!std::strcmp(inner, "/wifi/forget")) postWifiForget(f);
  else if (!std::strcmp(inner, "/wifi/scan")) postWifiScan();
  else {
    SealWriter w(Reply::NotFound);
    w.end();
  }
}

}  // namespace portal
}  // namespace app
