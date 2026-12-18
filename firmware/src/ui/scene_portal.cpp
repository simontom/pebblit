// Settings -> WiFi & phone (Features 4-5): joins a saved network (or opens its own), shows where to
// point the phone and the pairing code, then the on-device restore confirm.
#include <Arduino.h>

#include <cstdio>
#include <cstring>

#include "hal/display.h"
#include "hal/net.h"
#include "ui_internal.h"

namespace app {
namespace {

constexpr uint32_t kResyncAfterPortalMs = 12ul * 3600ul * 1000ul;

void closePortal(AppContext& c, uint32_t now, const char* toast) {
  bool added = portalTakeWifiChanged();
  portalStop();
  c.scene = Scene::Settings;
  if (toast) showToast(c, toast, now, 2500);
  bool stale = c.pet->s.settings.clock != pet::ClockState::Known || !net::lastSyncMs() ||
               now - net::lastSyncMs() > kResyncAfterPortalMs;
  if (net::haveCreds() && (added || stale)) {  // the radio is free again: fetch the time now
    c.syncRequested = true;
    net::startSync();
  }
}

// The pet was replaced: drop everything derived from the old one, then land like a fresh boot.
void finishRestore(AppContext& c, uint32_t now) {
  portalStop();
  c.anim = Anim::None;
  c.animFrame = 0;
  c.nuzzling = false;
  c.peekUntilMs = 0;
  c.sendOffAsked = false;
  c.rollPos = c.rollVel = 0.0f;
  c.rollX = 0;
  c.bankSplashFrames = 0;
  display::setFlipped(isFlipped(c));
  resetWeatherFx(c, c.pet->weather());
  c.dirty = c.urgentSave = false;  // portalApplyStaged() already stored it
  c.lastSaveMs = now;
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

void drawCodeAndTime(uint32_t now, int y) {
  char s[32];
  snprintf(s, sizeof(s), "code %s", portalCode());
  display::text(80, y, s, C_ACCENT, 1);
  snprintf(s, sizeof(s), "closes in %lu min", (unsigned long)portalMinutesLeft(now));
  display::text(80, y + 12, s, C_DIM, 1);
}

void drawHome(const AppContext& c, uint32_t now) {
  char s[40];
  display::text(80, 15, "Open on your phone:", C_DIM, 1);
  snprintf(s, sizeof(s), "http://%s", net::localIp());
  display::text(80, 27, s, C_ACCENT, 1);
  display::text(80, 39, "or pebblit.local", C_DIM, 1);
  snprintf(s, sizeof(s), "on %.18s", net::homeSsid());
  display::text(80, 51, s, C_TEXT, 1);
  drawCodeAndTime(now, 67);
  softKeys(c, "Direct", "Close", "");
}

void drawDirect(const AppContext& c, uint32_t now) {
  char s[32];
  display::text(80, 15, "Join WiFi on phone:", C_DIM, 1);
  display::text(80, 27, net::apName(), C_ACCENT, 1);
  snprintf(s, sizeof(s), "pass %s", net::apPass());
  display::text(80, 39, s, C_ACCENT, 1);
  display::text(80, 51, "open 192.168.4.1", C_DIM, 1);
  drawCodeAndTime(now, 67);
  softKeys(c, "", "Close", "");
}

}  // namespace

void openPhonePortal(AppContext& c, uint32_t now) {
  if (!portalStart(true, now)) {
    showToast(c, "WiFi busy, try again", now, 2500);
    return;
  }
  c.scene = Scene::PhonePortal;
}

void phonePortalStep(AppContext& c, uint32_t now) {
  portalLoop(now);
  if (!net::busy()) return closePortal(c, now, "WiFi failed");  // the link died (e.g. fallback refused)
  if (net::takeFellBack()) showToast(c, "no saved WiFi here: direct", now, 3000);
  if (portalTakeAlert()) showToast(c, "wrong code tried: new code", now, 3000);
  if (portalTimedOut(now)) closePortal(c, now, "phone portal closed");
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
    if (!portalStart(false, now)) closePortal(c, now, "WiFi busy, try again");
  }
}

}  // namespace app
