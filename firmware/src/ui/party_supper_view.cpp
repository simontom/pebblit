// The leaf supper (Feature 7): dishes on the leaf, plates, favourites, the lights of the finale, and the card.
#include <cstring>

#include "hal/display.h"
#include "party_view.h"
#include "party_view_parts.h"

namespace app {
namespace {

const art::Sprite* dishArt(pet::Dish dish) {
  switch (dish) {
    case pet::Dish::Cracker: return &art::cracker;
    case pet::Dish::Raindrop: return &art::raindrop;
    case pet::Dish::Berry: return &art::river_berry;
    default: return nullptr;
  }
}

void drawStanding(const art::Sprite& sprite, pet::Point at) {  // its lowest row on at.y
  gfx::blit(sprite, at.x - sprite.w / 2, at.y - sprite.h + 1, 1);
}

// One place on the leaf for every member, so that a dish that lands moves no other.
void drawDishes(const PartyView& v, const TableScene& s) {
  int i = 0;
  for (const PartyMember& m : v) {
    const pet::Point at = pet::dishSpot(s.pets, i++, s.pets);
    if (const art::Sprite* dish = dishArt(m.brought)) drawStanding(*dish, at);
  }
}

void drawPlate(const SeatedPet& p) {
  gfx::fillEllipse(p.plate.x, p.plate.y, 7, 2, P_PLATE_RIM);
  gfx::fillEllipse(p.plate.x, p.plate.y - 1, 5, 1, P_PLATE);
  if (p.who->tea) drawStanding(art::teacup0, p.plate);
  else if (const art::Sprite* dish = dishArt(p.who->plate)) drawStanding(*dish, p.plate);
}

bool hasPlate(const SeatedPet& p, pet::Course course) {
  return p.who && !p.who->watching && course >= pet::Course::Serve && course <= pet::Course::Finale;
}

void drawFavourite(const SeatedPet& p) {
  const art::Sprite& dish = p.who->card.favourite == pet::Food::Raindrop ? art::raindrop : art::cracker;
  const pet::Point middle{p.name.x, p.name.y + 5};
  gfx::fillEllipse(middle.x, middle.y, 7, 5, C_WHITE);
  gfx::blit(dish, middle.x - dish.w / 2, middle.y - dish.h / 2, 1);
}

void drawLights(const PartyView& v, uint32_t sinceStartMs) {
  gfx::setClip(0, gfx::STAGE_Y, display::W, gfx::STAGE_LH * 2);
  for (int light = 0; light < pet::kLights; ++light) {
    const pet::LightSource from = pet::lightSource(light, v.count());
    const PartyMember& m = v.at(from.member);
    const pet::Point at = pet::lightSpot(light, sinceStartMs);
    gfx::fillEllipse(at.x, at.y, 3, 3, uint8_t(P_SEAT + m.seat % pet::kPartyMax));
    gfx::fillEllipse(at.x, at.y, 2, 2, uint8_t(P_GLOW + (m.card.motif[from.step].colour & 3)));
  }
  gfx::resetClip();
}

void drawCardCell(const SeatedPet& p, int x, int y) {
  char name[pet::kCardNameLen + 1];
  partyName(*p.who, name);
  const int w = display::textWidth(name), middle = x + 40;
  gfx::blit(inBank(*formFor(p.who->card.stage).happy0, p.bank), middle - pet::kPetW / 2, y, 1);
  display::text(middle, y + 27, name, C_TEXT, 1);
  gfx::fillRect(middle - w / 2, y + 35, w, 1, uint8_t(P_SEAT + p.who->seat % pet::kPartyMax));
}

}  // namespace

void drawSupper(const AppContext& c, const PartyView& v, uint32_t now) {
  const TableScene s = arrangeTable(v, now);
  drawPartyBack(c, s);
  for (int k = 0; k < s.friendCount; ++k) drawSeated(s.friends[k], v, now);
  if (s.leafInFront) drawSeated(s.own, v, now);
  drawPartyLeaf(s.leaf);
  if (s.pets == 1) drawSeated(s.own, v, now);  // everybody else has left: what is on the leaf stays in sight
  if (v.course == pet::Course::Bring || v.course == pet::Course::Look) drawDishes(v, s);
  for (int k = 0; k < s.friendCount; ++k)
    if (hasPlate(s.friends[k], v.course)) drawPlate(s.friends[k]);
  if (s.pets > 2) drawSeated(s.own, v, now);
  if (hasPlate(s.own, v.course)) {
    if (s.pets > 2) drawPartyLeaf({s.own.plate.x, s.own.plate.y - 1, 18, 5});  // the big one is out of its reach
    drawPlate(s.own);
  }
  if (v.course == pet::Course::Finale) drawLights(v, v.finaleMs);
  for (int k = 0; k < s.friendCount; ++k) {
    if (v.course == pet::Course::Bring) drawFavourite(s.friends[k]);
    else drawNamePlate(s.friends[k]);
  }
  drawPartyChrome(c, v);
}

void drawPartyCard(const AppContext& c, const PartyView& v, uint32_t now) {
  memset(display::fb, C_STRIP, sizeof(display::fb));
  const TableScene s = arrangeTable(v, now);
  setPartyColours(s, C_STRIP);
  const bool oneRow = v.count() <= 2;
  int i = 0, k = 0;
  for (const PartyMember& m : v) {
    const SeatedPet& p = &m == s.own.who ? s.own : s.friends[k++];
    drawCardCell(p, v.count() == 1 ? 40 : 80 * (i % 2), oneRow ? 30 : 14 + 37 * (i / 2));
    ++i;
  }
  display::text(display::W / 2, 95, v.words.cardLine.text, C_ACCENT, 1);
  drawPartyChrome(c, v);
}

}  // namespace app
