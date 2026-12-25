#include "ui_internal.h"
#include <Arduino.h>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include "hal/display.h"
#include "hal/imu.h"
#include "hal/net.h"
#include "hal/save.h"

namespace app {
namespace {

using pet::Stage;

enum SetId : uint8_t {
  S_CLOCK, S_ZONE, S_SUMMER, S_QFROM, S_QUNTIL, S_PAUSE, S_PORTAL, S_SYNC, S_MOTION, S_ROTATE, S_NEW, S_ABOUT,
  S_COUNT
};
const char* kSettings[] = {"Clock",        "Time zone",  "Summer time", "Quiet from", "Quiet until", "Pause",
                           "WiFi & phone", "Sync time",  "Motion setup", "Rotate 180", "Reset pet", "About"};
constexpr int kSettingCount = S_COUNT;
static_assert(S_COUNT == sizeof(kSettings) / sizeof(kSettings[0]), "kSettings size mismatch");
bool editable(int i) { return i == S_ZONE || i == S_QFROM || i == S_QUNTIL; }

void settingValue(const AppContext& c, int i, char* v, size_t n) {
  const auto& st = c.pet->s.settings;
  v[0] = 0;
  switch (i) {
    case S_ZONE: snprintf(v, n, "UTC%+d", st.zoneHours); break;
    case S_SUMMER: snprintf(v, n, "%s", st.euSummer ? "EU auto" : "off"); break;
    case S_QFROM: snprintf(v, n, "%02d:00", st.quietStartMin / 60); break;
    case S_QUNTIL: snprintf(v, n, "%02d:00", st.quietEndMin / 60); break;
    case S_PAUSE: snprintf(v, n, "%s", st.paused ? "on" : "off"); break;
    case S_SYNC:
      if (net::state() == net::State::Syncing) snprintf(v, n, "syncing...");
      else if (net::lastSyncMs()) snprintf(v, n, "%lum ago", (unsigned long)((millis() - net::lastSyncMs()) / 60000));
      else snprintf(v, n, "%s", net::haveCreds() ? "not yet" : "-");
      break;
    case S_PORTAL: snprintf(v, n, "%u saved", net::credCount()); break;
    case S_MOTION: snprintf(v, n, "%s", !imu::ok() ? "no sensor" : c.motion.cal().valid ? "done" : "not set"); break;
    case S_ROTATE: snprintf(v, n, "%s", st.rotateMode == 1 ? "on" : st.rotateMode == 2 ? "auto" : "off"); break;
    case S_NEW: snprintf(v, n, "..."); break;
    case S_ABOUT: snprintf(v, n, "v0.9"); break;
    default: break;
  }
}

void drawSettings(AppContext& c, uint32_t now) {
  memset(display::fb, C_STRIP, sizeof(display::fb));
  statusStrip(c);
  constexpr int kRows = 6;
  if (c.settingsIdx < c.settingsTop) c.settingsTop = c.settingsIdx;
  if (c.settingsIdx >= c.settingsTop + kRows) c.settingsTop = c.settingsIdx - kRows + 1;
  char v[24];
  for (int r = 0; r < kRows && c.settingsTop + r < kSettingCount; ++r) {
    int i = c.settingsTop + r, y = 18 + r * 15;
    if (i == c.settingsIdx) gfx::fillRect(4, y - 3, 148, 13, c.editing ? C_CELL_HELD : C_CELL);
    display::text(8, y, kSettings[i], i == c.settingsIdx ? C_TEXT : C_DIM);
    settingValue(c, i, v, sizeof(v));
    display::text(148, y, v, C_TEXT, 2);
  }
  int h = 90 * kRows / kSettingCount, y0 = 15 + 90 * c.settingsTop / kSettingCount;
  gfx::fillRect(155, 15, 2, 90, C_CELL);
  gfx::fillRect(155, y0, 2, h, C_TEXT);
  drawToast(c, now);
  if (c.editing) softKeys(c, "-", "Save", "+");
  else softKeys(c, "Up", "OK", "Down");
}

void drawResetAsk(const AppContext& c) {
  memset(display::fb, C_STRIP, sizeof(display::fb)); statusStrip(c);
  gfx::frameRect(6, 16, 148, 88, C_WARN);
  display::text(80, 22, "Really reset?", C_WARN, 1);
  char l[32]; snprintf(l, sizeof(l), "%s and all", c.pet->s.name[0] ? c.pet->s.name : "your Pebblit");
  display::text(80, 38, l, C_TEXT, 1);
  display::text(80, 50, "its progress will be", C_TEXT, 1);
  display::text(80, 62, "erased for good.", C_TEXT, 1);
  display::text(80, 78, "a new Dewstone appears", C_DIM, 1);
  display::text(80, 90, "hold OK to erase", C_ACCENT, 1);
  softKeys(c, "No", "Hold OK", "No");
}

int monthDays(int m, int y) {
  static const int8_t k[12] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
  return m == 2 && ((y % 4 == 0 && y % 100 != 0) || y % 400 == 0) ? 29 : k[(m - 1) % 12];
}

void drawClockSet(const AppContext& c) {
  memset(display::fb, C_STRIP, sizeof(display::fb));
  display::text(80, 4, "Set the clock", C_TEXT, 1);
  char s[16];
  struct F { int x, y, w; const char* label; } f[5] = {
      {56, 26, 36, "hour"}, {104, 26, 36, "min"}, {36, 62, 30, "day"}, {80, 62, 30, "month"}, {128, 62, 44, "year"}};
  for (int i = 0; i < 5; ++i) {
    if (i == c.csField) gfx::fillRect(f[i].x - f[i].w / 2, f[i].y - 4, f[i].w, 16, C_CELL);
    int v = i == 0 ? c.csHour : i == 1 ? c.csMin : i == 2 ? c.csDay : i == 3 ? c.csMon : c.csYear;
    snprintf(s, sizeof(s), i == 4 ? "%04d" : "%02d", v % 10000);
    display::text(f[i].x, f[i].y, s, C_TEXT, 1);
    display::text(f[i].x, f[i].y + 14, f[i].label, C_DIM, 1);
  }
  display::text(80, 26, ":", C_TEXT, 1);
  display::text(58, 62, ".", C_TEXT, 1);
  display::text(102, 62, ".", C_TEXT, 1);
  display::text(80, 94, net::state() == net::State::Syncing ? "fetching the time..." : "M long = skip", C_DIM, 1);
  softKeys(c, "-", c.csField < 4 ? "Next" : "Done", "+");
}

// The name wheel: A-Z, then the two ways out.
constexpr char kPickLetters[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZ";
enum NamePick : int { kPickDone = 26, kPickPhone, kPickCount };
static_assert(sizeof(kPickLetters) - 1 == kPickDone, "the letters come first on the wheel");

void drawName(AppContext& c, uint32_t now) {
  drawStage(c, now);
  statusStrip(c);
  gfx::fillRect(10, 18, 140, 70, C_STRIP);
  gfx::frameRect(10, 18, 140, 70, C_BORDER);
  if (!activeDeadline(now, c.toastUntilMs)) display::text(80, 24, "Name your pebble", C_TEXT, 1);  // a toast sits here
  char shown[12], ch[8];
  snprintf(shown, sizeof(shown), "%s", c.nameBuf);
  display::text(80, 44, shown, C_TEXT, 1);
  if (c.nameChar == kPickDone) snprintf(ch, sizeof(ch), "[done]");
  else if (c.nameChar == kPickPhone) snprintf(ch, sizeof(ch), "[phone]");
  else snprintf(ch, sizeof(ch), "%c", kPickLetters[c.nameChar]);
  gfx::fillRect(56, 56, 48, 20, C_CELL);
  display::text(80, 62, ch, C_ACCENT, 1);
  display::text(80, 80, "M long = delete", C_DIM, 1);
  drawToast(c, now);
  softKeys(c, "<", "OK", ">");
}

void drawHatch(AppContext& c, uint32_t now) {
  gfx::nightPalette(false, c.pet->s.roomTheme);
  gfx::sickTint(false);
  gfx::blitStage(art::riverbank, 0, 0);
  const art::Sprite* stone =
      c.hatchPhase >= 3 ? &art::dewstone_eyes : c.hatchPhase >= 1 ? &art::dewstone_glow : &art::dewstone_dark;
  bool wobbling = activeDeadline(now, c.hatchWobbleUntil);
  int wob = wobbling ? ((now / 80) % 2 ? 1 : -1) : 0;
  int rise = c.hatchPhase >= 3 ? -4 : c.hatchPhase == 2 ? -int((now - c.hatchPhaseMs) / 400) : 0;
  if (rise < -4) rise = -4;
  gfx::blitStage(*stone, 24 + wob, 22 + 4 + rise);  // rises to the (24,22) anchor
  if (wobbling) {
    int r = int(12 + (c.hatchWobbleUntil - now) / 40 % 10);
    gfx::fillRect(80 - r * 2, gfx::STAGE_Y + 92, r * 4, 1, E_FOAM);
  }
  gfx::blitStage((c.frame / 4) % 2 ? art::waterline1 : art::waterline0, (gfx::STAGE_LW - 48) / 2, 38);
  uint32_t k = c.hatchPhase >= 2 ? 1000 : 300;
  if (c.hatchPhase == 1) k = 300 + uint32_t(700ull * (now - c.hatchStartMs) / (pet::rules::kDewstoneMin * 60000ull));
  animateSeam(c, now, uint16_t(k > 1000 ? 1000 : k));
  statusStrip(c);
  const bool toast = activeDeadline(now, c.toastUntilMs);  // it covers the first line
  if (c.hatchPhase == 0) {
    gfx::fillRect(0, 13, display::W, 27, C_STRIP);
    if (!toast) display::text(80, 16, "a stone in the shallows", C_TEXT, 1);
    display::text(80, 28, "hold Wait: settings", C_DIM, 1);
  } else if (c.hatchPhase == 1 && !toast) {
    uint32_t left = (pet::rules::kDewstoneMin * 60000ul - (now - c.hatchStartMs)) / 1000;
    char t[32];
    snprintf(t, sizeof(t), "warming up... %lu:%02lu", (unsigned long)(left / 60), (unsigned long)(left % 60));
    display::text(80, 16, t, C_TEXT, 1);
  }
  drawToast(c, now);
  softKeys(c, "Nudge", "Listen", "Wait");
}

const char* kMsPrompt[4] = {"hold it flat, screen up", "tilt it to the LEFT", "tilt it to the RIGHT",
                            "turn it screen DOWN"};

void drawMotionSetup(AppContext& c, uint32_t now) {
  memset(display::fb, C_STRIP, sizeof(display::fb)); statusStrip(c);
  display::text(80, 18, "Motion setup", C_TEXT, 1);
  char s[24]; snprintf(s, sizeof(s), "step %d of 4", c.msStep + 1);
  display::text(80, 34, s, C_DIM, 1);
  display::text(80, 52, kMsPrompt[c.msStep < 4 ? c.msStep : 3], C_ACCENT, 1);
  display::text(80, 70, c.msCaptureAt ? "hold still..." : "then press MIDDLE", C_DIM, 1);
  if (c.msStep == 3) display::text(80, 84, "(MIDDLE is at the bottom)", C_DIM, 1);
  drawToast(c, now); softKeys(c, "", c.msCaptureAt ? "..." : "Ready", "");
}

void finishName(AppContext& c) {
  c.pet->giveName(c.nameLen ? c.nameBuf : "PIP");
  markDirty(true);
  landNamed(c);
}

void applyClock(AppContext& c, bool skip) {
  uint32_t old = nowEpoch();
  auto& st = c.pet->s.settings;
  if (skip) {
    if (st.clock == pet::ClockState::Known) st.clock = pet::ClockState::Approx;
  } else {
    int64_t local = int64_t(pet::daysFromCivil(c.csYear, unsigned(c.csMon), unsigned(c.csDay))) * 86400 +
                    c.csHour * 3600 + c.csMin * 60;
    uint32_t e = uint32_t(local - st.tzOffsetSec);
    c.pet->updateTz(e);
    e = uint32_t(local - st.tzOffsetSec);
    setEpoch(e); c.pet->onClockStepped(old, e); st.clock = pet::ClockState::Known;
  }
  markDirty(true);
  c.scene = c.pet->s.stage == Stage::Dewstone ? Scene::Hatch : Scene::Home;
}

void handleSettings(AppContext& c, const Ev& e, uint32_t now) {
  auto& st = c.pet->s.settings;
  if (e.k == Kind::Long && e.b == Btn::M) {
    if (c.editing) markDirty(true);  // edits apply live, so leaving mid-edit keeps them
    c.editing = false;
    c.scene = c.pet->s.stage == Stage::Dewstone ? Scene::Hatch : Scene::Home;
    return;
  }
  if (e.k != Kind::Short && e.k != Kind::Repeat) return;
  if (c.editing) {
    if (e.b == Btn::M) { c.editing = false; c.pet->updateTz(nowEpoch()); markDirty(true); }
    else {
      int d = e.b == Btn::R ? 1 : -1;
      if (c.settingsIdx == S_ZONE)
        st.zoneHours = int8_t(st.zoneHours + d > 14 ? -12 : st.zoneHours + d < -12 ? 14 : st.zoneHours + d);
      else {
        uint16_t& v = c.settingsIdx == S_QFROM ? st.quietStartMin : st.quietEndMin;
        v = uint16_t((v / 60 + (d > 0 ? 1 : 23)) % 24 * 60);
      }
    }
    return;
  }
  if (e.b == Btn::L) { c.settingsIdx = (c.settingsIdx + kSettingCount - 1) % kSettingCount; return; }
  if (e.b == Btn::R) { c.settingsIdx = (c.settingsIdx + 1) % kSettingCount; return; }
  if (e.b != Btn::M || e.k != Kind::Short) return;
  if (editable(c.settingsIdx)) { c.editing = true; return; }
  switch (c.settingsIdx) {
    case S_CLOCK: enterClockSet(c); break;
    case S_SUMMER: st.euSummer = !st.euSummer; c.pet->updateTz(nowEpoch()); markDirty(true); break;
    case S_PAUSE:
      st.paused = !st.paused; markDirty(true);
      showToast(c, st.paused ? "napping in the moss bed" : "welcome back", now);
      break;
    case S_PORTAL: openPhonePortal(c, now); break;
    case S_SYNC:
      if (!net::haveCreds()) showToast(c, "add WiFi: WiFi & phone", now);
      else if (net::startSync()) c.syncRequested = true;
      else showToast(c, "WiFi busy, try again", now);
      break;
    case S_MOTION: if (imu::ok()) { c.scene = Scene::MotionSetup; c.msStep = 0; c.msCaptureAt = 0; } break;
    case S_ROTATE:
      st.rotateMode = uint8_t((st.rotateMode + 1) % 3);
      if (st.rotateMode == 2 && (!imu::ok() || !c.motion.cal().valid)) showToast(c, "do Motion setup for auto", now, 2500);
      display::setFlipped(isFlipped(c)); markDirty(true);
      break;
    case S_NEW: c.scene = Scene::ResetAsk; break;  // destructive: its own confirm screen
    case S_ABOUT: { char m[32]; snprintf(m, sizeof(m), "MAC %s", net::macAddr()); showToast(c, m, now, 5000); break; }
    default: break;
  }
}

}  // namespace

void enterClockSet(AppContext& c) {
  c.csBaseEpoch = nowEpoch();
  int m = localMinutes(c, c.csBaseEpoch);
  c.csHour = m / 60; c.csMin = m % 60;
  time_t t = time_t(int64_t(c.csBaseEpoch) + c.pet->s.settings.tzOffsetSec);
  struct tm tmv; gmtime_r(&t, &tmv);
  c.csDay = tmv.tm_mday; c.csMon = tmv.tm_mon + 1; c.csYear = tmv.tm_year + 1900;
  c.csField = 0; c.scene = Scene::ClockSet;
}

void clearNamePicker(AppContext& c) {
  c.nameLen = 0;
  c.nameBuf[0] = '\0';
  c.nameChar = 0;
}

void landNamed(AppContext& c) {
  clearNamePicker(c);
  c.scene = Scene::Home;
  if (!c.pet->asleep() && !c.pet->s.dormant) startAnim(c, Anim::Happy);  // a late name may find it asleep
}

void enterSettings(AppContext& c) { c.settingsIdx = 0; c.editing = false; c.scene = Scene::Settings; }

void hatchStep(AppContext& c, uint32_t now) {
  if (c.hatchPhase == 1 && now - c.hatchStartMs >= pet::rules::kDewstoneMin * 60000ull) { c.hatchPhase = 2; c.hatchPhaseMs = now; }
  else if (c.hatchPhase == 2 && now - c.hatchPhaseMs > 2000) { c.hatchPhase = 3; c.hatchPhaseMs = now; }
  else if (c.hatchPhase == 3 && now - c.hatchPhaseMs > 1500) {
    c.pet->hatch(); markDirty(true);
    c.hatchPhase = 0;
    clearNamePicker(c);
    c.scene = Scene::Name;
  }
}

void motionSetupStep(AppContext& c, uint32_t now) {
  if (!c.msCaptureAt || !pet::timeReached(now, c.msCaptureAt)) return;
  for (int a = 0; a < 3; ++a) c.msSum[a] += c.lastAcc[a];
  ++c.msN;
  if (now - c.msCaptureAt < 1000) return;
  for (int a = 0; a < 3; ++a) c.msAvg[c.msStep][a] = int16_t(c.msSum[a] / (c.msN ? c.msN : 1));
  Serial.printf("motion setup %d: %d %d %d\n", c.msStep, c.msAvg[c.msStep][0], c.msAvg[c.msStep][1], c.msAvg[c.msStep][2]);
  c.msCaptureAt = 0;
  if (++c.msStep < 4) return;
  pet::ImuCal cal;
  int best = -1;
  for (int a = 0; a < 3; ++a) {  // up axis: biggest change flat -> face down
    int d = abs(c.msAvg[0][a] - c.msAvg[3][a]);
    if (d > best) { best = d; cal.upAxis = uint8_t(a); }
  }
  cal.upSign = c.msAvg[0][cal.upAxis] > c.msAvg[3][cal.upAxis] ? 1 : -1;
  best = -1;
  for (int a = 0; a < 3; ++a) {  // tilt axis: biggest change left -> right (not the up axis)
    if (a == cal.upAxis) continue;
    int d = abs(c.msAvg[2][a] - c.msAvg[1][a]);
    if (d > best) { best = d; cal.tiltAxis = uint8_t(a); }
  }
  cal.tiltSign = c.msAvg[2][cal.tiltAxis] > c.msAvg[1][cal.tiltAxis] ? 1 : -1;
  cal.valid = best > 300;
  if (cal.valid) { c.motion.setCal(cal); imu::storeCal(cal); }
  Serial.printf("motion cal: tilt axis %d sign %d, up axis %d sign %d, %s\n", cal.tiltAxis, cal.tiltSign, cal.upAxis,
                cal.upSign, cal.valid ? "saved" : "FAILED (tilt more)");
  showToast(c, cal.valid ? "motion learned!" : "tilt a bit more", now, 2500);
  c.scene = Scene::Settings;
}

void drawSetupScene(AppContext& c, uint32_t now) {
  switch (c.scene) {
    case Scene::Hatch: drawHatch(c, now); break;
    case Scene::Name: drawName(c, now); break;
    case Scene::ClockSet: drawClockSet(c); break;
    case Scene::Settings: drawSettings(c, now); break;
    case Scene::ResetAsk: drawResetAsk(c); break;
    case Scene::MotionSetup: drawMotionSetup(c, now); break;
    default: break;
  }
}

void handleSetupScene(AppContext& c, const Ev& e, uint32_t now) {
  switch (c.scene) {
    case Scene::Settings: handleSettings(c, e, now); break;
    case Scene::MotionSetup:
      if (e.b == Btn::M && e.k == Kind::Long) { c.scene = Scene::Settings; break; }
      if (e.b == Btn::M && e.k == Kind::Short && !c.msCaptureAt && c.msStep < 4) {
        uint32_t cap = now + 1500u; c.msCaptureAt = cap ? cap : 1u;
        c.msSum[0] = c.msSum[1] = c.msSum[2] = 0; c.msN = 0;
      }
      break;
    case Scene::ResetAsk:
      if (e.b == Btn::M && e.k == Kind::Long) { Serial.println("reset from settings"); save::erase(); delay(100); ESP.restart(); }
      else if (e.k == Kind::Short) { c.scene = Scene::Settings; showToast(c, "nothing was erased", now); }
      break;
    case Scene::ClockSet: {
      if (e.b == Btn::M && e.k == Kind::Long) { applyClock(c, true); break; }
      int step = (e.k == Kind::Short || e.k == Kind::Repeat) ? (e.b == Btn::L ? -1 : e.b == Btn::R ? 1 : 0) : 0;
      if (step) {
        if (c.csField == 0) c.csHour = (c.csHour + step + 24) % 24;
        if (c.csField == 1) c.csMin = (c.csMin + step * (e.k == Kind::Repeat ? 5 : 1) + 60) % 60;
        if (c.csField == 2) c.csDay = (c.csDay - 1 + step + monthDays(c.csMon, c.csYear)) % monthDays(c.csMon, c.csYear) + 1;
        if (c.csField == 3) c.csMon = (c.csMon - 1 + step + 12) % 12 + 1;
        if (c.csField == 4) c.csYear = c.csYear + step < 2024 ? 2024 : c.csYear + step > 2099 ? 2099 : c.csYear + step;
        if (c.csDay > monthDays(c.csMon, c.csYear)) c.csDay = monthDays(c.csMon, c.csYear);
      }
      if (e.b == Btn::M && e.k == Kind::Short) { if (c.csField < 4) ++c.csField; else applyClock(c, false); }
      break;
    }
    case Scene::Name:
      if (e.b == Btn::L && (e.k == Kind::Short || e.k == Kind::Repeat))
        c.nameChar = (c.nameChar + kPickCount - 1) % kPickCount;
      if (e.b == Btn::R && (e.k == Kind::Short || e.k == Kind::Repeat)) c.nameChar = (c.nameChar + 1) % kPickCount;
      if (e.b == Btn::M && e.k == Kind::Short) {
        if (c.nameChar == kPickPhone) openPhonePortal(c, now);
        else if (c.nameChar == kPickDone || c.nameLen == 8) finishName(c);
        else {
          c.nameBuf[c.nameLen++] = char('A' + c.nameChar);
          c.nameBuf[c.nameLen] = 0;
          if (c.nameLen == 8) c.nameChar = kPickDone;
        }
      }
      if (e.b == Btn::M && e.k == Kind::Long && c.nameLen) c.nameBuf[--c.nameLen] = 0;
      break;
    case Scene::Hatch:
      if (e.b == Btn::R && (e.k == Kind::Repeat || e.k == Kind::Long)) {  // a held RIGHT sends Repeat
        enterSettings(c);
        swallowHeldButtons(c);  // still held: it must not scroll the list
        break;
      }
      if (e.k != Kind::Short) break;
      if (c.hatchPhase == 0) { c.hatchPhase = 1; c.hatchStartMs = now; }
      if (e.b != Btn::R) { uint32_t w = now + 500; c.hatchWobbleUntil = w ? w : 1u; }
      if (e.b == Btn::M) showToast(c, "...a faint hum", now);
      if (e.b == Btn::R) showToast(c, "you wait quietly", now);
      break;
    default: break;
  }
}

}  // namespace app
