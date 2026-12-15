#include "ui_internal.h"

#include <Arduino.h>

#include <array>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>

#include "gestures.h"
#include "hal/buttons.h"
#include "hal/display.h"
#include "hal/imu.h"
#include "hal/led.h"
#include "hal/net.h"
#include "hal/save.h"

namespace app {

namespace {

using pet::Need;
using pet::Reaction;
using pet::Season;
using pet::Sleep;
using pet::Stage;
using pet::Weather;

AppContext g_ctx;
const char* kWeights[3] = {"acorn", "pebble", "river stone"};

void greet(uint32_t now);
void drawMotionSetup(uint32_t now);
void finishSendOff(uint32_t now);

// ---------------------------------------------------------------- input (gesture layer)
pet::InputGestures gestures;  // tested in test/test_gestures
Ev queue[8];
uint8_t qHead = 0, qLen = 0;
bool swallowNextLeftShort = false;

void pollGestures(uint32_t now) {
  buttons::poll(now);
  bool flip = isFlipped(g_ctx);
  bool lHeld = buttons::held(flip ? buttons::RIGHT : buttons::LEFT);
  bool mHeld = buttons::held(buttons::MID);
  bool rHeld = buttons::held(flip ? buttons::LEFT : buttons::RIGHT);
  gestures.update(now, lHeld, mHeld, rHeld);
  pet::InputEvent ie;
  while (gestures.next(ie)) {
    g_ctx.motion.buttonEdge(now);
    Btn b = Btn(uint8_t(ie.button));
    switch (ie.press) {
      case pet::Press::Down:
        g_ctx.lastInputMs = now;  // any press keeps the screen on (counted from the last activity)
        if (b == Btn::M) { g_ctx.midDown = true; g_ctx.midLongFired = false; g_ctx.midDownMs = now; }
        if (b == Btn::R) { g_ctx.rightDown = true; g_ctx.rightDownMs = now; }
        if (g_ctx.screenOn) pushEvent(b, Kind::Down);
        break;
      case pet::Press::Up:
        if (b == Btn::M) g_ctx.midDown = false;
        if (b == Btn::R) g_ctx.rightDown = false;
        break;
      case pet::Press::Short:
        if (b == Btn::L && swallowNextLeftShort) { swallowNextLeftShort = false; break; }
        pushEvent(b, Kind::Short);
        break;
      case pet::Press::Long: g_ctx.midLongFired = true; pushEvent(b, Kind::Long); break;
      case pet::Press::Repeat: pushEvent(b, Kind::Repeat); break;
      case pet::Press::NuzzleStart: pushEvent(b, Kind::HoldStart); break;
      case pet::Press::NuzzleEnd: swallowNextLeftShort = true; pushEvent(b, Kind::HoldEnd); break;
      default: break;
    }
  }
}

bool popEvent(Ev& e) {
  if (!qLen) return false;
  e = queue[qHead];
  qHead = (qHead + 1) % 8;
  --qLen;
  return true;
}

// ---------------------------------------------------------------- scenes: draw
bool peeking(uint32_t now) { return activeDeadline(now, g_ctx.peekUntilMs); }

void drawHome(uint32_t now) {
  if (!g_ctx.sendOffAsked && g_ctx.anim == Anim::None && g_ctx.pet->sendOffOffered() && !g_ctx.pet->asleep()) {
    g_ctx.sendOffAsked = true;
    g_ctx.scene = Scene::SendOff;
  }
  drawStage(g_ctx, now);
  drawBubble(g_ctx, now);
  statusStrip(g_ctx);
  if (peeking(now)) {  // status peek overlay
    gfx::fillRect(50, 16, 106, 50, C_STRIP);
    gfx::frameRect(50, 16, 106, 50, C_BORDER);
    drawPips(54, 20, art::glyph_cracker, g_ctx.pet->s.full, "food");
    drawPips(54, 31, art::glyph_spark, g_ctx.pet->s.joy, "joy");
    drawPips(54, 42, art::glyph_droplet, g_ctx.pet->s.clean, "clean");
    drawPips(54, 53, art::glyph_moon, g_ctx.pet->s.energy, "energy");
  }
  drawToast(g_ctx, now);
  if (g_ctx.pet->s.dormant) softKeys(g_ctx, "Nuzzle", "Tea", "Brush");
  else softKeys(g_ctx, g_ctx.nuzzling ? "Nuzzle" : peeking(now) ? "Hide" : "Look", bubbleAction(g_ctx), "Menu");
}

struct Item {
  const char* name;
  const art::Sprite* icon;
};
const Item kItems[] = {{"Pantry", &art::icon_pantry}, {"Brush", &art::icon_brush},   {"Play", &art::icon_play},
                       {"Read", &art::icon_read},     {"Bed", &art::icon_bed},       {"Mend", &art::icon_mend},
                       {"Status", &art::icon_status}, {"Settings", &art::icon_settings}, {"Shop", &art::icon_shop}};
constexpr int kAllItems = sizeof(kItems) / sizeof(kItems[0]);
// Indices into kItems - ItemId is defined in ui_internal.h.
static_assert(kItCount == kAllItems, "ItemId out of step with kItems");
// While it sleeps, the menu is quiet: only Status and Settings (nothing that needs it awake).
int menuIds[kAllItems];
int kItemCount = kAllItems;
void buildMenu() {
  kItemCount = 0;
  bool quiet = g_ctx.pet->asleep();
  for (int i = 0; i < kAllItems; ++i)
    if (!quiet || i == kItStatus || i == kItSettings) menuIds[kItemCount++] = i;
  if (g_ctx.carouselIdx >= kItemCount) g_ctx.carouselIdx = 0;
}

void drawCarousel(uint32_t now) {
  buildMenu();
  drawStage(g_ctx, now);
  gfx::fillRect(20, 20, 120, 80, C_STRIP);
  gfx::frameRect(20, 20, 120, 80, C_BORDER);
  for (int d = -1; d <= 1; ++d) {
    int i = (g_ctx.carouselIdx + d + kItemCount) % kItemCount;
    if (d == 0) gfx::blit(*kItems[menuIds[i]].icon, 62, 28, 3);
    else if (kItemCount > 2 || d > 0) gfx::blit(*kItems[menuIds[i]].icon, d < 0 ? 26 : 110, 40, 2);
  }
  display::text(80, 80, kItems[menuIds[g_ctx.carouselIdx]].name, C_TEXT, 1);
  for (int i = 0; i < kItemCount; ++i) gfx::fillRect(80 - kItemCount * 4 + i * 8, 92, 4, 3, i == g_ctx.carouselIdx ? C_TEXT : C_CELL);
  statusStrip(g_ctx);
  drawToast(g_ctx, now);
  softKeys(g_ctx, "<", "OK", ">");
}

void drawPantry(uint32_t now) {
  drawStage(g_ctx, now);
  bool hasBerry = g_ctx.pet->s.riverBerry > 0;
  int count = hasBerry ? 3 : 2;
  if (g_ctx.pantryIdx >= count) g_ctx.pantryIdx = 0;
  gfx::fillRect(16, 24, 128, 64, C_STRIP);
  gfx::frameRect(16, 24, 128, 64, C_BORDER);
  for (int i = 0; i < count; ++i) {
    int x = hasBerry ? (24 + i * 40) : (40 + i * 52);
    int w = hasBerry ? 32 : 36;
    if (i == g_ctx.pantryIdx) gfx::frameRect(x - 2, 30, w, 36, C_ACCENT);
    if (i == 0) gfx::blit(art::cracker, x + (hasBerry ? 2 : 1), 38, 3);
    else if (i == 1) gfx::blit(art::raindrop, x + (hasBerry ? 6 : 6), 36, 3);
    else gfx::blit(art::river_berry, x + 3, 36, 3);
  }
  char label[28];
  if (g_ctx.pantryIdx == 0) snprintf(label, sizeof(label), "Mineral cracker");
  else if (g_ctx.pantryIdx == 1) snprintf(label, sizeof(label), "Rain drop");
  else snprintf(label, sizeof(label), "River Berry (x%u)", g_ctx.pet->s.riverBerry);
  display::text(80, 72, label, C_TEXT, 1);
  statusStrip(g_ctx);
  drawToast(g_ctx, now);
  softKeys(g_ctx, "<", "Give", ">");
}

void drawShop(uint32_t now) {
  const auto& s = g_ctx.pet->s;
  memset(display::fb, C_STRIP, sizeof(display::fb));
  statusStrip(g_ctx);
  char hdr[28];
  snprintf(hdr, sizeof(hdr), "Dew Shop  %u dew", s.dew);
  display::text(80, 15, hdr, C_ACCENT, 1);
  static constexpr int kRows = 7;  // 0 berry, 1..4 themes 0..3, 5 mystery pebble, 6 back
  int top = g_ctx.shopIdx > 3 ? g_ctx.shopIdx - 3 : 0;
  if (top > kRows - 5) top = kRows - 5;
  for (int row = 0; row < 5 && top + row < kRows; ++row) {
    int i = top + row;
    int y = 27 + row * 15;
    if (i == g_ctx.shopIdx) gfx::fillRect(6, y - 1, 148, 13, C_CELL);
    char left[22], right[14];
    if (i == 0) {
      snprintf(left, sizeof(left), "River Berry x%u", s.riverBerry);
      snprintf(right, sizeof(right), "%u dew", pet::rules::kBerryCost);
    } else if (i >= 1 && i <= 4) {
      uint8_t th = uint8_t(i - 1);
      snprintf(left, sizeof(left), "%s", pet::themeName(th));
      if (s.roomTheme == th) snprintf(right, sizeof(right), "active");
      else if (s.ownedThemes & (1u << th)) snprintf(right, sizeof(right), "use");
      else snprintf(right, sizeof(right), "%u dew", pet::themeCost(th));
    } else if (i == 5) {
      snprintf(left, sizeof(left), "Mystery Pebble");
      if (g_ctx.pet->souvenirCount() >= pet::rules::kSouvenirCount) snprintf(right, sizeof(right), "all 8!");
      else snprintf(right, sizeof(right), "%u dew", pet::rules::kMysteryCost);
    } else {
      snprintf(left, sizeof(left), "< Back");
      right[0] = 0;
    }
    display::text(10, y + 2, left, i == g_ctx.shopIdx ? C_TEXT : C_DIM);
    if (right[0]) display::text(150, y + 2, right, i == g_ctx.shopIdx ? C_ACCENT : C_DIM, 2);
  }
  drawToast(g_ctx, now);
  const char* mid = "Buy";
  if (g_ctx.shopIdx == 6) mid = "Back";
  else if (g_ctx.shopIdx >= 1 && g_ctx.shopIdx <= 4) {
    uint8_t th = uint8_t(g_ctx.shopIdx - 1);
    if (s.roomTheme == th) mid = "OK";
    else if (s.ownedThemes & (1u << th)) mid = "Use";
    else mid = "Buy";
  } else if (g_ctx.shopIdx == 5 && g_ctx.pet->souvenirCount() >= pet::rules::kSouvenirCount) {
    mid = "Done";
  }
  softKeys(g_ctx, "^", mid, "v");
}

void drawBrush(uint32_t now) {
  drawStage(g_ctx, now);
  statusStrip(g_ctx);
  drawPips(30, 16, art::glyph_droplet, g_ctx.pet->s.clean, "clean");
  drawToast(g_ctx, now);
  softKeys(g_ctx, g_ctx.brushLast == 0 ? "" : "sweep", "done", g_ctx.brushLast == 2 ? "" : "sweep");
}

void drawStatus() {
  memset(display::fb, C_STRIP, sizeof(display::fb));
  statusStrip(g_ctx);
  const auto& s = g_ctx.pet->s;
  char line[40];
  if (g_ctx.statusPage == 0) {
    display::text(80, 16, "Needs", C_TEXT, 1);
    drawPips(28, 32, art::glyph_cracker, s.full, "food");
    drawPips(28, 46, art::glyph_spark, s.joy, "joy");
    drawPips(28, 60, art::glyph_droplet, s.clean, "clean");
    drawPips(28, 74, art::glyph_moon, s.energy, "energy");
    if (s.sick) display::text(80, 92, "has the sniffles", C_WARN, 1);
  } else if (g_ctx.statusPage == 2) {
    display::text(80, 16, "Personality", C_TEXT, 1);
    static const char* kNames[5] = {"curious", "playful", "shy", "foodie", "calm"};
    for (int i = 0; i < 5; ++i) {
      int y = 30 + i * 11;
      display::text(28, y, kNames[i], int(g_ctx.pet->dominant()) == i ? C_ACCENT : C_DIM);
      gfx::fillRect(80, y + 1, 50, 5, C_CELL);
      gfx::fillRect(80, y + 1, s.traits[i] / 2, 5, C_TEXT);
    }
    snprintf(line, sizeof(line), "%s, loves %s", g_ctx.pet->earlyBird() ? "early bird" : "night owl",
             g_ctx.pet->favouriteFood() == pet::Food::Cracker ? "crackers" : "rain");
    display::text(80, 88, line, C_TEXT, 1);
  } else if (g_ctx.statusPage == 3) {
    display::text(80, 16, "Journal", C_TEXT, 1);
    char past[400];
    save::readPast(past, sizeof(past));
    if (!past[0]) display::text(80, 50, "no stones have gone", C_DIM, 1), display::text(80, 62, "downriver yet", C_DIM, 1);
    int y = 28;
    for (char* l = strtok(past, "\n"); l && y < 70; l = strtok(nullptr, "\n"), y += 11) display::text(80, y, l, C_TEXT, 1);
    int n = 0;
    for (int i = 0; i < pet::rules::kSouvenirCount; ++i) n += (s.souvenirs >> i) & 1;
    snprintf(line, sizeof(line), "souvenirs %d/%d", n, pet::rules::kSouvenirCount);
    display::text(80, 78, line, C_ACCENT, 1);
    int x = 8;
    for (int i = 0; i < pet::rules::kSouvenirCount; ++i) {
      gfx::fillRect(x, 92, 16, 10, (s.souvenirs >> i) & 1 ? C_TEXT : C_CELL);
      x += 19;
    }
  } else {
    display::text(80, 16, "Life", C_TEXT, 1);
    if (s.stage == Stage::Elder) snprintf(line, sizeof(line), "Elder (was %s)", pet::stageName(s.adultForm));
    else snprintf(line, sizeof(line), "%s", pet::stageName(s.stage));
    display::text(80, 28, line, C_TEXT, 1);
    uint32_t d = s.totalLivedMin / 1440, h = (s.totalLivedMin / 60) % 24;
    snprintf(line, sizeof(line), "age %lud %luh  dew %u", (unsigned long)d, (unsigned long)h, s.dew);
    display::text(80, 40, line, C_DIM, 1);
    snprintf(line, sizeof(line), "%s, %s%s", pet::seasonName(g_ctx.pet->season()), pet::weatherName(g_ctx.pet->weather()),
             (g_ctx.pet->seasonOverridden() || g_ctx.pet->weatherOverridden()) ? "*" : "");
    display::text(80, 52, line, C_ACCENT, 1);
    int w = s.bond / 52 + 1;  // 1..5 warmth glyphs, never a meter
    for (int i = 0; i < w; ++i) gfx::blit(art::glyph_warmth, 80 - w * 9 + i * 18, 65, 2);
    snprintf(line, sizeof(line), "answered %u / missed %u", s.ledger.answered, s.ledger.unanswered);
    display::text(80, 82, line, C_DIM, 1);
    if (s.hatchEpoch) {
      char dateStr[24];
      formatDate(g_ctx, s.hatchEpoch, dateStr, sizeof(dateStr));
      snprintf(line, sizeof(line), "hatched %s", dateStr);
      display::text(80, 94, line, C_DIM, 1);
    }
  }
  char pg[16];
  snprintf(pg, sizeof(pg), "%d/4", g_ctx.statusPage + 1);
  display::text(156, 16, pg, C_DIM, 2);
  softKeys(g_ctx, "<", "back", ">");
}

enum SetId : uint8_t { S_CLOCK, S_ZONE, S_SUMMER, S_QFROM, S_QUNTIL, S_PAUSE, S_WIFI, S_SYNC, S_MOTION, S_ROTATE, S_NEW, S_ABOUT };
const char* kSettings[] = {"Clock",       "Time zone", "Summer time", "Quiet from",   "Quiet until", "Pause",
                           "WiFi setup",  "Sync time", "Motion setup", "Rotate 180",  "Reset pet",   "About"};
constexpr int kSettingCount = 12;

bool editable(int i) { return i == S_ZONE || i == S_QFROM || i == S_QUNTIL; }

void settingValue(int i, char* v, size_t n) {
  const auto& st = g_ctx.pet->s.settings;
  v[0] = 0;
  switch (i) {
    case S_ZONE: snprintf(v, n, "UTC%+d", st.zoneHours); break;
    case S_SUMMER: snprintf(v, n, "%s", st.euSummer ? "EU auto" : "off"); break;
    case S_QFROM: snprintf(v, n, "%02d:00", st.quietStartMin / 60); break;
    case S_QUNTIL: snprintf(v, n, "%02d:00", st.quietEndMin / 60); break;
    case S_PAUSE: snprintf(v, n, "%s", st.paused ? "on" : "off"); break;
    case S_WIFI: snprintf(v, n, "%.12s", net::haveCreds() ? net::ssid() : "not set"); break;
    case S_SYNC:
      if (net::state() == net::State::Syncing) snprintf(v, n, "syncing...");
      else if (net::lastSyncMs()) snprintf(v, n, "%lum ago", (unsigned long)((millis() - net::lastSyncMs()) / 60000));
      else snprintf(v, n, "%s", net::haveCreds() ? "not yet" : "-");
      break;
    case S_MOTION: snprintf(v, n, "%s", !imu::ok() ? "no sensor" : g_ctx.motion.cal().valid ? "done" : "not set"); break;
    case S_ROTATE: snprintf(v, n, "%s", st.rotateMode == 1 ? "on" : st.rotateMode == 2 ? "auto" : "off"); break;
    case S_NEW: snprintf(v, n, "..."); break;
    case S_ABOUT: snprintf(v, n, "v0.9"); break;
  }
}

void drawSettings(uint32_t now) {
  memset(display::fb, C_STRIP, sizeof(display::fb));
  statusStrip(g_ctx);
  constexpr int kRows = 6;
  if (g_ctx.settingsIdx < g_ctx.settingsTop) g_ctx.settingsTop = g_ctx.settingsIdx;
  if (g_ctx.settingsIdx >= g_ctx.settingsTop + kRows) g_ctx.settingsTop = g_ctx.settingsIdx - kRows + 1;
  char v[24];
  for (int r = 0; r < kRows && g_ctx.settingsTop + r < kSettingCount; ++r) {
    int i = g_ctx.settingsTop + r, y = 18 + r * 15;
    if (i == g_ctx.settingsIdx) gfx::fillRect(4, y - 3, 148, 13, g_ctx.editing ? C_CELL_HELD : C_CELL);
    display::text(8, y, kSettings[i], i == g_ctx.settingsIdx ? C_TEXT : C_DIM);
    settingValue(i, v, sizeof(v));
    display::text(148, y, v, C_TEXT, 2);
  }
  // scroll bar
  int h = 90 * kRows / kSettingCount, y0 = 15 + 90 * g_ctx.settingsTop / kSettingCount;
  gfx::fillRect(155, 15, 2, 90, C_CELL);
  gfx::fillRect(155, y0, 2, h, C_TEXT);
  drawToast(g_ctx, now);
  if (g_ctx.editing) softKeys(g_ctx, "-", "save", "+");
  else softKeys(g_ctx, "up", "OK", "down");
}

void drawResetAsk() {
  memset(display::fb, C_STRIP, sizeof(display::fb));
  statusStrip(g_ctx);
  gfx::frameRect(6, 16, 148, 88, C_WARN);
  display::text(80, 22, "Really reset?", C_WARN, 1);
  char l[32];
  snprintf(l, sizeof(l), "%s and all", g_ctx.pet->s.name[0] ? g_ctx.pet->s.name : "your Pebblit");
  display::text(80, 38, l, C_TEXT, 1);
  display::text(80, 50, "its progress will be", C_TEXT, 1);
  display::text(80, 62, "erased for good.", C_TEXT, 1);
  display::text(80, 78, "a new Dewstone appears", C_DIM, 1);
  display::text(80, 90, "hold OK to erase", C_ACCENT, 1);
  softKeys(g_ctx, "no", "hold:yes", "no");
}

void drawWifiSetup() {
  memset(display::fb, C_STRIP, sizeof(display::fb));
  statusStrip(g_ctx);
  display::text(80, 15, "WiFi setup", C_TEXT, 1);
  display::text(80, 27, "Join WiFi on phone:", C_DIM, 1);
  display::text(80, 39, net::apName(), C_ACCENT, 1);
  char s[32];
  snprintf(s, sizeof(s), "pass: %s", net::apPass());
  display::text(80, 51, s, C_ACCENT, 1);
  display::text(80, 65, "Open 192.168.4.1", C_DIM, 1);
  snprintf(s, sizeof(s), "MAC %s", net::macAddr());
  display::text(80, 81, s, C_TEXT, 1);
  softKeys(g_ctx, "", "cancel", "");
}

int monthDays(int m, int y) {
  static const int8_t k[12] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
  return m == 2 && ((y % 4 == 0 && y % 100 != 0) || y % 400 == 0) ? 29 : k[(m - 1) % 12];
}

void drawClockSet(uint32_t now) {
  memset(display::fb, C_STRIP, sizeof(display::fb));
  display::text(80, 4, "Set the clock", C_TEXT, 1);
  char s[16];
  struct F { int x, y, w; const char* label; } f[5] = {
      {56, 26, 36, "hour"}, {104, 26, 36, "min"}, {36, 62, 30, "day"}, {80, 62, 30, "month"}, {128, 62, 44, "year"}};
  for (int i = 0; i < 5; ++i) {
    if (i == g_ctx.csField) gfx::fillRect(f[i].x - f[i].w / 2, f[i].y - 4, f[i].w, 16, C_CELL);
    int v = i == 0 ? g_ctx.csHour : i == 1 ? g_ctx.csMin : i == 2 ? g_ctx.csDay : i == 3 ? g_ctx.csMon : g_ctx.csYear;
    snprintf(s, sizeof(s), i == 4 ? "%04d" : "%02d", v % 10000);
    display::text(f[i].x, f[i].y, s, C_TEXT, 1);
    display::text(f[i].x, f[i].y + 14, f[i].label, C_DIM, 1);
  }
  display::text(80, 26, ":", C_TEXT, 1);
  display::text(58, 62, ".", C_TEXT, 1);
  display::text(102, 62, ".", C_TEXT, 1);
  display::text(80, 94, net::state() == net::State::Syncing ? "fetching the time..." : "M long = skip", C_DIM, 1);
  softKeys(g_ctx, "-", g_ctx.csField < 4 ? "next" : "done", "+");
  (void)now;
}

void drawName(uint32_t now) {
  drawStage(g_ctx, now);
  gfx::fillRect(10, 18, 140, 70, C_STRIP);
  gfx::frameRect(10, 18, 140, 70, C_BORDER);
  display::text(80, 24, "Name your pebble", C_TEXT, 1);
  char shown[12];
  snprintf(shown, sizeof(shown), "%s", g_ctx.nameBuf);
  display::text(80, 44, shown, C_TEXT, 1);
  static const char kChars[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZ";
  char c[8];
  if (g_ctx.nameChar == 26) snprintf(c, sizeof(c), "[done]");
  else snprintf(c, sizeof(c), "%c", kChars[g_ctx.nameChar]);
  gfx::fillRect(60, 56, 40, 20, C_CELL);
  display::text(80, 62, c, C_ACCENT, 1);
  display::text(80, 80, "M long = delete", C_DIM, 1);
  softKeys(g_ctx, "<", "OK", ">");
}

void drawHatch(uint32_t now) {
  gfx::nightPalette(false, g_ctx.pet->s.roomTheme);
  gfx::sickTint(false);
  gfx::blitStage(art::riverbank, 0, 0);
  const art::Sprite* stone = g_ctx.hatchPhase >= 3 ? &art::dewstone_eyes : g_ctx.hatchPhase >= 1 ? &art::dewstone_glow : &art::dewstone_dark;
  bool wobbling = activeDeadline(now, g_ctx.hatchWobbleUntil);
  int wob = wobbling ? ((now / 80) % 2 ? 1 : -1) : 0;
  int rise = 0;
  if (g_ctx.hatchPhase == 2) rise = -int((now - g_ctx.hatchPhaseMs) / 400);
  if (rise < -4) rise = -4;
  if (g_ctx.hatchPhase >= 3) rise = -4;
  gfx::blitStage(*stone, 24 + wob, 22 + 4 + rise);  // rises to the (24,22) anchor
  // ripples when nudged
  if (wobbling) {
    int r = int(12 + (g_ctx.hatchWobbleUntil - now) / 40 % 10);
    gfx::fillRect(80 - r * 2, gfx::STAGE_Y + 92, r * 4, 1, E_FOAM);
  }
  gfx::blitStage((g_ctx.frame / 4) % 2 ? art::waterline1 : art::waterline0, (gfx::STAGE_LW - 48) / 2, 38);
  // seam brightness = progress
  uint32_t k = 300;
  if (g_ctx.hatchPhase == 1) k = 300 + uint32_t(700ull * (now - g_ctx.hatchStartMs) / (pet::rules::kDewstoneMin * 60000ull));
  if (g_ctx.hatchPhase >= 2) k = 1000;
  animateSeam(g_ctx, now, uint16_t(k > 1000 ? 1000 : k));
  statusStrip(g_ctx);
  if (g_ctx.hatchPhase == 0) {  // it waits for you: any of the three starts it warming
    gfx::fillRect(0, 13, display::W, 27, C_STRIP);
    display::text(80, 16, "a stone in the shallows", C_TEXT, 1);
    display::text(80, 28, "hold Wait: menu", C_DIM, 1);
  } else if (g_ctx.hatchPhase == 1) {
    uint32_t left = (pet::rules::kDewstoneMin * 60000ul - (now - g_ctx.hatchStartMs)) / 1000;
    char t[32];
    snprintf(t, sizeof(t), "warming up... %lu:%02lu", (unsigned long)(left / 60), (unsigned long)(left % 60));
    display::text(80, 16, t, C_TEXT, 1);
  }
  softKeys(g_ctx, "Nudge", "Listen", "Wait");
}

// Mini-games ---------------------------------------------------------------------
void finishGameOutcome(const pet::games::GameOutcome& out, uint32_t now) {
  if (out.aborted) {
    setScene(g_ctx, Scene::Home, now, true);
    return;
  }
  if (!out.finished) return;
  bool newBest = g_ctx.pet->gameResult(out.won, out.game, out.score);
  if (out.workout) g_ctx.sweatyUntil = now + 60000u;
  if (out.game == pet::Game::Drip) {
    swallowHeldButtons(g_ctx);
    g_ctx.lastInputMs = now;
  }
  markDirty(true);
  g_ctx.scene = Scene::Home;
  startAnim(g_ctx, out.won ? Anim::Happy : Anim::None);
  char msg[32];
  switch (out.game) {
    case pet::Game::Leaves:
      showToast(g_ctx, out.won ? "what a game!" : "good try!", now);
      break;
    case pet::Game::Echo:
      snprintf(msg, sizeof(msg), "echoed %u glows%s", unsigned(out.score), out.won ? "!" : "");
      showToast(g_ctx, msg, now, 2500);
      break;
    case pet::Game::Lift:
      if (out.score == 3u) snprintf(msg, sizeof(msg), "lifted a river stone!");
      else snprintf(msg, sizeof(msg), "lifted %u of 3", unsigned(out.score));
      showToast(g_ctx, msg, now, 2500);
      break;
    case pet::Game::Dance:
      snprintf(msg, sizeof(msg), "danced %u/%d steps%s", unsigned(out.score), pet::games::DanceGame::kNotes,
               out.won ? "!" : "");
      showToast(g_ctx, msg, now, 2500);
      break;
    case pet::Game::Drip:
      if (newBest && out.score > 0u) snprintf(msg, sizeof(msg), "caught %u! new best!", unsigned(out.score));
      else if (out.won) snprintf(msg, sizeof(msg), "caught %u drips!", unsigned(out.score));
      else snprintf(msg, sizeof(msg), "caught %u - nice try!", unsigned(out.score));
      showToast(g_ctx, msg, now, 3000);
      break;
  }
}

int slotX(int slot) { return 30 + slot * 50; }

void leavesStart(uint32_t now) {
  g_ctx.leaves.start(now, g_ctx.gameRng);
  g_ctx.scene = Scene::Leaves;
}

void drawLeaf(int cx, int cy, bool lifted) {
  int y = cy - (lifted ? 14 : 0);
  gfx::fillEllipse(cx, y, 20, 11, E_MOSS_DARK);
  gfx::fillEllipse(cx, y - 1, 18, 9, E_MOSS);
  gfx::fillEllipse(cx - 5, y - 4, 7, 3, E_MOSS_LIGHT);
  gfx::fillRect(cx - 16, y, 32, 1, E_MOSS_DARK);
}

void drawLeaves(uint32_t now) {
  bool night = g_ctx.pet->inQuietHours(nowEpoch()) || g_ctx.pet->s.sleep == Sleep::Bedtime;
  gfx::envPalette(night, g_ctx.pet->s.roomTheme, g_ctx.pet->season(), g_ctx.pet->weather(), 0);
  gfx::blitStage(art::riverbank, 0, 0);
  int base = 78;
  int t = g_ctx.leaves.swapProgressPermille(now);
  int ph = g_ctx.leaves.phase();
  int hid = g_ctx.leaves.hiddenLeaf();
  int pk = g_ctx.leaves.pickedLeaf();
  for (int i = 0; i < 3; ++i) {
    int x = slotX(g_ctx.leaves.slotOfLeaf(i)), y = base;
    if (ph == 1 && (i == g_ctx.leaves.swapA() || i == g_ctx.leaves.swapB())) {
      int other = i == g_ctx.leaves.swapA() ? g_ctx.leaves.swapB() : g_ctx.leaves.swapA();
      int x0 = slotX(g_ctx.leaves.slotOfLeaf(i)), x1 = slotX(g_ctx.leaves.slotOfLeaf(other));
      x = x0 + (x1 - x0) * t / 1000;
      int arc = (t * (1000 - t)) * 40 / 1000000;
      y = base + (i == g_ctx.leaves.swapA() ? -arc : arc / 3);
    }
    bool showReveal = (ph == 0 && (now - g_ctx.leaves.phaseStartMs()) < 1400u);
    bool lifted = (showReveal && i == hid) || (ph >= 3 && (i == hid || i == pk));
    if ((showReveal && i == hid) || (ph >= 3 && i == hid)) {
      gfx::fillEllipse(x, base + 2, 5, 4, C_OUTLINE);
      gfx::fillEllipse(x, base + 1, 4, 3, 32 + 5);
      gfx::fillRect(x - 1, base - 1, 2, 1, C_WHITE);  // the glint
    }
    drawLeaf(x, y, lifted);
  }
  char s[32];
  snprintf(s, sizeof(s), "round %d/3   found %d", g_ctx.leaves.round() + 1, g_ctx.leaves.wins());
  statusStrip(g_ctx);
  display::text(80, 18, s, C_TEXT, 1);
  if (ph == 3) display::text(80, 32, pk == hid ? "found it!" : "not there...", C_ACCENT, 1);
  if (ph == 2) softKeys(g_ctx, "this", "this", "this");
  else softKeys(g_ctx, "", "", "");
}

void leavesStep(uint32_t now) { finishGameOutcome(g_ctx.leaves.step(now, g_ctx.gameRng), now); }

// ---------------------------------------------------------------- scenes: input
void react(Reaction r, Anim okAnim, uint32_t now) {
  switch (r) {
    case Reaction::Ok: startAnim(g_ctx, okAnim); break;
    case Reaction::Revived: {
      startAnim(g_ctx, Anim::Revive);
      int sv = g_ctx.pet->takeSouvenir();
      static char msg[40];
      if (sv >= 0) snprintf(msg, sizeof(msg), "brought a %s", pet::souvenirName(sv));
      showToast(g_ctx, sv >= 0 ? msg : "it wakes up!", now, sv >= 0 ? 3500 : 1500);
      break;
    }
    case Reaction::Full: startAnim(g_ctx, Anim::Refuse); showToast(g_ctx, "too full", now); break;
    case Reaction::TooManySnacks: startAnim(g_ctx, Anim::Refuse); showToast(g_ctx, "no more snacks", now); break;
    case Reaction::TooSleepy: startAnim(g_ctx, Anim::Refuse); showToast(g_ctx, "too sleepy...", now); break;
    case Reaction::Asleep: showToast(g_ctx, "shh, sleeping", now); break;
    case Reaction::Dormant: showToast(g_ctx, "needs gentle care", now); break;
    default: break;
  }
  markDirty(true);
}

void openPlay(uint32_t now) {
  Reaction r = g_ctx.pet->canPlay();
  if (r != Reaction::Ok) {
    g_ctx.scene = Scene::Home;
    react(r, Anim::None, now);
    return;
  }
  g_ctx.playIdx = 0;
  g_ctx.scene = Scene::PlayPick;
}

void echoStart(uint32_t now) {
  std::array<uint8_t, 5> motif{};
  for (int i = 0; i < 5; ++i) motif[size_t(i)] = g_ctx.pet->motif(i).colour;
  g_ctx.echo.start(now, motif, g_ctx.gameRng);
  g_ctx.scene = Scene::Echo;
}

void echoStep(uint32_t now) { finishGameOutcome(g_ctx.echo.step(now), now); }

void drawEcho() {
  bool night = g_ctx.pet->inQuietHours(nowEpoch()) || g_ctx.pet->s.sleep == Sleep::Bedtime;
  gfx::envPalette(night, g_ctx.pet->s.roomTheme, g_ctx.pet->season(), g_ctx.pet->weather(), 0);
  gfx::blitStage(art::riverbank, 0, 0);
  static const uint8_t kGlow[3][3] = {{255, 184, 92}, {150, 222, 255}, {255, 140, 132}};
  int lit = g_ctx.echo.litStone();
  for (int i = 0; i < 3; ++i) {  // three stones in the shallows; the lit one glows its colour
    int x = 30 + i * 50, y = 70;
    gfx::fillEllipse(x, y + 2, 17, 10, C_OUTLINE);
    gfx::fillEllipse(x, y, 15, 8, lit == i ? uint8_t(C_SEAM) : uint8_t(32 + 4));
    gfx::fillEllipse(x - 4, y - 3, 5, 2, 32 + 5);
  }
  if (lit >= 0) gfx::setColour(C_SEAM, kGlow[lit][0], kGlow[lit][1], kGlow[lit][2]);
  statusStrip(g_ctx);
  char s[24];
  snprintf(s, sizeof(s), "length %d", g_ctx.echo.length());
  display::text(80, 18, s, C_TEXT, 1);
  if (g_ctx.echo.phase() == 1) display::text(80, 32, "your turn", C_ACCENT, 1);
  if (g_ctx.echo.phase() == 2) display::text(80, 32, g_ctx.echo.roundOk() ? "lovely!" : "oops...", C_ACCENT, 1);
  if (g_ctx.echo.phase() == 1) softKeys(g_ctx, "glow", "glow", "glow");
  else softKeys(g_ctx, "", "", "");
}

// ---------------------------------------------------------------- exercise
void liftStart(uint32_t now) {
  g_ctx.lift.start(now);
  g_ctx.scene = Scene::Lift;
}

void liftStep(uint32_t now) { finishGameOutcome(g_ctx.lift.step(now), now); }

void drawLiftBarbellProp(const AppContext& c, int petDx, uint32_t now) {
  bool up = c.lift.phase() == 1 && c.lift.roundOk();
  int barY = stagePy(PET_LY + (up ? -5 : 9));
  int cx = (PET_LX + 20 + petDx) * 2, w = 3 + c.lift.round() * 2;
  gfx::fillRect(cx - 34, barY - 1, 68, 4, C_OUTLINE);
  gfx::fillRect(cx - 33, barY, 66, 2, uint8_t(11));
  for (int sd = -1; sd <= 1; sd += 2) {
    gfx::fillEllipse(cx + sd * 34, barY + 1, w + 1, w + 2, C_OUTLINE);
    gfx::fillEllipse(cx + sd * 34, barY + 1, w, w + 1, uint8_t(32 + 4));
    gfx::fillEllipse(cx + sd * 34 - 1, barY - 1, w / 2, w / 2, uint8_t(32 + 5));
  }
  if (c.lift.phase() == 0) gfx::blitStage(art::sweat_drop, PET_LX + 34 + petDx, PET_LY + 3 + int((now / 150) % 4));
  if (up) {
    gfx::blitStage(art::sparkle_big, PET_LX + 2, PET_LY - 6);
    gfx::blitStage(art::sparkle_big, PET_LX + 32, PET_LY - 4);
  }
}

void drawLift(uint32_t now) {
  StageOverride ov;
  bool up = g_ctx.lift.phase() == 1 && g_ctx.lift.roundOk();
  const auto& F = form(g_ctx);
  ov.body = up ? F.happy1 : g_ctx.lift.phase() == 1 ? F.refuse : F.eat0;  // strain, then triumph or wobble
  ov.dx = (g_ctx.lift.phase() == 0 && ((now / 90) % 2)) ? 1 : 0;  // trembling with effort
  ov.dy = up ? -2 : 1;
  ov.hideBurrs = true;
  ov.drawProp = drawLiftBarbellProp;
  drawStage(g_ctx, now, &ov);
  // power meter on the right: green zone, swinging marker
  int x = 146, y0 = 20, h = 80;
  gfx::fillRect(x - 1, y0 - 1, 10, h + 2, C_OUTLINE);
  gfx::fillRect(x, y0, 8, h, C_CELL);
  int zc = y0 + h - 65 * h / 100, zh = g_ctx.lift.zoneHalf() * h / 100;
  gfx::fillRect(x, zc - zh, 8, zh * 2, uint8_t(13));
  int my = y0 + h - g_ctx.lift.meter() * h / 100;
  gfx::fillRect(x - 3, my - 1, 14, 3, C_WHITE);
  statusStrip(g_ctx);
  int r = g_ctx.lift.round() < 3 ? g_ctx.lift.round() : 2;
  char t[28];
  snprintf(t, sizeof(t), "lift %d/3: %s", r + 1, kWeights[r]);
  display::text(70, 16, t, C_TEXT, 1);
  if (g_ctx.lift.phase() == 1) display::text(70, 28, g_ctx.lift.roundOk() ? "hup! lifted!" : "oof... too heavy", C_ACCENT, 1);
  softKeys(g_ctx, "", g_ctx.lift.phase() == 0 ? "LIFT!" : "", "");
}

void danceStart(uint32_t now) {
  g_ctx.dance.start(now, g_ctx.pet->s.stage == Stage::Pebbling, g_ctx.gameRng);
  g_ctx.scene = Scene::Dance;
}

void danceStep(uint32_t now) { finishGameOutcome(g_ctx.dance.step(now), now); }

void drawDance(uint32_t now) {
  StageOverride ov;
  ov.hideBurrs = true;
  if (pet::timeReached(now, g_ctx.dance.startMs() + 1u)) {
    uint32_t t = now - g_ctx.dance.startMs(), k = t / g_ctx.dance.beatMs();
    const auto& F = form(g_ctx);
    ov.body = (k % 2) ? F.happy0 : F.happy1;
    ov.flip = (k % 4) >= 2;
    ov.dx = (k % 4 == 1) ? 3 : (k % 4 == 3) ? -3 : 0;
    ov.dy = (t % g_ctx.dance.beatMs()) < g_ctx.dance.beatMs() / 3 ? -3 : 0;
  }
  drawStage(g_ctx, now, &ov);
  // the note track: notes glide from the right into the ring on the left
  gfx::fillRect(0, 88, 160, 20, C_STRIP);
  int rx = 18, ry = 98;
  gfx::fillEllipse(rx, ry, 9, 9, g_ctx.dance.flashing(now) ? (g_ctx.dance.flashOk() ? uint8_t(13) : C_SEAM) : C_BORDER);
  gfx::fillEllipse(rx, ry, 7, 7, C_STRIP);
  static const char* kL[3] = {"L", "M", "R"};
  const uint8_t kCol[3] = {C_ACCENT, C_WHITE, uint8_t(13)};
  for (int i = 0; i < pet::games::DanceGame::kNotes; ++i) {
    uint8_t st = g_ctx.dance.noteState(i);
    if (st == 1) continue;
    int x = rx + int((int32_t(g_ctx.dance.noteTime(i) - now)) * 30 / int32_t(g_ctx.dance.beatMs()));
    if (x < 4 || x > 156) continue;
    uint8_t lane = g_ctx.dance.lane(i);
    gfx::fillEllipse(x, ry, 6, 6, st == 2 ? C_CELL : kCol[lane]);
    display::text(x, ry - 3, kL[lane], C_OUTLINE, 1);
  }
  statusStrip(g_ctx);
  char t[28];
  if (int32_t(now - g_ctx.dance.startMs()) < 0) snprintf(t, sizeof(t), "get ready...");
  else snprintf(t, sizeof(t), "steps %d  combo %d", g_ctx.dance.hits(), g_ctx.dance.combo());
  display::text(80, 16, t, C_TEXT, 1);
  softKeys(g_ctx, "L", "M", "R");
}

void dripStart(uint32_t now) {
  g_ctx.drip.start(now);
  g_ctx.scene = Scene::Drip;
}

void dripStep(uint32_t now) {
  pet::games::ContinuousInput ci;
  bool flip = isFlipped(g_ctx);
  ci.leftHeld = buttons::held(flip ? buttons::RIGHT : buttons::LEFT);
  ci.rightHeld = buttons::held(flip ? buttons::LEFT : buttons::RIGHT);
  if (g_ctx.motion.cal().valid && imu::ok()) {
    const auto& cal = g_ctx.motion.cal();
    ci.hasTilt = true;
    ci.tiltNorm = g_ctx.lastAcc[cal.tiltAxis] * cal.tiltSign / 1000.0f;
    if (flip) ci.tiltNorm = -ci.tiltNorm;
  }
  finishGameOutcome(g_ctx.drip.step(now, ci, g_ctx.gameRng), now);
}

void drawDrip(uint32_t now) {
  bool night = g_ctx.pet->inQuietHours(nowEpoch()) || g_ctx.pet->s.sleep == Sleep::Bedtime;
  gfx::envPalette(night, g_ctx.pet->s.roomTheme, g_ctx.pet->season(), g_ctx.pet->weather(), 0);
  gfx::blitStage(art::riverbank, 0, 0);
  bool stunned = g_ctx.drip.stunned(now);
  bool happy = g_ctx.drip.celebratingCatch(now);
  const art::FormFrames& F = form(g_ctx);
  const art::Sprite* body = stunned ? F.sad : (happy ? F.happy0 : ((g_ctx.frame / 4) % 2 ? F.puff : F.rest));
  int px = g_ctx.drip.playerLogicalX();
  int bx = px - 20;
  gfx::blitStage(*body, bx, PET_LY);
  gfx::blitStage((g_ctx.frame / 4) % 2 ? art::waterline1 : art::waterline0, (gfx::STAGE_LW - 48) / 2, 38);
  for (int i = 0; i < pet::games::DripGame::kMaxDrops; ++i) {
    const auto& drop = g_ctx.drip.drop(i);
    if (!drop.active) continue;
    if (drop.grit) gfx::blitStage(art::burr, drop.x - 3, drop.y);
    else gfx::blitStage(art::raindrop, drop.x - 2, drop.y);
  }
  if (happy) gfx::blitStage(art::sparkle0, px - 2, PET_LY - 3);
  if (stunned) gfx::blitStage(art::sweat_drop, px + 10, PET_LY + 2);
  statusStrip(g_ctx);
  char t[28];
  snprintf(t, sizeof(t), "drips %d   %lus", g_ctx.drip.caught(), (unsigned long)g_ctx.drip.remainingSec(now));
  display::text(80, 16, t, C_TEXT, 1);
  softKeys(g_ctx, "<", "Tilt/L/R", ">");
}

int playItems(int* ids) {  // 0 Three Leaves, 1 Echo Glow, 2 Pebble Lift, 3 River Dance, 4 Drip Catch
  int n = 0;
  ids[n++] = 0;
  if (g_ctx.pet->s.stage != Stage::Pebbling) ids[n++] = 1;
  ids[n++] = 2;
  ids[n++] = 3;
  ids[n++] = 4;
  return n;
}

void drawPlayPick(uint32_t now) {
  drawStage(g_ctx, now);
  int ids[5], n = playItems(ids);
  int rowH = 12;
  int h = 18 + n * rowH;
  int y0 = 18;
  gfx::fillRect(24, y0, 112, h, C_STRIP);
  gfx::frameRect(24, y0, 112, h, C_BORDER);
  display::text(80, y0 + 3, "Play", C_TEXT, 1);
  static const char* names[5] = {"Three Leaves", "Echo Glow", "Pebble Lift", "River Dance", "Drip Catch"};
  for (int i = 0; i < n; ++i) {
    if (i == g_ctx.playIdx) gfx::fillRect(30, y0 + 15 + i * rowH, 100, 11, C_CELL);
    display::text(80, y0 + 17 + i * rowH, names[ids[i]], i == g_ctx.playIdx ? C_TEXT : C_DIM, 1);
  }
  statusStrip(g_ctx);
  softKeys(g_ctx, "up", "play", "down");
}

void openItem(int idx, uint32_t now) {
  switch (idx) {
    case kItPantry: g_ctx.scene = Scene::Pantry; g_ctx.pantryIdx = 0; break;
    case kItBrush:
      if (g_ctx.pet->s.dormant || !g_ctx.pet->asleep()) {
        g_ctx.scene = Scene::Brush;
        g_ctx.brushLast = -1;
        g_ctx.brushSweeps = 0;
      } else {
        g_ctx.scene = Scene::Home;
        react(Reaction::Asleep, Anim::None, now);
      }
      break;
    case kItPlay: openPlay(now); break;
    case kItRead: {
      g_ctx.scene = Scene::Home;
      Reaction r = g_ctx.pet->readBook();
      react(r, Anim::Read, now);
      if (r == Reaction::Ok) {
        Weather w = g_ctx.pet->weather();
        if (w == Weather::Storm) showToast(g_ctx, "snug through the storm", now, 3500);
        else if (w == Weather::Rain) showToast(g_ctx, "cozy in the rain", now, 3500);
        else {
          static const char* kBooks[4] = {"reading: River Tales", "reading: Moss & Moon", "reading: Pebble Lore",
                                          "reading: Skipping Stones"};
          showToast(g_ctx, kBooks[esp_random() % 4], now, 3500);
        }
      }
      break;
    }
    case kItBed: g_ctx.scene = Scene::Home; react(g_ctx.pet->tuckIntoBed(), Anim::Tuck, now); showToast(g_ctx, "tucked into the moss bed", now); break;
    case kItMend: g_ctx.scene = Scene::Home; react(g_ctx.pet->mend(), Anim::Tea, now); if (g_ctx.pet->s.teaGiven) showToast(g_ctx, "warm tea... now rest", now); break;
    case kItStatus: g_ctx.scene = Scene::Status; g_ctx.statusPage = 0; break;
    case kItSettings: g_ctx.scene = Scene::Settings; g_ctx.settingsIdx = 0; g_ctx.editing = false; break;
    case kItShop: g_ctx.scene = Scene::Shop; g_ctx.shopIdx = 0; break;
  }
}

void bubbleAct(uint32_t now) {
  if (g_ctx.pet->s.dormant) {
    react(g_ctx.pet->nuzzle(), Anim::None, now);
    return;
  }
  if (g_ctx.pet->asleep()) {
    g_ctx.scene = Scene::WakeAsk;
    return;
  }
  switch (g_ctx.pet->topNeed()) {
    case Need::Hungry: react(g_ctx.pet->feedCracker(), Anim::Eat, now); break;
    case Need::Mossy: openItem(kItBrush, now); break;
    case Need::Bored: openPlay(now); break;
    case Need::Tired: openItem(kItBed, now); break;
    case Need::Sick: openItem(kItMend, now); break;
    default:  // nothing needed: say hi - a hop and its glow motif
      startAnim(g_ctx, Anim::Hi);
      g_ctx.greetStartMs = now;
      g_ctx.greetEndMs = now;
      for (int i = 0; i < 5; ++i) g_ctx.greetEndMs += g_ctx.pet->motif(i).len * 100u;
      break;
  }
}

void finishName() {
  if (!g_ctx.nameLen) snprintf(g_ctx.nameBuf, sizeof(g_ctx.nameBuf), "PIP");
  snprintf(g_ctx.pet->s.name, sizeof(g_ctx.pet->s.name), "%s", g_ctx.nameBuf);
  markDirty(true);
  g_ctx.scene = Scene::Home;
  startAnim(g_ctx, Anim::Happy);
}

void applyClock(bool skip) {
  uint32_t old = nowEpoch();
  auto& st = g_ctx.pet->s.settings;
  if (skip) {
    if (st.clock == pet::ClockState::Known) st.clock = pet::ClockState::Approx;
  } else {
    // the chosen local date and time; the summer-time offset is applied for that date
    int64_t local = int64_t(pet::daysFromCivil(g_ctx.csYear, unsigned(g_ctx.csMon), unsigned(g_ctx.csDay))) * 86400 + g_ctx.csHour * 3600 + g_ctx.csMin * 60;
    uint32_t e = uint32_t(local - st.tzOffsetSec);
    g_ctx.pet->updateTz(e);
    e = uint32_t(local - st.tzOffsetSec);
    setEpoch(e);
    g_ctx.pet->onClockStepped(old, e);  // the correction itself is never simulated
    st.clock = pet::ClockState::Known;
  }
  markDirty(true);
  g_ctx.scene = g_ctx.pet->s.stage == Stage::Dewstone ? Scene::Hatch : Scene::Home;
}

bool toGamePress(Kind k, pet::games::PressKind& out) {
  if (k == Kind::Down) { out = pet::games::PressKind::Down; return true; }
  if (k == Kind::Short) { out = pet::games::PressKind::Short; return true; }
  if (k == Kind::Long) { out = pet::games::PressKind::Long; return true; }
  return false;
}

void handle(const Ev& e, uint32_t now) {
  bool inGame = sceneTraits(g_ctx.scene).isGame;
  if (e.k == Kind::Down && !inGame) return;
  if (e.k != Kind::Down) g_ctx.pet->input();
  switch (g_ctx.scene) {
    case Scene::Home:
      if (g_ctx.pet->s.dormant) {  // three gentle actions revive
        if (e.k != Kind::Short) break;
        if (e.b == Btn::L) react(g_ctx.pet->nuzzle(), Anim::None, now);
        if (e.b == Btn::M) react(g_ctx.pet->mend(), Anim::None, now);
        if (e.b == Btn::R) react(g_ctx.pet->brushSweep(), Anim::None, now);
        if (g_ctx.pet->s.dormant && g_ctx.pet->s.reviveActions) {
          char t[24];
          snprintf(t, sizeof(t), "stirring... %d/3", g_ctx.pet->s.reviveActions);
          showToast(g_ctx, t, now);
        }
        break;
      }
      // LEFT (user 2026-12-13): click = Look toggle (a quick peep; hides by itself after 4 s), hold = nuzzle
      if (e.b == Btn::L && e.k == Kind::Short) {
        uint32_t peekEnd = now + 4000;
        g_ctx.peekUntilMs = peeking(now) ? 0 : (peekEnd ? peekEnd : 1u);
      }
      if (e.b == Btn::L && e.k == Kind::HoldStart) {
        g_ctx.peekUntilMs = 0;
        if (g_ctx.pet->asleep()) g_ctx.scene = Scene::WakeAsk;
        else {
          g_ctx.nuzzling = true;
          Reaction r = g_ctx.pet->nuzzle();
          react(r, Anim::None, now);
          if (r == Reaction::Ok && g_ctx.pet->weather() == Weather::Storm && !g_ctx.pet->s.dormant) showToast(g_ctx, "safe with you", now);
        }
      }
      if (e.b == Btn::L && e.k == Kind::HoldEnd) g_ctx.nuzzling = false;
      if (e.b == Btn::M && e.k == Kind::Short) bubbleAct(now);
      if (e.b == Btn::R && (e.k == Kind::Repeat || e.k == Kind::Long)) {  // hold Menu (~0.4 s) = put down now: black at once
        sleepScreenNow(g_ctx);
      }
      if (e.b == Btn::R && e.k == Kind::Short) {  // asleep: the quiet menu (Status, Settings), no waking
        bool quiet = g_ctx.pet->asleep();
        if (quiet) {
          g_ctx.carouselIdx = 0;
          showToast(g_ctx, "shh - quiet menu", now);
        }
        g_ctx.scene = Scene::Carousel;
        buildMenu();
      }
      break;
    case Scene::SendOff:
      if (e.k != Kind::Short) break;
      if (e.b == Btn::M) {
        g_ctx.scene = Scene::Home;
        startAnim(g_ctx, Anim::Farewell);
      } else {
        g_ctx.pet->sendOffLater();
        markDirty(true);
        g_ctx.scene = Scene::Home;
        showToast(g_ctx, "not yet - stay a while", now);
      }
      break;
    case Scene::PlayPick:
      if (e.k != Kind::Short && e.k != Kind::Long) break;
      if (e.b == Btn::M && e.k == Kind::Long) { g_ctx.scene = Scene::Home; break; }
      {
        int ids[5], n = playItems(ids);
        if (e.b == Btn::L) g_ctx.playIdx = (g_ctx.playIdx + n - 1) % n;
        else if (e.b == Btn::R) g_ctx.playIdx = (g_ctx.playIdx + 1) % n;
        else if (ids[g_ctx.playIdx] == 0) leavesStart(now);
        else if (ids[g_ctx.playIdx] == 1) echoStart(now);
        else if (ids[g_ctx.playIdx] == 2) liftStart(now);
        else if (ids[g_ctx.playIdx] == 3) danceStart(now);
        else dripStart(now);
      }
      break;
    case Scene::Leaves:
    case Scene::Echo:
    case Scene::Lift:
    case Scene::Dance:
    case Scene::Drip: {
      pet::games::PressKind pk;
      if (!toGamePress(e.k, pk)) break;
      pet::Button btn = pet::Button(uint8_t(e.b));
      if (g_ctx.scene == Scene::Leaves) g_ctx.leaves.onButton(btn, pk, now);
      else if (g_ctx.scene == Scene::Echo) g_ctx.echo.onButton(btn, pk, now);
      else if (g_ctx.scene == Scene::Lift) g_ctx.lift.onButton(btn, pk, now);
      else if (g_ctx.scene == Scene::Dance) g_ctx.dance.onButton(btn, pk, now);
      else g_ctx.drip.onButton(btn, pk, now);
      break;
    }
    case Scene::MotionSetup:
      if (e.b == Btn::M && e.k == Kind::Long) {
        g_ctx.scene = Scene::Settings;
        break;
      }
      if (e.b == Btn::M && e.k == Kind::Short && !g_ctx.msCaptureAt && g_ctx.msStep < 4) {
        g_ctx.msCaptureAt = now + 1500;  // let it settle, then average 1 s
        g_ctx.msSum[0] = g_ctx.msSum[1] = g_ctx.msSum[2] = 0;
        g_ctx.msN = 0;
      }
      break;
    case Scene::WakeAsk:
      if (e.k != Kind::Short) break;
      if (e.b == Btn::M) {
        react(g_ctx.pet->wake(), Anim::Wake, now);
        showToast(g_ctx, "*yawn*", now);
      }
      g_ctx.scene = Scene::Home;
      break;
    case Scene::Carousel:
      buildMenu();
      if ((e.b == Btn::L) && (e.k == Kind::Short || e.k == Kind::Repeat)) g_ctx.carouselIdx = (g_ctx.carouselIdx + kItemCount - 1) % kItemCount;
      if ((e.b == Btn::R) && (e.k == Kind::Short || e.k == Kind::Repeat)) g_ctx.carouselIdx = (g_ctx.carouselIdx + 1) % kItemCount;
      if (e.b == Btn::M && e.k == Kind::Short) openItem(menuIds[g_ctx.carouselIdx], now);
      if (e.b == Btn::M && e.k == Kind::Long) g_ctx.scene = Scene::Home;
      break;
    case Scene::Pantry: {
      int count = g_ctx.pet->s.riverBerry > 0 ? 3 : 2;
      if (e.b == Btn::L && e.k == Kind::Short) g_ctx.pantryIdx = (g_ctx.pantryIdx + count - 1) % count;
      if (e.b == Btn::R && e.k == Kind::Short) g_ctx.pantryIdx = (g_ctx.pantryIdx + 1) % count;
      if (e.b == Btn::M && e.k == Kind::Short) {
        g_ctx.scene = Scene::Home;
        if (g_ctx.pantryIdx == 2 && g_ctx.pet->s.riverBerry > 0) {
          Reaction r = g_ctx.pet->feedBerry();
          react(r, Anim::Snack, now);
          if (r == Reaction::Ok) showToast(g_ctx, "yummy river berry!", now);
        } else {
          bool fav = (g_ctx.pantryIdx == 0) == (g_ctx.pet->favouriteFood() == pet::Food::Cracker);
          Reaction r = g_ctx.pantryIdx == 0 ? g_ctx.pet->feedCracker() : g_ctx.pet->feedRaindrop();
          react(r, g_ctx.pantryIdx == 0 ? Anim::Eat : Anim::Snack, now);
          if (r == Reaction::Ok) {
            Weather w = g_ctx.pet->weather();
            if (g_ctx.pantryIdx == 1 && w == Weather::Storm) showToast(g_ctx, "caught a storm drop!", now);
            else if (g_ctx.pantryIdx == 1 && w == Weather::Rain) showToast(g_ctx, "fresh from the sky!", now);
            else if (fav) showToast(g_ctx, "its favourite!", now);
          }
        }
      }
      if (e.b == Btn::M && e.k == Kind::Long) g_ctx.scene = Scene::Carousel;
      break;
    }
    case Scene::Shop:
      if (e.b == Btn::M && e.k == Kind::Long) { g_ctx.scene = Scene::Home; break; }
      if (e.k != Kind::Short && e.k != Kind::Repeat) break;
      if (e.b == Btn::L) g_ctx.shopIdx = (g_ctx.shopIdx + 6) % 7;
      else if (e.b == Btn::R) g_ctx.shopIdx = (g_ctx.shopIdx + 1) % 7;
      else if (e.b == Btn::M) {
        if (g_ctx.shopIdx == 6) {
          g_ctx.scene = Scene::Home;
        } else if (g_ctx.shopIdx == 0) {
          if (g_ctx.pet->buyBerry()) { showToast(g_ctx, "bought River Berry!", now); markDirty(true); }
          else showToast(g_ctx, g_ctx.pet->s.riverBerry >= pet::rules::kBerryMax ? "pantry full (max 9)" : "not enough dew", now);
        } else if (g_ctx.shopIdx >= 1 && g_ctx.shopIdx <= 4) {
          uint8_t th = uint8_t(g_ctx.shopIdx - 1);
          bool had = (g_ctx.pet->s.ownedThemes & (1u << th)) != 0;
          if (g_ctx.pet->buyOrSelectTheme(th)) {
            showToast(g_ctx, had ? "theme applied!" : "new theme unlocked!", now);
            markDirty(true);
          } else showToast(g_ctx, "not enough dew", now);
        } else {
          int sv = g_ctx.pet->buyMysteryPebble();
          if (sv >= 0) {
            g_ctx.pet->takeSouvenir();
            char msg[36];
            snprintf(msg, sizeof(msg), "found: %s!", pet::souvenirName(sv));
            showToast(g_ctx, msg, now, 3000);
            markDirty(true);
          } else {
            showToast(g_ctx, g_ctx.pet->souvenirCount() >= pet::rules::kSouvenirCount ? "all 8 collected!" : "not enough dew", now);
          }
        }
      }
      break;
    case Scene::Brush:
      if ((e.b == Btn::L || e.b == Btn::R) && e.k == Kind::Short) {
        int side = int(e.b);
        if (side != g_ctx.brushLast) {  // alternate L and R to sweep
          g_ctx.brushLast = side;
          Reaction r = g_ctx.pet->brushSweep();
          ++g_ctx.brushSweeps;
          startAnim(g_ctx, Anim::Brush);
          if (g_ctx.weather.snowDust > 0) triggerSnowPuff(g_ctx, now);
          if (r == Reaction::Revived) {
            g_ctx.scene = Scene::Home;
            react(r, Anim::Revive, now);
          }
          markDirty();
        }
      }
      if (e.b == Btn::M) {
        g_ctx.scene = Scene::Home;
        if (g_ctx.brushSweeps && g_ctx.pet->s.clean >= 90) startAnim(g_ctx, Anim::Happy);
      }
      break;
    case Scene::Status:
      if (e.b == Btn::L && e.k == Kind::Short) g_ctx.statusPage = (g_ctx.statusPage + 3) % 4;
      if (e.b == Btn::R && e.k == Kind::Short) g_ctx.statusPage = (g_ctx.statusPage + 1) % 4;
      if (e.b == Btn::M) g_ctx.scene = Scene::Home;
      break;
    case Scene::Settings: {
      auto& st = g_ctx.pet->s.settings;
      if (e.k == Kind::Long && e.b == Btn::M) {
        g_ctx.editing = false;
        g_ctx.scene = g_ctx.pet->s.stage == Stage::Dewstone ? Scene::Hatch : Scene::Home;
        break;
      }
      if (e.k != Kind::Short && e.k != Kind::Repeat) break;
      if (g_ctx.editing) {  // L/R change the value, M saves
        if (e.b == Btn::M) {
          g_ctx.editing = false;
          g_ctx.pet->updateTz(nowEpoch());
          markDirty(true);
        } else {
          int d = e.b == Btn::R ? 1 : -1;
          if (g_ctx.settingsIdx == S_ZONE) st.zoneHours = int8_t(st.zoneHours + d > 14 ? -12 : st.zoneHours + d < -12 ? 14 : st.zoneHours + d);
          else {
            uint16_t& v = g_ctx.settingsIdx == S_QFROM ? st.quietStartMin : st.quietEndMin;
            v = uint16_t((v / 60 + (d > 0 ? 1 : 23)) % 24 * 60);
          }
        }
        break;
      }
      if (e.b == Btn::L) {
        g_ctx.settingsIdx = (g_ctx.settingsIdx + kSettingCount - 1) % kSettingCount;
      } else if (e.b == Btn::R) {
        g_ctx.settingsIdx = (g_ctx.settingsIdx + 1) % kSettingCount;
      } else if (e.b == Btn::M && e.k == Kind::Short) {
        if (editable(g_ctx.settingsIdx)) g_ctx.editing = true;
        if (g_ctx.settingsIdx == S_CLOCK) showClockSet();
        if (g_ctx.settingsIdx == S_SUMMER) {
          st.euSummer = !st.euSummer;
          g_ctx.pet->updateTz(nowEpoch());
          markDirty(true);
        }
        if (g_ctx.settingsIdx == S_PAUSE) {
          st.paused = !st.paused;
          markDirty(true);
          showToast(g_ctx, st.paused ? "napping in the moss bed" : "welcome back", now);
        }
        if (g_ctx.settingsIdx == S_WIFI) {
          net::startSetupAp();
          g_ctx.scene = Scene::WifiSetup;
        }
        if (g_ctx.settingsIdx == S_SYNC) {
          if (!net::haveCreds()) showToast(g_ctx, "do WiFi setup first", now);
          else {
            g_ctx.syncRequested = true;
            net::startSync();
          }
        }
        if (g_ctx.settingsIdx == S_MOTION && imu::ok()) {
          g_ctx.scene = Scene::MotionSetup;
          g_ctx.msStep = 0;
          g_ctx.msCaptureAt = 0;
        }
        if (g_ctx.settingsIdx == S_ROTATE) {
          st.rotateMode = uint8_t((st.rotateMode + 1) % 3);
          if (st.rotateMode == 2 && (!imu::ok() || !g_ctx.motion.cal().valid))
            showToast(g_ctx, "do Motion setup for auto", now, 2500);
          display::setFlipped(isFlipped(g_ctx));
          markDirty(true);
        }
        if (g_ctx.settingsIdx == S_NEW) g_ctx.scene = Scene::ResetAsk;  // destructive: its own confirm screen
        if (g_ctx.settingsIdx == S_ABOUT) {
          char m[32];
          snprintf(m, sizeof(m), "MAC %s", net::macAddr());
          showToast(g_ctx, m, now, 5000);
        }
      }
      break;
    }
    case Scene::ResetAsk:  // only a long hold of M erases; anything else cancels
      if (e.b == Btn::M && e.k == Kind::Long) {
        Serial.println("reset from settings");
        save::erase();
        delay(100);
        ESP.restart();
      } else if (e.k == Kind::Short) {
        g_ctx.scene = Scene::Settings;
        showToast(g_ctx, "nothing was erased", now);
      }
      break;
    case Scene::WifiSetup:
      if (e.b == Btn::M) {
        net::stopSetupAp();
        g_ctx.scene = Scene::Settings;
      }
      break;
    case Scene::ClockSet: {
      if (e.b == Btn::M && e.k == Kind::Long) {
        applyClock(true);
        break;
      }
      int step = 0;
      if (e.b == Btn::L && (e.k == Kind::Short || e.k == Kind::Repeat)) step = -1;
      if (e.b == Btn::R && (e.k == Kind::Short || e.k == Kind::Repeat)) step = +1;
      if (step) {
        if (g_ctx.csField == 0) g_ctx.csHour = (g_ctx.csHour + step + 24) % 24;
        if (g_ctx.csField == 1) g_ctx.csMin = (g_ctx.csMin + step * (e.k == Kind::Repeat ? 5 : 1) + 60) % 60;
        if (g_ctx.csField == 2) g_ctx.csDay = (g_ctx.csDay - 1 + step + monthDays(g_ctx.csMon, g_ctx.csYear)) % monthDays(g_ctx.csMon, g_ctx.csYear) + 1;
        if (g_ctx.csField == 3) g_ctx.csMon = (g_ctx.csMon - 1 + step + 12) % 12 + 1;
        if (g_ctx.csField == 4) g_ctx.csYear = g_ctx.csYear + step < 2024 ? 2024 : g_ctx.csYear + step > 2099 ? 2099 : g_ctx.csYear + step;
        if (g_ctx.csDay > monthDays(g_ctx.csMon, g_ctx.csYear)) g_ctx.csDay = monthDays(g_ctx.csMon, g_ctx.csYear);
      }
      if (e.b == Btn::M && e.k == Kind::Short) {
        if (g_ctx.csField < 4) ++g_ctx.csField;
        else applyClock(false);
      }
      break;
    }
    case Scene::Name: {
      if ((e.b == Btn::L) && (e.k == Kind::Short || e.k == Kind::Repeat)) g_ctx.nameChar = (g_ctx.nameChar + 26) % 27;
      if ((e.b == Btn::R) && (e.k == Kind::Short || e.k == Kind::Repeat)) g_ctx.nameChar = (g_ctx.nameChar + 1) % 27;
      if (e.b == Btn::M && e.k == Kind::Short) {
        if (g_ctx.nameChar == 26 || g_ctx.nameLen == 8) finishName();
        else {
          g_ctx.nameBuf[g_ctx.nameLen++] = char('A' + g_ctx.nameChar);
          g_ctx.nameBuf[g_ctx.nameLen] = 0;
          if (g_ctx.nameLen == 8) g_ctx.nameChar = 26;
        }
      }
      if (e.b == Btn::M && e.k == Kind::Long && g_ctx.nameLen) g_ctx.nameBuf[--g_ctx.nameLen] = 0;
      break;
    }
    case Scene::Hatch:
      if (e.b == Btn::R && e.k == Kind::Long) {  // hold Wait = menu (the menu is on the right later too); Settings only
        g_ctx.settingsIdx = 0;
        g_ctx.editing = false;
        g_ctx.scene = Scene::Settings;
        break;
      }
      if (e.k != Kind::Short) break;
      if (g_ctx.hatchPhase == 0) {  // Nudge, Listen or Wait: it starts to warm up
        g_ctx.hatchPhase = 1;
        g_ctx.hatchStartMs = now;
      }
      if (e.b != Btn::R) {
        uint32_t wobbleEnd = now + 500;
        g_ctx.hatchWobbleUntil = wobbleEnd ? wobbleEnd : 1u;  // Wait just lets it be
      }
      if (e.b == Btn::M) showToast(g_ctx, "...a faint hum", now);
      if (e.b == Btn::R) showToast(g_ctx, "you wait quietly", now);
      break;
  }
}

void greet(uint32_t now) {
  if (g_ctx.pet->s.stage == Stage::Dewstone || g_ctx.pet->s.dormant) return;
  g_ctx.greetStartMs = now + 300;
  g_ctx.greetEndMs = g_ctx.greetStartMs;
  for (int i = 0; i < 5; ++i) g_ctx.greetEndMs += g_ctx.pet->motif(i).len * 100u;
  if (!g_ctx.pet->asleep()) {
    if (g_ctx.pet->s.bond >= 60) startAnim(g_ctx, Anim::Happy);          // happy hop
    if (g_ctx.pet->s.bond > 150) g_ctx.greetEndMs += 600;                // seam flares a little longer
  }
  if (now - g_ctx.lastCheckInMs > 3600000ul || !g_ctx.lastCheckInMs) {
    g_ctx.pet->noteCheckIn(nowEpoch());
    g_ctx.lastCheckInMs = now;
    markDirty();
  }
}

void finishSendOff(uint32_t now) {
  char line[48];
  snprintf(line, sizeof(line), "%s %s %lud", g_ctx.pet->s.name[0] ? g_ctx.pet->s.name : "?", pet::stageName(g_ctx.pet->s.adultForm),
           (unsigned long)(g_ctx.pet->s.totalLivedMin / 1440));
  save::appendPast(line);
  pet::Settings keep = g_ctx.pet->s.settings;
  uint16_t head = g_ctx.pet->packMotifHead();
  pet::Trait heir = g_ctx.pet->dominant();
  uint16_t keepDew = g_ctx.pet->s.dew, keepSouv = g_ctx.pet->s.souvenirs;
  uint8_t keepBerry = g_ctx.pet->s.riverBerry, keepTheme = g_ctx.pet->s.roomTheme, keepOwned = g_ctx.pet->s.ownedThemes;
  uint32_t e = nowEpoch();
  g_ctx.pet->s = pet::PetState();
  g_ctx.pet->s.settings = keep;
  g_ctx.pet->s.dew = keepDew;
  g_ctx.pet->s.souvenirs = keepSouv;
  g_ctx.pet->s.riverBerry = keepBerry;
  g_ctx.pet->s.roomTheme = keepTheme;
  g_ctx.pet->s.ownedThemes = keepOwned;
  g_ctx.pet->seed((uint64_t(esp_random()) << 32) | esp_random(), (uint64_t(esp_random()) << 32) | esp_random());
  g_ctx.pet->s.inheritedMotif = head;
  g_ctx.pet->s.inheritedTrait = uint8_t(heir);  // the graduate passes on its strongest trait
  g_ctx.pet->s.lastSimEpoch = e;
  g_ctx.hatchPhase = 0;
  g_ctx.sendOffAsked = false;
  g_ctx.scene = Scene::Hatch;
  showToast(g_ctx, "a new Dewstone...", now, 3000);
  markDirty(true);
}

const char* kMsPrompt[4] = {"hold it flat, screen up", "tilt it to the LEFT", "tilt it to the RIGHT",
                            "turn it screen DOWN"};

void drawMotionSetup(uint32_t now) {
  memset(display::fb, C_STRIP, sizeof(display::fb));
  statusStrip(g_ctx);
  display::text(80, 18, "Motion setup", C_TEXT, 1);
  char s[24];
  snprintf(s, sizeof(s), "step %d of 4", g_ctx.msStep + 1);
  display::text(80, 34, s, C_DIM, 1);
  display::text(80, 52, kMsPrompt[g_ctx.msStep < 4 ? g_ctx.msStep : 3], C_ACCENT, 1);
  display::text(80, 70, g_ctx.msCaptureAt ? "hold still..." : "then press MIDDLE", C_DIM, 1);
  if (g_ctx.msStep == 3) display::text(80, 84, "(MIDDLE is at the bottom)", C_DIM, 1);
  drawToast(g_ctx, now);
  softKeys(g_ctx, "", g_ctx.msCaptureAt ? "..." : "ready", "");
}

void hatchStep(uint32_t now) {
  if (g_ctx.hatchPhase == 1 && now - g_ctx.hatchStartMs >= pet::rules::kDewstoneMin * 60000ull) {
    g_ctx.hatchPhase = 2;
    g_ctx.hatchPhaseMs = now;
  } else if (g_ctx.hatchPhase == 2 && now - g_ctx.hatchPhaseMs > 2000) {
    g_ctx.hatchPhase = 3;
    g_ctx.hatchPhaseMs = now;
  } else if (g_ctx.hatchPhase == 3 && now - g_ctx.hatchPhaseMs > 1500) {
    g_ctx.pet->hatch();
    markDirty(true);
    g_ctx.nameLen = 0;
    g_ctx.nameBuf[0] = 0;
    g_ctx.nameChar = 0;
    g_ctx.scene = Scene::Name;
  }
}

// ---------------------------------------------------------------- save policy
void maybeSave(uint32_t now) {
  bool due = g_ctx.dirty && (g_ctx.urgentSave || now - g_ctx.dirtySinceMs > 10000);
  if (!due && now - g_ctx.lastSaveMs > 300000 && g_ctx.dirty) due = true;
  if (!due) return;
  if (save::store(g_ctx.pet->s)) {
    g_ctx.dirty = g_ctx.urgentSave = false;
    g_ctx.lastSaveMs = now;
  }
}

// ---------------------------------------------------------------- console
void printStat() {
  const auto& s = g_ctx.pet->s;
  Serial.printf("%s '%s' full %u joy %u clean %u energy %u health %u bond %u | sleep %d sick %d dormant %d armed %d imm %u\n",
                pet::stageName(s.stage), s.name, s.full, s.joy, s.clean, s.energy, s.health, s.bond, int(s.sleep),
                s.sick, s.dormant, s.armed, s.immunityMin);
  Serial.printf("  need %s (+%u) | lived %lu min, stage %lu min | ledger answered %u unanswered %u | epoch %lu clock %d | %s%s %s%s\n",
                pet::needName(g_ctx.pet->topNeed()), g_ctx.pet->needCount(), (unsigned long)s.totalLivedMin,
                (unsigned long)s.stageLivedMin, s.ledger.answered, s.ledger.unanswered, (unsigned long)nowEpoch(),
                int(s.settings.clock), pet::seasonName(g_ctx.pet->season()), g_ctx.pet->seasonOverridden() ? "*" : "",
                pet::weatherName(g_ctx.pet->weather()), g_ctx.pet->weatherOverridden() ? "*" : "");
}

}  // namespace

// ---------------------------------------------------------------- internal core helpers
AppContext& ctx() { return g_ctx; }

void motionSetupStep(AppContext& c, uint32_t now) {
  if (!c.msCaptureAt || int32_t(now - c.msCaptureAt) < 0) return;
  c.msSum[0] += c.lastAcc[0];
  c.msSum[1] += c.lastAcc[1];
  c.msSum[2] += c.lastAcc[2];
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
  if (cal.valid) {
    c.motion.setCal(cal);
    imu::storeCal(cal);
  }
  Serial.printf("motion cal: tilt axis %d sign %d, up axis %d sign %d, %s\n", cal.tiltAxis, cal.tiltSign, cal.upAxis, cal.upSign,
                cal.valid ? "saved" : "FAILED (tilt more)");
  showToast(c, cal.valid ? "motion learned!" : "tilt a bit more", now, 2500);
  c.scene = Scene::Settings;
}

void swallowHeldButtons(AppContext& c) {
  gestures.swallowHeld();
  c.rightDown = false;
  c.midDown = false;
}

void setScene(AppContext& c, Scene next, uint32_t nowMs, bool swallowHeld) {
  c.scene = next;
  (void)nowMs;
  if (swallowHeld) swallowHeldButtons(c);
}

void pushEvent(Btn b, Kind k) {
  if (qLen < 8) queue[(qHead + qLen++) % 8] = {b, k};
}

void sleepScreenNow(AppContext& c) {
  swallowHeldButtons(c);
  c.screenOn = false;
  c.nuzzling = false;
  c.peekUntilMs = 0;
  display::sleep(true);
  if (c.pet) c.pet->setScreenOn(false);
  forceSave();
}

// ---------------------------------------------------------------- public
pet::Pet& thePet() { return *g_ctx.pet; }

void markDirty(bool urgent) {
  if (!g_ctx.dirty) g_ctx.dirtySinceMs = millis();
  g_ctx.dirty = true;
  g_ctx.urgentSave |= urgent;
}

void forceSave() {
  markDirty(true);
  maybeSave(millis());
}

void showClockSet() {
  g_ctx.csBaseEpoch = nowEpoch();
  int m = localMinutes(g_ctx, g_ctx.csBaseEpoch);
  g_ctx.csHour = m / 60;
  g_ctx.csMin = m % 60;
  time_t t = time_t(int64_t(g_ctx.csBaseEpoch) + g_ctx.pet->s.settings.tzOffsetSec);
  struct tm tmv;
  gmtime_r(&t, &tmv);
  g_ctx.csDay = tmv.tm_mday;
  g_ctx.csMon = tmv.tm_mon + 1;
  g_ctx.csYear = tmv.tm_year + 1900;
  g_ctx.csField = 0;
  g_ctx.scene = Scene::ClockSet;
}

void begin(pet::Pet& p, bool havePet) {
  g_ctx.pet = &p;
  g_ctx.gameRng.seed_((uint64_t(esp_random()) << 32) | esp_random(), (uint64_t(esp_random()) << 32) | esp_random());
  display::setFlipped(isFlipped(g_ctx));
  bool imuOk = imu::begin();
  pet::ImuCal cal;
  if (imuOk && imu::loadCal(cal)) g_ctx.motion.setCal(cal);
  Serial.printf("imu: %s, motion setup %s\n", imuOk ? "ok" : "not found", cal.valid ? "loaded" : "not done");
  net::begin();
  if (net::haveCreds()) net::startSync();  // the clock screen closes by itself when this succeeds
  g_ctx.lastInputMs = millis();
  // Ask for the time only when it is truly unknown (a brand-new board); otherwise carry on.
  bool unknown = g_ctx.pet->s.settings.clock == pet::ClockState::None;
  if (!havePet) {
    g_ctx.scene = Scene::Hatch;
    g_ctx.hatchPhase = 0;
  } else {
    g_ctx.scene = Scene::Home;
    greet(millis());
  }
  if (unknown) showClockSet();
}

void consoleLine(const char* line) {
  char cmd[16] = "";
  char arg[16] = "";
  long v = 0;
  int n = sscanf(line, "%15s %15s %ld", cmd, arg, &v);
  auto& s = g_ctx.pet->s;
  if (!strcmp(cmd, "stat")) {
    printStat();
  } else if (!strcmp(cmd, "set") && n == 3) {
    uint8_t val = uint8_t(v < 0 ? 0 : v > 255 ? 255 : v);
    if (!strcmp(arg, "full")) s.full = val;
    else if (!strcmp(arg, "joy")) s.joy = val;
    else if (!strcmp(arg, "clean")) s.clean = val;
    else if (!strcmp(arg, "energy")) s.energy = val;
    else if (!strcmp(arg, "health")) s.health = val;
    else if (!strcmp(arg, "bond")) s.bond = val;
    else if (!strcmp(arg, "sick")) s.sick = val;
    else if (!strcmp(arg, "dormant")) { s.health = 0; g_ctx.pet->tick(); }
    else if (!strcmp(arg, "wander")) { s.dormant = val != 0; s.wanderedOff = val != 0; }
    else if (!strcmp(arg, "stage")) { s.stage = Stage(val % 8); if (pet::isAdult(s.stage)) s.adultForm = s.stage; startAnim(g_ctx, Anim::Evolve); }
    else if (!strcmp(arg, "adultdays")) { s.stageLivedMin = uint32_t(val) * 1440; g_ctx.sendOffAsked = false; }
    else if (!strcmp(arg, "dew")) { s.dew = uint16_t(val); }
    else { Serial.println("set full|joy|clean|energy|health|bond|sick|dormant|stage <v>"); return; }
    markDirty(true);
    printStat();
  } else if ((!strcmp(cmd, "warp") || !strcmp(cmd, "ff")) && n >= 2) {
    long mins = atol(arg);
    for (long i = 0; i < mins; ++i) {
      g_ctx.pet->tick();
      if (i % 60 == 59 || i == mins - 1) {
        Serial.printf("  +%ld min: ", i + 1);
        printStat();
      }
    }
    markDirty(true);
  } else if (!strcmp(cmd, "btn")) {  // virtual button: btn l|m|r [long|hold|release]
    char which[4] = "", how[8] = "";
    sscanf(line, "%*s %3s %7s", which, how);
    Btn b = which[0] == 'l' ? Btn::L : which[0] == 'r' ? Btn::R : Btn::M;
    Kind k = !strcmp(how, "long") ? Kind::Long : !strcmp(how, "repeat") ? Kind::Repeat : !strcmp(how, "hold") ? Kind::HoldStart : !strcmp(how, "release") ? Kind::HoldEnd : Kind::Short;
    if (k == Kind::Short && (g_ctx.scene == Scene::Dance || (g_ctx.scene == Scene::Lift && b == Btn::M))) pushEvent(b, Kind::Down);
    else pushEvent(b, k);
    Serial.println("ok");
  } else if (!strcmp(cmd, "do")) {  // care actions for testing: do nuzzle|brush|tea|cracker|rain|bed
    char what[10] = "";
    sscanf(line, "%*s %9s", what);
    uint32_t now = millis();
    g_ctx.lastInputMs = now;
    g_ctx.scene = Scene::Home;
    if (!strcmp(what, "nuzzle")) react(g_ctx.pet->nuzzle(), Anim::Happy, now);
    else if (!strcmp(what, "brush")) react(g_ctx.pet->brushSweep(), Anim::Brush, now);
    else if (!strcmp(what, "tea")) react(g_ctx.pet->mend(), Anim::Tea, now);
    else if (!strcmp(what, "cracker")) react(g_ctx.pet->feedCracker(), Anim::Eat, now);
    else if (!strcmp(what, "rain")) react(g_ctx.pet->feedRaindrop(), Anim::Snack, now);
    else if (!strcmp(what, "bed")) react(g_ctx.pet->tuckIntoBed(), Anim::Tuck, now);
    else if (!strcmp(what, "read")) react(g_ctx.pet->readBook(), Anim::Read, now);
    Serial.println(g_ctx.toast);
  } else if (!strcmp(cmd, "go")) {  // jump to a scene for testing: go home|lift|dance|echo|leaves|status|settings
    char where[12] = "";
    sscanf(line, "%*s %11s", where);
    uint32_t now = millis();
    g_ctx.lastInputMs = now;
    if (!strcmp(where, "lift")) liftStart(now);
    else if (!strcmp(where, "dance")) danceStart(now);
    else if (!strcmp(where, "drip")) dripStart(now);
    else if (!strcmp(where, "echo")) echoStart(now);
    else if (!strcmp(where, "leaves")) leavesStart(now);
    else if (!strcmp(where, "status")) { g_ctx.statusPage = 0; g_ctx.scene = Scene::Status; }
    else if (!strcmp(where, "settings")) { g_ctx.settingsIdx = 0; g_ctx.scene = Scene::Settings; }
    else if (!strcmp(where, "shop")) { g_ctx.shopIdx = 0; g_ctx.scene = Scene::Shop; }
    else g_ctx.scene = Scene::Home;
    Serial.println("ok");
  } else if (!strcmp(cmd, "shot")) {  // framebuffer as hex: "SHOT", 256 LUT rgb, then 160x128 indices
    Serial.println("SHOT");
    char hx[3];
    for (int i = 0; i < 256; ++i) {
      uint8_t r, g, b;
      display::lutRgb(uint8_t(i), r, g, b);
      Serial.printf("%02x%02x%02x", r, g, b);
    }
    Serial.println();
    for (int y = 0; y < display::H; ++y) {
      for (int x = 0; x < display::W; ++x) {
        snprintf(hx, sizeof(hx), "%02x", display::fb[y * display::W + x]);
        Serial.write(hx, 2);
      }
      Serial.println();
    }
    Serial.println("END");
  } else if (!strcmp(cmd, "heap")) {
    Serial.printf("free %lu, largest %lu, min %lu\n", (unsigned long)ESP.getFreeHeap(),
                  (unsigned long)heap_caps_get_largest_free_block(MALLOC_CAP_8BIT), (unsigned long)ESP.getMinFreeHeap());
  } else if (!strcmp(cmd, "time") && n >= 2) {
    uint32_t e = uint32_t(strtoul(arg, nullptr, 10));
    uint32_t old = nowEpoch();
    setEpoch(e);
    g_ctx.pet->onClockStepped(old, e);
    s.settings.clock = pet::ClockState::Known;
    if (g_ctx.scene == Scene::ClockSet) g_ctx.scene = s.stage == Stage::Dewstone ? Scene::Hatch : Scene::Home;
    markDirty(true);
    Serial.printf("clock set to %lu (rebased)\n", (unsigned long)e);
  } else if (!strcmp(cmd, "led")) {
    led::set(!strcmp(arg, "on") ? led::Pattern::Test : !strcmp(arg, "need") ? led::Pattern::NeedPulse
             : !strcmp(arg, "sick") ? led::Pattern::SickPulse : led::Pattern::Off);
  } else if (!strcmp(cmd, "save")) {
    if (!strcmp(arg, "dump")) {
      static uint8_t buf[512];
      size_t len = save::encode(s, buf, sizeof(buf));
      Serial.printf("save (%u bytes): ", unsigned(len));
      for (size_t i = 0; i < len; ++i) Serial.printf("%02x", buf[i]);
      Serial.println();
    } else {
      forceSave();
      Serial.printf("saved seq %lu\n", (unsigned long)save::lastSeq());
    }
  } else if (!strcmp(cmd, "wifi")) {
    char ss[33] = "", pw[65] = "";
    if (sscanf(line, "%*s %32s %64s", ss, pw) >= 1) {
      net::storeCreds(ss, pw);
      Serial.printf("wifi saved for '%s'\n", ss);
    } else {
      Serial.printf("wifi: %s (MAC %s)\n", net::haveCreds() ? net::ssid() : "not set", net::macAddr());
    }
  } else if (!strcmp(cmd, "ntp")) {
    g_ctx.syncRequested = true;
    net::startSync();
    Serial.println("ntp: syncing...");
  } else if (!strcmp(cmd, "imu")) {
    const auto& c = g_ctx.motion.cal();
    Serial.printf("acc mg: %d %d %d, lean %d, face-down %d, cal valid %d tilt axis %d sign %d up axis %d sign %d\n",
                  g_ctx.lastAcc[0], g_ctx.lastAcc[1], g_ctx.lastAcc[2], g_ctx.motion.lean(), g_ctx.motion.faceDown(),
                  int(c.valid), int(c.tiltAxis), int(c.tiltSign), int(c.upAxis), int(c.upSign));
  } else if (!strcmp(cmd, "hatch")) {
    g_ctx.pet->hatch();
    if (g_ctx.scene == Scene::Hatch) g_ctx.scene = Scene::Home;
    markDirty(true);
  } else if (!strcmp(cmd, "weather")) {
    if (n >= 2) {
      int8_t ov = -2;
      if (!strcmp(arg, "auto")) ov = -1;
      else if (!strcmp(arg, "clear")) ov = int8_t(Weather::Clear);
      else if (!strcmp(arg, "mist")) ov = int8_t(Weather::Mist);
      else if (!strcmp(arg, "rain")) ov = int8_t(Weather::Rain);
      else if (!strcmp(arg, "storm")) ov = int8_t(Weather::Storm);
      else if (!strcmp(arg, "snow")) ov = int8_t(Weather::Snow);
      if (ov >= -1) {
        g_ctx.pet->setWeatherOverride(ov);
        resetWeatherFx(g_ctx, g_ctx.pet->weather());
        uint32_t now = millis();
        g_ctx.lastInputMs = now;
        if (g_ctx.screenOn && g_ctx.scene == Scene::Home) showToast(g_ctx, weatherToast(g_ctx.pet->weather()), now);
        Serial.printf("weather: %s (%s)\n", pet::weatherName(g_ctx.pet->weather()),
                      g_ctx.pet->weatherOverridden() ? "manual" : "auto");
      } else {
        Serial.println("usage: weather clear|mist|rain|storm|snow|auto");
      }
    } else {
      Serial.printf("weather: %s (%s) | season: %s (%s)\n", pet::weatherName(g_ctx.pet->weather()),
                    g_ctx.pet->weatherOverridden() ? "manual" : "auto", pet::seasonName(g_ctx.pet->season()),
                    g_ctx.pet->seasonOverridden() ? "manual" : "auto");
    }
  } else if (!strcmp(cmd, "season")) {
    if (n >= 2) {
      int8_t ov = -2;
      if (!strcmp(arg, "auto")) ov = -1;
      else if (!strcmp(arg, "spring")) ov = int8_t(Season::Spring);
      else if (!strcmp(arg, "summer")) ov = int8_t(Season::Summer);
      else if (!strcmp(arg, "autumn")) ov = int8_t(Season::Autumn);
      else if (!strcmp(arg, "winter")) ov = int8_t(Season::Winter);
      if (ov >= -1) {
        g_ctx.pet->setSeasonOverride(ov);
        g_ctx.lastInputMs = millis();
        Serial.printf("season: %s (%s) | weather: %s (%s)\n", pet::seasonName(g_ctx.pet->season()),
                      g_ctx.pet->seasonOverridden() ? "manual" : "auto", pet::weatherName(g_ctx.pet->weather()),
                      g_ctx.pet->weatherOverridden() ? "manual" : "auto");
      } else {
        Serial.println("usage: season spring|summer|autumn|winter|auto");
      }
    } else {
      Serial.printf("season: %s (%s)\n", pet::seasonName(g_ctx.pet->season()),
                    g_ctx.pet->seasonOverridden() ? "manual" : "auto");
    }
  } else if (!strcmp(cmd, "reset")) {
    save::erase();
    ESP.restart();
  } else {
    Serial.println("commands: stat | set <stat> <v> | warp <min> | heap | time <epoch> | led on|need|sick|off |"
                   " save [dump] | hatch | reset | imu | wifi <ssid> <pass> | ntp |"
                   " weather [clear|mist|rain|storm|snow|auto] | season [spring|summer|autumn|winter|auto]");
  }
}

void update(uint32_t now) {
  pollGestures(now);
  motionStep(g_ctx, now);
  netStep(g_ctx, now);
  Ev e;
  while (popEvent(e)) {
    g_ctx.lastInputMs = now;
    if (!g_ctx.screenOn) {  // a press while the screen is off only wakes it
      g_ctx.screenOn = true;
      g_ctx.motion.resetTiltAnchor();
      display::sleep(false);
      g_ctx.pet->setScreenOn(true);
      greet(now);
      continue;
    }
    handle(e, now);
  }

  const SceneTraits tr = sceneTraits(g_ctx.scene);
  if (tr.isGame) g_ctx.pet->input();

  // the sim follows the wall clock (catch-up included); paused or no change -> nothing runs
  bool wasSick = g_ctx.pet->s.sick, wasDormant = g_ctx.pet->s.dormant;
  Stage wasStage = g_ctx.pet->s.stage;
  if (g_ctx.pet->advanceTo(nowEpoch())) {
    if (g_ctx.pet->s.sick != wasSick || g_ctx.pet->s.dormant != wasDormant || g_ctx.pet->s.stage != wasStage) markDirty(true);
    else markDirty();
  }
  if (g_ctx.pet->s.stage != wasStage && wasStage != Stage::Dewstone) {  // grew up
    char t[28];
    snprintf(t, sizeof(t), "grew into %s!", pet::stageName(g_ctx.pet->s.stage));
    startAnim(g_ctx, Anim::Evolve);
    showToast(g_ctx, t, now, 4000);
    if (!g_ctx.screenOn) {  // a big moment: wake the screen for it
      g_ctx.screenOn = true;
      g_ctx.motion.resetTiltAnchor();
      display::sleep(false);
      g_ctx.lastInputMs = now;
    }
  } else if (int sv = g_ctx.pet->takeSouvenir(); sv >= 0 && g_ctx.scene == Scene::Home) {
    char t[36];
    snprintf(t, sizeof(t), "found: %s!", pet::souvenirName(sv));
    showToast(g_ctx, t, now, 3500);
  }

  // screen power: off after 30 s without input (never during the hatch or a game)
  bool busy = tr.alwaysKeepAwake || (g_ctx.scene == Scene::Hatch && g_ctx.hatchPhase >= 1);
  if (busy) g_ctx.lastInputMs = now;
  if (g_ctx.screenOn && !busy && now - g_ctx.lastInputMs > kScreenOffMs) {
    g_ctx.scene = g_ctx.scene == Scene::Hatch ? Scene::Hatch : Scene::Home;
    sleepScreenNow(g_ctx);
  }
  g_ctx.pet->setScreenOn(g_ctx.screenOn);
  updateLed(g_ctx);
  led::update(now);
  maybeSave(now);

  bool rolling = g_ctx.rollX != 0 || g_ctx.rollVel > 1.0f || g_ctx.rollVel < -1.0f;
  uint32_t frameMs = (tr.isGame || rolling) ? kGameFrameMs : tr.frameMs;
  if ((int32_t)(now - g_ctx.nextFrameMs) < 0) return;
  g_ctx.nextFrameMs = now + frameMs;
  ++g_ctx.frame;
  if (!g_ctx.screenOn) return;

  if (g_ctx.anim != Anim::None) {
    g_ctx.lastInputMs = now;  // a reaction playing is activity too
    if (++g_ctx.animFrame >= animLen(g_ctx.anim)) {
      if (g_ctx.anim == Anim::Farewell) finishSendOff(now);
      g_ctx.anim = Anim::None;
    }
  }
  if (g_ctx.pet->s.groggy && g_ctx.anim == Anim::None && (g_ctx.frame % 64) == 0) g_ctx.pet->s.groggy = false;
  if (g_ctx.scene == Scene::Hatch) hatchStep(now);
  weatherStep(g_ctx, now);
  rollStep(g_ctx, now);
  if (g_ctx.scene == Scene::Leaves) leavesStep(now);
  if (g_ctx.scene == Scene::Echo) echoStep(now);
  if (g_ctx.scene == Scene::Lift) liftStep(now);
  if (g_ctx.scene == Scene::Dance) danceStep(now);
  if (g_ctx.scene == Scene::Drip) dripStep(now);

  switch (g_ctx.scene) {
    case Scene::Home: drawHome(now); break;
    case Scene::WakeAsk:
      drawHome(now);
      gfx::fillRect(30, 40, 100, 30, C_STRIP);
      gfx::frameRect(30, 40, 100, 30, C_BORDER);
      display::text(80, 50, "Wake it up?", C_TEXT, 1);
      softKeys(g_ctx, "no", "yes", "no");
      break;
    case Scene::SendOff:
      drawHome(now);
      gfx::fillRect(14, 30, 132, 50, C_STRIP);
      gfx::frameRect(14, 30, 132, 50, C_BORDER);
      display::text(80, 38, "a long, good life...", C_TEXT, 1);
      display::text(80, 52, "graduate downriver?", C_DIM, 1);
      display::text(80, 66, "(its Dewstone keeps its heart)", C_DIM, 1);
      softKeys(g_ctx, "not yet", "graduate", "not yet");
      break;
    case Scene::MotionSetup: drawMotionSetup(now); break;
    case Scene::WifiSetup: drawWifiSetup(); break;
    case Scene::ResetAsk: drawResetAsk(); break;
    case Scene::PlayPick: drawPlayPick(now); break;
    case Scene::Echo: drawEcho(); break;
    case Scene::Lift: drawLift(now); break;
    case Scene::Dance: drawDance(now); break;
    case Scene::Drip: drawDrip(now); break;
    case Scene::Carousel: drawCarousel(now); break;
    case Scene::Pantry: drawPantry(now); break;
    case Scene::Shop: drawShop(now); break;
    case Scene::Brush: drawBrush(now); break;
    case Scene::Status: drawStatus(); break;
    case Scene::Settings: drawSettings(now); break;
    case Scene::ClockSet: drawClockSet(now); break;
    case Scene::Name: drawName(now); break;
    case Scene::Hatch: drawHatch(now); break;
    case Scene::Leaves: drawLeaves(now); break;
  }
  if (g_ctx.scene != Scene::Hatch && !(g_ctx.scene == Scene::Echo && g_ctx.echo.litStone() >= 0)) animateSeam(g_ctx, now);
  display::push();
}

}  // namespace app
