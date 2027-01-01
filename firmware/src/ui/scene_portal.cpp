// Settings -> WiFi & phone (Features 4-5b): joins a saved network (or opens its own) and shows a QR code
// whose URL carries the pairing key in the fragment (never sent on the network), the same key as text,
// then the on-device restore confirm. Direct mode first shows a WiFi-join QR.
#include <Arduino.h>

#include <cstdio>
#include <cstring>

#include "hal/display.h"
#include "hal/net.h"
#include "pair_key.h"
#include "lgfx/utility/lgfx_qrcode.h"  // ships with LovyanGFX (ricmoo QRCode, MIT)
#include "ui_internal.h"

namespace app {
namespace {

constexpr uint32_t kResyncAfterPortalMs = 12ul * 3600ul * 1000ul;
constexpr int kQrScale = 3, kQrQuiet = 2, kQrX = 2, kQrY = 8;  // fits between the strip and the soft keys
constexpr int kColX = 131;                                   // centre of the text column right of the QR

bool g_directUrl = false;  // direct mode: showing the page QR (else the WiFi-join QR)

char g_qrText[80] = "";     // the encoded text (holds the key while the portal is open)
uint8_t g_qrModules[140];   // >= lgfx_qrcode_getBufferSize(4) = 137
QRCode g_qr;
bool g_qrOk = false;

void forgetQr() {  // nothing of the key lingers once the portal is closed
  std::memset(g_qrText, 0, sizeof(g_qrText));
  std::memset(g_qrModules, 0, sizeof(g_qrModules));
  g_qrOk = false;
}

// Black-on-white QR, the smallest version (3 or 4) that holds `text`; cached while the text is unchanged.
void drawQr(const char* text) {
  char* cached = g_qrText;
  uint8_t* modules = g_qrModules;
  QRCode& qr = g_qr;
  bool& ok = g_qrOk;
  if (std::strcmp(cached, text) != 0) {
    snprintf(cached, sizeof(g_qrText), "%s", text);
    ok = lgfx_qrcode_initText(&qr, modules, 3, ECC_MEDIUM, cached) == 0 ||
         lgfx_qrcode_initText(&qr, modules, 4, ECC_MEDIUM, cached) == 0;
  }
  if (!ok) return;
  int side = (qr.size + 2 * kQrQuiet) * kQrScale;
  gfx::fillRect(kQrX, kQrY, side, side, C_WHITE);
  for (uint8_t y = 0; y < qr.size; ++y) {
    for (uint8_t x = 0; x < qr.size; ++x) {
      if (!lgfx_qrcode_getModule(&qr, x, y)) continue;
      gfx::fillRect(kQrX + (kQrQuiet + x) * kQrScale, kQrY + (kQrQuiet + y) * kQrScale, kQrScale, kQrScale, C_BLACK);
    }
  }
}

// The key as four groups of four, under a caption, then the minutes left.
void drawKeyColumn(const char* caption, uint32_t now) {
  const char* k = portalKeyText();
  display::text(kColX, 12, caption, C_DIM, 1);
  for (int i = 0; i < 4 && std::strlen(k) >= size_t(4 * i + 4); ++i) {
    char g4[5];
    std::memcpy(g4, k + 4 * i, 4);
    g4[4] = '\0';
    display::text(kColX, 26 + 11 * i, g4, C_ACCENT, 1);
  }
  char s[16];
  snprintf(s, sizeof(s), "%lu min", (unsigned long)portalMinutesLeft(now));
  display::text(kColX, 96, s, C_DIM, 1);
}

void closePortal(AppContext& c, uint32_t now, const char* toast) {
  bool added = portalTakeWifiChanged();
  portalStop();
  forgetQr();
  c.scene = c.pet->needsName() ? Scene::Name : Scene::Settings;  // back to where it was opened
  if (c.phoneNamed) landNamed(c);
  if (toast) showToast(c, toast, now, 2500);
  bool stale = c.pet->s.settings.clock != pet::ClockState::Known || !net::lastSyncMs() ||
               now - net::lastSyncMs() > kResyncAfterPortalMs;
  if (net::haveCreds() && (added || stale)) {  // the radio is free again: fetch the time now
    c.syncRequested = net::startSync();
  }
}

// The pet was replaced: drop everything derived from the old one, then land like a fresh boot.
void finishRestore(AppContext& c, uint32_t now) {
  portalStop();
  forgetQr();
  c.anim = Anim::None;
  c.animFrame = 0;
  c.nuzzling = false;
  c.peekUntilMs = 0;
  c.grewUp[0] = '\0';  // the old pet's growth, not told yet
  clearNamePicker(c);
  c.rollPos = c.rollVel = 0.0f;
  c.rollX = 0;
  c.bankSplashFrames = 0;
  display::setFlipped(isFlipped(c));
  resetWeatherFx(c, c.pet->weather());
  c.saveTimer.saved(now);  // portalApplyStaged() already stored it
  if (c.pet->s.stage == pet::Stage::Dewstone) {
    c.scene = Scene::Hatch;
    c.hatchPhase = 0;
  } else {
    c.scene = Scene::Home;
    greet(c, now);
  }
  showToast(c, "backup restored!", now, 3000);
}

void drawConfirm(const AppContext& c, const pet::PetState& st) {
  gfx::frameRect(6, 16, 148, 88, C_WARN);
  display::text(80, 22, "Restore this backup?", C_WARN, 1);
  char l[32];
  snprintf(l, sizeof(l), "%s (%s)", st.name[0] ? st.name : "a Pebblit", pet::stageName(st.stage));
  display::text(80, 38, l, C_ACCENT, 1);
  display::text(80, 52, "it replaces the pet", C_TEXT, 1);
  display::text(80, 64, "on this Pebblit", C_TEXT, 1);
  display::text(80, 78, "settings stay put", C_DIM, 1);
  display::text(80, 90, "hold OK to restore", C_ACCENT, 1);
  softKeys(c, "No", "Hold OK", "No");
}

void drawHome(const AppContext& c, uint32_t now) {
  char url[64];
  if (pet::portalUrl(net::localIp(), portalKeyText(), url, sizeof(url))) drawQr(url);
  drawKeyColumn("scan me", now);
  const char* ip = net::localIp();  // typed fallback: "http://" + IP, split after the second dot
  const char* dot = std::strchr(ip, '.');
  dot = dot ? std::strchr(dot + 1, '.') : nullptr;
  char top[12];
  snprintf(top, sizeof(top), "%.*s", dot ? int(dot - ip + 1) : 11, ip);
  display::text(kColX, 72, top, C_TEXT, 1);
  display::text(kColX, 82, dot ? dot + 1 : "", C_TEXT, 1);
  softKeys(c, "Direct", "Close", "");
}

void drawDirect(const AppContext& c, uint32_t now) {
  if (!g_directUrl && net::directClients() > 0) g_directUrl = true;  // a phone joined: show the page QR
  if (g_directUrl) {
    char url[64];
    if (pet::portalUrl("192.168.4.1", portalKeyText(), url, sizeof(url))) drawQr(url);
    drawKeyColumn("2/2 open", now);
    softKeys(c, "", "Close", "WiFi");
    return;
  }
  char join[96];
  if (pet::wifiJoinText(net::apName(), net::apPass(), join, sizeof(join))) drawQr(join);
  display::text(kColX, 12, "1/2 join", C_DIM, 1);
  display::text(kColX, 30, "Pebblit-", C_ACCENT, 1);
  display::text(kColX, 40, "portal", C_ACCENT, 1);
  display::text(kColX, 58, "pass", C_DIM, 1);
  display::text(kColX, 68, net::apPass(), C_ACCENT, 1);
  char s[16];
  snprintf(s, sizeof(s), "%lu min", (unsigned long)portalMinutesLeft(now));
  display::text(kColX, 96, s, C_DIM, 1);
  softKeys(c, "", "Close", "Next");
}

}  // namespace

void openPhonePortal(AppContext& c, uint32_t now) {
  if (!portalStart(true, now)) {
    showToast(c, "WiFi busy, try again", now, 2500);
    return;
  }
  c.scene = Scene::PhonePortal;
  c.phoneNamed = false;
  g_directUrl = false;
}

void phonePortalStep(AppContext& c, uint32_t now) {
  portalLoop(now);
  if (!net::busy()) return closePortal(c, now, "WiFi failed");  // the link died (e.g. fallback refused)
  if (net::takeFellBack()) showToast(c, "no saved WiFi here: direct", now, 3000);
  if (portalTakeAlert()) showToast(c, "wrong key (old tab?)", now, 3000);
  if (portalTimedOut(now)) return closePortal(c, now, "phone portal closed");
  // A backup waiting for its answer keeps the portal open.
  if (c.phoneNamed && !portalStaged() && pet::timeReached(now, c.nameCloseMs)) closePortal(c, now, "named!");
}

void drawPhonePortal(AppContext& c, uint32_t now) {
  memset(display::fb, C_STRIP, sizeof(display::fb));
  statusStrip(c);
  if (const pet::PetState* st = portalStaged()) {
    drawConfirm(c, *st);
    return;
  }
  switch (net::link()) {
    case net::Link::Home: drawHome(c, now); break;
    case net::Link::Direct: drawDirect(c, now); break;
    default:
      display::text(80, 40, "looking for a saved", C_TEXT, 1);
      display::text(80, 52, "WiFi network...", C_TEXT, 1);
      softKeys(c, "", "Cancel", "");
      break;
  }
  drawToast(c, now);
}

void handlePhonePortal(AppContext& c, const Ev& e, uint32_t now) {
  if (portalStaged()) {
    if (e.b == Btn::M && e.k == Kind::Long) {
      if (portalApplyStaged(*c.pet, nowEpoch())) finishRestore(c, now);
      else showToast(c, "restore failed", now, 2500);
    } else if (e.k == Kind::Short) {
      portalDropStaged();
      showToast(c, "nothing was restored", now);
    }
    return;
  }
  if (e.k != Kind::Short) return;
  if (e.b == Btn::M) {
    closePortal(c, now, nullptr);
  } else if (e.b == Btn::L && net::link() == net::Link::Home) {  // untrusted network: own access point
    portalStop();
    g_directUrl = false;
    if (!portalStart(false, now)) closePortal(c, now, "WiFi busy, try again");
  } else if (e.b == Btn::R && net::link() == net::Link::Direct) {
    g_directUrl = !g_directUrl;
  }
}

}  // namespace app
