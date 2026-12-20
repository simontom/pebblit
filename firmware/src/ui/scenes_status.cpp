#include "ui_internal.h"

#include <cstdio>
#include <cstring>

#include "hal/display.h"
#include "hal/save.h"

namespace app {

namespace {

constexpr int kStatusPages = 7;
static_assert(kStatusFormsPage == kStatusPages - 1, "Forms is the last Status page");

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
  pet::Moment mo = c.pet->moment();  // on a calendar moment its name stands in for the season's
  snprintf(line, sizeof(line), "%s, %s%s", mo != pet::Moment::None ? pet::momentName(mo) : pet::seasonName(c.pet->season()),
           pet::weatherName(c.pet->weather()),
           (c.pet->seasonOverridden() || c.pet->weatherOverridden() || c.pet->momentOverridden()) ? "*" : "");
  display::text(80, 52, line, C_ACCENT, 1);
  int w = s.bond / 52 + 1;  // 1..5 warmth glyphs, never a meter
  for (int i = 0; i < w; ++i) gfx::blit(art::glyph_warmth, 80 - w * 9 + i * 18, 65, 2);
  snprintf(line, sizeof(line), "%u answered / %u unanswered", s.ledger.answered, s.ledger.unanswered);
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
  display::text(80, 85, line, C_TEXT, 1);
  snprintf(line, sizeof(line), "likes %s best", pet::gameName(c.pet->favouriteGame()));
  display::text(80, 96, line, C_TEXT, 1);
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
  snprintf(line, sizeof(line), "souvenirs %d/%d", c.pet->souvenirCount(), pet::rules::kSouvenirCount);
  display::text(80, 78, line, C_ACCENT, 1);
  for (int i = 0; i < pet::rules::kSouvenirCount; ++i) {  // small pictures; missing ones as dim outlines
    int x = 10 + i * 14;
    if ((s.souvenirs >> i) & 1) gfx::blit(souvenirArt(i), x, 90, 1);
    else gfx::blitSolid(souvenirArt(i), x, 90, 1, C_CELL);
  }
}

// The shelf: every souvenir at 2x, collected ones in colour, the rest as dim outlines with "?". The
// highlight walks through the collected ones by itself (LEFT/RIGHT stay page turns) and names each.
void drawSouvenirPage(const AppContext& c, uint32_t now) {
  const auto& s = c.pet->s;
  char line[40];
  display::text(80, 16, "Souvenirs", C_TEXT, 1);
  int owned[pet::rules::kSouvenirCount], n = 0;
  for (int i = 0; i < pet::rules::kSouvenirCount; ++i) {
    if ((s.souvenirs >> i) & 1) owned[n++] = i;
  }
  int pick = n ? owned[(now / 1800) % uint32_t(n)] : -1;
  for (int i = 0; i < pet::rules::kSouvenirCount; ++i) {
    int x = 6 + (i % 5) * 30, y = 27 + (i / 5) * 30;
    bool have = (s.souvenirs >> i) & 1;
    gfx::fillRect(x, y, 28, 28, i == pick ? C_CELL_HELD : C_CELL);
    if (have) {
      gfx::blit(souvenirArt(i), x + 2, y + 2, 2);
    } else {
      gfx::blitSolid(souvenirArt(i), x + 2, y + 2, 2, C_BORDER);
      display::text(x + 14, y + 10, "?", C_DIM, 1);
    }
  }
  if (pick >= 0) {
    snprintf(line, sizeof(line), "%s  (%d/%d)", pet::souvenirName(pick), n, pet::rules::kSouvenirCount);
    display::text(80, 90, line, C_ACCENT, 1);
  } else {
    display::text(80, 90, "none found yet", C_DIM, 1);
  }
}

// The Forms collection: the six adults in a 3x2 grid, raised ones in colour, the others as dark shapes. The
// highlight walks through all six by itself (LEFT/RIGHT stay page turns) and says what grows each.
void drawFormsPage(const AppContext& c, uint32_t now) {
  const auto& s = c.pet->s;
  char line[40];
  const uint8_t n = c.pet->formsRaisedCount();
  snprintf(line, sizeof(line), "Forms %u/%d", n, pet::rules::kAdultFormCount);
  display::text(80, 16, line, n == pet::rules::kAdultFormCount ? C_ACCENT : C_TEXT, 1);
  gfx::creatureTint(false, false);  // the current pet's Elder/sick tint must not colour the collection
  const int pick = int((now / 1800) % uint32_t(pet::rules::kAdultFormCount));
  for (int i = 0; i < pet::rules::kAdultFormCount; ++i) {
    int x = 8 + (i % 3) * 50, y = 27 + (i / 3) * 31;
    const art::Sprite& rest = *formFor(pet::kAdultForms[i]).rest;
    gfx::fillRect(x, y, 44, 28, i == pick ? C_CELL_HELD : C_CELL);
    if ((s.formsRaised >> i) & 1u) gfx::blit(rest, x + 2, y + 1, 1);
    else gfx::blitSolid(rest, x + 2, y + 1, 1, C_BORDER);
  }
  if ((s.formsRaised >> pick) & 1u)
    snprintf(line, sizeof(line), "%s: %s", pet::stageName(pet::kAdultForms[pick]), pet::formHint(pick));
  else
    snprintf(line, sizeof(line), "?  %s", pet::formHint(pick));
  display::text(80, 92, line, (s.formsRaised >> pick) & 1u ? C_ACCENT : C_DIM, 1);
  gfx::creatureTint(s.sick, s.stage == pet::Stage::Elder);  // scenes drawn next expect the pet's own tint
}

void formatBest(char* out, size_t cap, const char* label, uint8_t best) {
  if (best) std::snprintf(out, cap, "%s: %u", label, best);
  else std::snprintf(out, cap, "%s: -", label);
}

void drawMemoriesPage(const AppContext& c) {
  const auto& s = c.pet->s;
  char buf[24];
  display::text(80, 16, "Memories", C_TEXT, 1);

  // game bests: 2 columns x 3 rows (Lift Dance / Drip Skip / Lamb)
  const char* kLabel[5] = {"Lift", "Dance", "Drip", "Skip", "Lamb"};
  const uint8_t kBest[5] = {s.liftBest, s.danceBest, s.dripBest, s.skipBest, s.lambBest};
  for (int i = 0; i < 5; ++i) {
    formatBest(buf, sizeof(buf), kLabel[i], kBest[i]);
    display::text(12 + (i % 2) * 74, 26 + (i / 2) * 10, buf, C_TEXT);
  }

  gfx::fillRect(8, 56, 144, 1, C_BORDER);

  std::snprintf(buf, sizeof(buf), "Seasons %u/4", c.pet->seasonSeenCount());
  display::text(80, 59, buf, C_ACCENT, 1);
  static const char* kSeasonAbbr[4] = {"Spr", "Sum", "Aut", "Win"};
  for (int i = 0; i < 4; ++i) {
    int x = 10 + i * 36;
    bool seen = (s.seasonSeenMask & (1u << i)) != 0;
    gfx::fillRect(x, 68, 32, 11, seen ? C_CELL_HELD : C_CELL);
    display::text(x + 16, 70, seen ? kSeasonAbbr[i] : "?", seen ? C_TEXT : C_DIM, 1);
  }

  std::snprintf(buf, sizeof(buf), "Weather %u/5", c.pet->weatherSeenCount());
  display::text(80, 82, buf, C_ACCENT, 1);
  static const char* kWeatherAbbr[5] = {"Clr", "Mst", "Ran", "Stm", "Snw"};
  for (int i = 0; i < 5; ++i) {
    int x = 7 + i * 30;
    bool seen = (s.weatherSeenMask & (1u << i)) != 0;
    gfx::fillRect(x, 92, 26, 11, seen ? C_CELL_HELD : C_CELL);
    display::text(x + 13, 94, seen ? kWeatherAbbr[i] : "?", seen ? C_TEXT : C_DIM, 1);
  }
}

}  // namespace

void enterStatus(AppContext& c) {
  c.statusPage = 0;
  c.scene = Scene::Status;
}

void drawStatus(AppContext& c, uint32_t now) {
  memset(display::fb, C_STRIP, sizeof(display::fb));
  statusStrip(c);
  switch (c.statusPage) {
    case 0: drawNeedsPage(c); break;
    case 1: drawLifePage(c); break;
    case 2: drawPersonalityPage(c); break;
    case 3: drawJournalPage(c); break;
    case 4: drawSouvenirPage(c, now); break;
    case 5: drawMemoriesPage(c); break;
    case kStatusFormsPage: drawFormsPage(c, now); break;
    default: break;
  }
  char pg[16];
  snprintf(pg, sizeof(pg), "%d/%d", c.statusPage + 1, kStatusPages);
  display::text(156, 16, pg, C_DIM, 2);
  softKeys(c, "<", "Back", ">");
}

void handleStatus(AppContext& c, const Ev& e, uint32_t now) {
  (void)now;
  if (e.b == Btn::L && e.k == Kind::Short) c.statusPage = (c.statusPage + kStatusPages - 1) % kStatusPages;
  if (e.b == Btn::R && e.k == Kind::Short) c.statusPage = (c.statusPage + 1) % kStatusPages;
  if (e.b == Btn::M) c.scene = Scene::Home;
}

}  // namespace app
