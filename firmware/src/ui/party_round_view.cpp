// A game with friends (Feature 7): their points in the strip while it runs, and the card with what all of them have
// together.
#include <algorithm>
#include <cstdio>
#include <cstring>

#include "glow_motif.h"
#include "hal/display.h"
#include "party_ui.h"
#include "party_view_parts.h"

namespace app {
namespace {

using T = pet::PartyText;

constexpr int kRowsY = 25, kRowH = 13;
constexpr int kNameX = 14, kPointsX = display::W - 8;

constexpr uint8_t seatColour(uint8_t seat) { return uint8_t(P_SEAT + seat % pet::kPartyMax); }

void drawGoal(int x, int y, int w, int h, unsigned total, unsigned goal) {
  gfx::fillRect(x, y, w, h, C_BORDER);
  if (goal > 0) gfx::fillRect(x, y, int(w * std::min(total, goal) / goal), h, C_ACCENT);
}

const PartyMember* memberOn(const PartyView& v, uint8_t seat) {
  for (const PartyMember& m : v)
    if (m.seat == seat) return &m;
  return nullptr;
}

// A pet has no place on the card: its name hops for a wave, and its colour plays the motif for a glow.
void drawRow(const PartyMember& m, const pet::RoundRow& row, int y, uint32_t now) {
  constexpr uint16_t kNameHopMs = 400;
  const pet::MotifGlow glow = pet::motifAt(m.card.motif, m.acts.glow);
  gfx::fillRect(6, y, 4, 8, glow.on ? uint8_t(P_GLOW + (glow.colour & 3)) : seatColour(m.seat));
  char name[pet::kCardNameLen + 1];
  partyName(m, name);
  const bool there = row.what != T::Rested && row.what != T::InTheMist;
  display::text(kNameX, y + (m.acts.wave < kNameHopMs ? -2 : 0), name, there ? C_TEXT : C_DIM);
  char points[pet::kBoxChars + 1];
  if (row.what == pet::kNoText) snprintf(points, sizeof(points), "%u", unsigned(row.score));
  else pet::partyText(row.what, {}, points, sizeof(points));
  const int left = kPointsX - display::textWidth(points);
  display::text(left, y, points, there ? C_TEXT : C_DIM);
  if (row.best) gfx::blit((now / 250) % 2 ? art::sparkle1 : art::sparkle0, left - 12, y, 1);
}

}  // namespace

void drawRoundCard(const AppContext& c, const PartyView& v, uint32_t now) {
  memset(display::fb, C_STRIP, sizeof(display::fb));
  setPartyColours(arrangeTable(v, now), C_STRIP);
  display::text(display::W / 2, 14, pet::gameName(v.game), C_ACCENT, 1);
  for (int i = 0; i < v.rowCount; ++i)
    if (const PartyMember* m = memberOn(v, v.rows[i].seat)) drawRow(*m, v.rows[i], kRowsY + kRowH * i, now);
  drawGoal(20, 78, display::W - 40, 4, v.total, v.goal);
  display::text(display::W / 2, 86, v.words.together.text, C_TEXT, 1);
  display::text(display::W / 2, 97, v.words.cardLine.text, C_ACCENT, 1);
  drawPartyChrome(c, v);
}

void drawGameChips() {
  const pet::FriendVisit& visit = friendVisit();
  pet::RoundRow rows[pet::kPartyMax];
  const int n = visit.roundShow().rows(visit.party(), visit.round(), rows);
  gfx::fillRect(0, 0, display::W, gfx::STAGE_Y, C_STRIP);
  for (int i = 0; i < n; ++i) {
    const pet::SeatRecord* seat = visit.party().seat(rows[i].seat);
    if (seat == nullptr) continue;
    char name[pet::kCardNameLen + 1], text[pet::kChipChars + 1];
    if (rows[i].seat == visit.party().mySeat()) pet::ownName(seat->card, name);
    else pet::friendName(seat->card, name);
    pet::chipText(name, rows[i].score, n, text, sizeof(text));
    const int x = display::W * i / n;
    gfx::fillRect(x, 1, 3, 8, seatColour(rows[i].seat));
    const bool there = rows[i].what != T::Rested && rows[i].what != T::InTheMist;
    display::text(x + 4, 2, text, there ? C_TEXT : C_DIM);
  }
  drawGoal(0, 10, display::W, 2, visit.round().total(), visit.round().goal());
}

}  // namespace app
