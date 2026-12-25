#include "ui_internal.h"

#include <Arduino.h>
#include <sys/time.h>

#include <cstdio>
#include <ctime>

#include "hal/buttons.h"
#include "hal/display.h"
#include "hal/mood_light.h"
#include "party_ui.h"

namespace app {

namespace {

struct Mood {
  uint8_t r, g, b;
  uint16_t periodMs;  // 0 = flicker
};

Mood currentMood(const AppContext& c) {
  const auto& s = c.pet->s;
  if (s.stage == pet::Stage::Dewstone) return {255, 184, 92, 4000};
  if (s.dormant) return {204, 164, 255, 4000};
  if (s.sick) return {255, 140, 132, 0};
  if (c.pet->asleep()) return {204, 164, 255, 5000};
  switch (c.pet->topNeed()) {
    case pet::Need::Hungry: return {255, 140, 132, 1500};
    case pet::Need::Tired: return {204, 164, 255, 2500};
    case pet::Need::Mossy:
    case pet::Need::Bored: return {150, 222, 255, 1500};
    default: return {255, 184, 92, 4000};
  }
}

}  // namespace

uint32_t nowEpoch() { return uint32_t(time(nullptr)); }

void setEpoch(uint32_t e) {
  timeval tv{time_t(e), 0};
  settimeofday(&tv, nullptr);
}

const art::Sprite& souvenirArt(int i) {
  static const art::Sprite* const kArt[pet::rules::kSouvenirCount] = {
      &art::sv_glass, &art::sv_shell, &art::sv_feather, &art::sv_acorn, &art::sv_twig,
      &art::sv_pebble, &art::sv_pod,  &art::sv_wing,    &art::sv_fossil, &art::sv_wool};
  return *kArt[i >= 0 && i < pet::rules::kSouvenirCount ? i : 0];
}

void showFindToast(AppContext& c, int souvenir, const char* s, uint32_t now, uint32_t ms) {
  showToast(c, s, now, ms);
  c.toastIcon = int8_t(souvenir);
}

void showToast(AppContext& c, const char* s, uint32_t now, uint32_t ms) {
  snprintf(c.toast, sizeof(c.toast), "%s", s);
  c.toastIcon = -1;
  uint32_t until = now + (ms < kUiTimerMaxMs ? ms : kUiTimerMaxMs);
  c.toastUntilMs = until ? until : 1u;
}

void startAnim(AppContext& c, Anim a) {
  c.anim = a;
  c.animFrame = 0;
}

void formatDate(const AppContext& c, uint32_t epoch, char* out, size_t n, bool withYear) {  // dd.mm.yyyy or dd.mm., local time
  time_t t = time_t(int64_t(epoch) + c.pet->s.settings.tzOffsetSec);
  struct tm tmv;
  gmtime_r(&t, &tmv);
  if (withYear) {
    snprintf(out, n, "%02d.%02d.%04d", tmv.tm_mday % 100, (tmv.tm_mon + 1) % 100, (tmv.tm_year + 1900) % 10000);
  } else {
    snprintf(out, n, "%02d.%02d.", tmv.tm_mday % 100, (tmv.tm_mon + 1) % 100);
  }
}

int localMinutes(const AppContext& c, uint32_t epoch) {
  int64_t l = int64_t(epoch) + c.pet->s.settings.tzOffsetSec;
  return int(((l % 86400) + 86400) % 86400) / 60;
}

void showGlow(uint8_t entry, const pet::MotifGlow& glow) {
  const uint8_t* rgb = kGlowRgb[glow.colour & 3];
  const int k = glow.dip ? 300 : 1000;
  gfx::setColour(entry, uint8_t(rgb[0] * k / 1000), uint8_t(rgb[1] * k / 1000), uint8_t(rgb[2] * k / 1000));
}

void animateSeam(const AppContext& c, uint32_t now, uint16_t brightOverride) {
  Mood m = currentMood(c);
  uint32_t k;
  if (c.greetEndMs != c.greetStartMs && pet::inTimeWindow(now, c.greetStartMs, c.greetEndMs)) {  // glow motif plays on seam
    pet::Pet::MotifStep motif[pet::kMotifSteps];
    for (int i = 0; i < pet::kMotifSteps; ++i) motif[i] = c.pet->motif(i);
    const pet::MotifGlow glow = pet::motifAt(motif, now - c.greetStartMs);
    if (glow.on) {
      showGlow(C_SEAM, glow);
      return;
    }
  }
  if (brightOverride) {
    k = brightOverride;
  } else if (m.periodMs == 0) {
    k = 500 + esp_random() % 500;  // irregular flicker (sick); cosmetic randomness never touches the pet RNG
  } else {
    uint32_t t = now % m.periodMs, h = m.periodMs / 2;
    uint32_t tri = t < h ? t : m.periodMs - t;
    k = (c.pet->s.dormant ? 300 : 650) + tri * 350 / h;
  }
  if (k > 1000) k = 1000;
  gfx::setColour(C_SEAM, m.r * k / 1000, m.g * k / 1000, m.b * k / 1000);
}

void updateLed(const AppContext& c) {
  auto& ml = hal::moodLight();
  if (c.screenOn) {
    hal::MoodPattern cur = ml.get();
    if (cur != hal::MoodPattern::StormPulse && cur != hal::MoodPattern::Blink && cur != hal::MoodPattern::Test) {
      ml.set(hal::MoodPattern::Off);
    }
    return;
  }
  const auto& s = c.pet->s;
  bool quiet = c.pet->inQuietHours(nowEpoch());
  if (s.stage == pet::Stage::Dewstone) ml.set(hal::MoodPattern::Off);
  else if (s.sick) ml.set(hal::MoodPattern::SickPulse);
  else if (s.dormant) ml.set(hal::MoodPattern::Breathe);
  else if (!quiet && !c.pet->asleep() && c.pet->topNeed() != pet::Need::None && c.pet->topNeed() != pet::Need::Tired) {
    ml.set(hal::MoodPattern::NeedPulse);
  } else {
    ml.set(hal::MoodPattern::Off);
  }
}

void softKeys(const AppContext& c, const char* l, const char* m, const char* r) {
  static const int kX[3] = {0, 53, 107}, kW[3] = {53, 54, 53};
  const char* labels[3] = {l, m, r};
  gfx::fillRect(0, 108, display::W, 20, C_BLACK);
  for (int i = 0; i < 3; ++i) {
    if (!labels[i] || !*labels[i]) continue;
    buttons::Id phys = (isFlipped(c) && i != 1) ? buttons::Id(2 - i) : buttons::Id(i);
    bool held = buttons::held(phys);
    gfx::fillRect(kX[i] + 1, 110, kW[i] - 2, 16, held ? C_CELL_HELD : C_CELL);
    gfx::frameRect(kX[i] + 1, 110, kW[i] - 2, 16, C_BORDER);
    if (labels[i][0] == '^' && !labels[i][1]) {
      int cx = kX[i] + kW[i] / 2;
      for (int row = 0; row < 5; ++row) gfx::fillRect(cx - row, 115 + row, row * 2 + 1, 1, C_TEXT);
    } else if (labels[i][0] == 'v' && !labels[i][1]) {
      int cx = kX[i] + kW[i] / 2;
      for (int row = 0; row < 5; ++row) gfx::fillRect(cx - (4 - row), 115 + row, (4 - row) * 2 + 1, 1, C_TEXT);
    } else {
      display::text(kX[i] + kW[i] / 2, 114, labels[i], C_TEXT, 1);
    }
  }
  // long-press fill (Home: RIGHT = screen off; elsewhere: MIDDLE = back)
  uint32_t nowMs = millis();
  if (c.scene == Scene::Home && !c.pet->s.dormant && c.rightDown && r && *r) {
    uint32_t t = nowMs - c.rightDownMs;
    if (t > 120) gfx::fillRect(kX[2] + 1, 124, (int)((kW[2] - 2) * (t > 400 ? 400 : t) / 400), 2, C_ACCENT);
  } else if (c.scene != Scene::Home && c.midDown && !c.midLongFired) {
    uint32_t t = nowMs - c.midDownMs;
    if (t > 150) gfx::fillRect(54, 124, (int)(52 * (t > 600 ? 600 : t) / 600), 2, C_ACCENT);
  }
}

void statusStrip(const AppContext& c) {
  if (partyGameRuns() && friendVisit().round().mineOnTable()) return drawGameChips();
  gfx::fillRect(0, 0, display::W, 12, C_STRIP);
  char clk[8];
  auto cs = c.pet->s.settings.clock;
  if (cs == pet::ClockState::None) {
    snprintf(clk, sizeof(clk), "--:--");
  } else {
    int m = localMinutes(c, nowEpoch());
    snprintf(clk, sizeof(clk), "%s%02d:%02d", cs == pet::ClockState::Approx ? "~" : "", m / 60, m % 60);
  }
  int endX = 3 + display::text(3, 2, clk, C_DIM);
  if (cs != pet::ClockState::None) {  // today's date, short (dd.mm.), right after the time
    char d[24];
    formatDate(c, nowEpoch(), d, sizeof(d), false);
    endX = endX + 5 + display::text(endX + 5, 2, d, C_DIM);
  }
  if (c.pet->s.settings.paused) display::text(endX + 4, 2, "II", C_DIM);
  display::text(122, 2, c.pet->s.name[0] ? c.pet->s.name : "Pebblit", C_TEXT, 1);
  // mood dot: same LUT entry as the glow-seam
  gfx::fillEllipse(display::W - 9, 5, 3, 3, C_SEAM);
}

void drawPips(int x, int y, const art::Sprite& glyph, uint8_t value, const char* label) {
  if (label) {  // name first, then glyph + pips
    display::text(x, y - 1, label, C_DIM);
    x += 40;
  }
  gfx::blit(glyph, x, y, 1);
  int n = (value + 10) / 20;  // 0..5
  for (int i = 0; i < 5; ++i) gfx::fillRect(x + 10 + i * 8, y + 1, 6, 4, i < n ? C_TEXT : C_CELL);
}

void drawToast(AppContext& c, uint32_t now) {
  if (!c.toast[0]) return;
  if (!activeDeadline(now, c.toastUntilMs)) {
    c.toast[0] = '\0';
    return;
  }
  const int text = display::textWidth(c.toast) + 8;
  // a found souvenir shows its picture before the text, when both fit the screen
  const int icon = c.toastIcon >= 0 && text + 14 <= 156 ? 14 : 0;
  int w = text + icon;
  gfx::fillRect(80 - w / 2, 16, w, 12, C_CELL);
  gfx::frameRect(80 - w / 2, 16, w, 12, C_BORDER);
  if (icon) gfx::blit(souvenirArt(c.toastIcon), 80 - w / 2 + 2, 16, 1);
  display::text(80 + icon / 2, 18, c.toast, C_TEXT, 1);
}

}  // namespace app
