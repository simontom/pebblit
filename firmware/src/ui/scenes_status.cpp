#include "ui_internal.h"

#include <cstdio>
#include <cstring>

#include "hal/display.h"
#include "hal/save.h"

namespace app {

namespace {

void drawNeedsPage(const AppContext& c) {
  const auto& s = c.pet->s;
  display::text(80, 16, "Needs", C_TEXT, 1);
  drawPips(28, 32, art::glyph_cracker, s.full, "food");
  drawPips(28, 46, art::glyph_spark, s.joy, "joy");
  drawPips(28, 60, art::glyph_droplet, s.clean, "clean");
  drawPips(28, 74, art::glyph_moon, s.energy, "energy");
  if (s.sick) display::text(80, 92, "has the sniffles", C_WARN, 1);
}

void drawLifePage(const AppContext& c) {
  const auto& s = c.pet->s;
  char line[40];
  display::text(80, 16, "Life", C_TEXT, 1);
  if (s.stage == pet::Stage::Elder) snprintf(line, sizeof(line), "Elder (was %s)", pet::stageName(s.adultForm));
  else snprintf(line, sizeof(line), "%s", pet::stageName(s.stage));
  display::text(80, 28, line, C_TEXT, 1);
  uint32_t d = s.totalLivedMin / 1440, h = (s.totalLivedMin / 60) % 24;
  snprintf(line, sizeof(line), "age %lud %luh  dew %u", (unsigned long)d, (unsigned long)h, s.dew);
  display::text(80, 40, line, C_DIM, 1);
  snprintf(line, sizeof(line), "%s, %s%s", pet::seasonName(c.pet->season()), pet::weatherName(c.pet->weather()),
           (c.pet->seasonOverridden() || c.pet->weatherOverridden()) ? "*" : "");
  display::text(80, 52, line, C_ACCENT, 1);
  int w = s.bond / 52 + 1;  // 1..5 warmth glyphs, never a meter
  for (int i = 0; i < w; ++i) gfx::blit(art::glyph_warmth, 80 - w * 9 + i * 18, 65, 2);
  snprintf(line, sizeof(line), "answered %u / missed %u", s.ledger.answered, s.ledger.unanswered);
  display::text(80, 82, line, C_DIM, 1);
  if (s.hatchEpoch) {
    char dateStr[24];
    formatDate(c, s.hatchEpoch, dateStr, sizeof(dateStr));
    snprintf(line, sizeof(line), "hatched %s", dateStr);
    display::text(80, 94, line, C_DIM, 1);
  }
}

void drawPersonalityPage(const AppContext& c) {
  const auto& s = c.pet->s;
  char line[40];
  display::text(80, 16, "Personality", C_TEXT, 1);
  static const char* kNames[5] = {"curious", "playful", "shy", "foodie", "calm"};
  for (int i = 0; i < 5; ++i) {
    int y = 30 + i * 11;
    display::text(28, y, kNames[i], int(c.pet->dominant()) == i ? C_ACCENT : C_DIM);
    gfx::fillRect(80, y + 1, 50, 5, C_CELL);
    gfx::fillRect(80, y + 1, s.traits[i] / 2, 5, C_TEXT);
  }
  snprintf(line, sizeof(line), "%s, loves %s", c.pet->earlyBird() ? "early bird" : "night owl",
           c.pet->favouriteFood() == pet::Food::Cracker ? "crackers" : "rain");
  display::text(80, 88, line, C_TEXT, 1);
}

void drawJournalPage(const AppContext& c) {
  const auto& s = c.pet->s;
  char line[40];
  display::text(80, 16, "Journal", C_TEXT, 1);
  char past[400];
  save::readPast(past, sizeof(past));
  if (!past[0]) {
    display::text(80, 50, "no stones have gone", C_DIM, 1);
    display::text(80, 62, "downriver yet", C_DIM, 1);
  }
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
}

}  // namespace

void enterStatus(AppContext& c) {
  c.statusPage = 0;
  c.scene = Scene::Status;
}

void drawStatus(AppContext& c, uint32_t now) {
  (void)now;
  memset(display::fb, C_STRIP, sizeof(display::fb));
  statusStrip(c);
  if (c.statusPage == 0) drawNeedsPage(c);
  else if (c.statusPage == 2) drawPersonalityPage(c);
  else if (c.statusPage == 3) drawJournalPage(c);
  else drawLifePage(c);
  char pg[16];
  snprintf(pg, sizeof(pg), "%d/4", c.statusPage + 1);
  display::text(156, 16, pg, C_DIM, 2);
  softKeys(c, "<", "Back", ">");
}

void handleStatus(AppContext& c, const Ev& e, uint32_t now) {
  (void)now;
  if (e.b == Btn::L && e.k == Kind::Short) c.statusPage = (c.statusPage + 3) % 4;
  if (e.b == Btn::R && e.k == Kind::Short) c.statusPage = (c.statusPage + 1) % 4;
  if (e.b == Btn::M) c.scene = Scene::Home;
}

}  // namespace app
