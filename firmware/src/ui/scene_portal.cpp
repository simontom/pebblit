// Phone portal screen (Feature 4): shows how to join, then the on-device restore confirm.
#include <Arduino.h>

#include <cstdio>
#include <cstring>

#include "hal/display.h"
#include "hal/net.h"
#include "ui_internal.h"

namespace app {
namespace {

void closePortal(AppContext& c, uint32_t now, const char* toast) {
  portalStop();
  c.scene = Scene::Settings;
  if (toast) showToast(c, toast, now, 2500);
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

}  // namespace

void openPhonePortal(AppContext& c, uint32_t now) {
  if (!portalStart(now)) {
    showToast(c, "WiFi busy, try again", now, 2500);
    return;
  }
  c.scene = Scene::PhonePortal;
}

void phonePortalStep(AppContext& c, uint32_t now) {
  portalLoop(now);
  if (portalTimedOut(now)) closePortal(c, now, "phone portal closed");
}

void drawPhonePortal(AppContext& c, uint32_t now) {
  memset(display::fb, C_STRIP, sizeof(display::fb));
  statusStrip(c);
  if (const pet::PetState* st = portalStaged()) {
    drawConfirm(c, *st);
    return;
  }
  display::text(80, 15, "Phone portal", C_TEXT, 1);
  display::text(80, 27, "Join WiFi on phone:", C_DIM, 1);
  display::text(80, 39, net::apName(), C_ACCENT, 1);
  char s[32];
  snprintf(s, sizeof(s), "pass: %s", net::apPass());
  display::text(80, 51, s, C_ACCENT, 1);
  display::text(80, 65, "Open 192.168.4.1", C_DIM, 1);
  snprintf(s, sizeof(s), "closes in %lu min", (unsigned long)portalMinutesLeft(now));
  display::text(80, 81, s, C_TEXT, 1);
  drawToast(c, now);
  softKeys(c, "", "Close", "");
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
  if (e.b == Btn::M && e.k == Kind::Short) closePortal(c, now, nullptr);
}

}  // namespace app
