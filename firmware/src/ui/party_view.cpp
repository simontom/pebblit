// The table of a party (Feature 7): background, everybody around the leaf, names, strip, box and keys.
#include "party_view.h"

#include <cstdio>

#include "hal/display.h"
#include "party_view_parts.h"

namespace app {
namespace {

constexpr int kStageBottom = gfx::STAGE_Y + gfx::STAGE_LH * 2;  // the soft keys begin here
constexpr uint8_t kWater = 16 + 9;
constexpr uint32_t kPoseMs = 124;  // one step of a movement: two frames, the pace of the reactions on Home
constexpr uint32_t kWaveMs = 6 * kPoseMs, kChewMs = 14 * kPoseMs, kSparkleMs = 10 * kPoseMs;

struct TableGlides {
  pet::Glide own, friends[pet::kPartyMax], leafMiddle, leafSize;  // friends by seat
};
TableGlides g_glides;

constexpr uint8_t seamOf(uint8_t bank) { return uint8_t(gfx::bankBase(bank) + 10); }
static_assert(seamOf(2) == C_SEAM, "the own pet stays in the creature bank");

pet::Point feet(const pet::PetPlace& p) { return {p.x + pet::kPetW * p.scale / 2, p.y + pet::kPetH * p.scale}; }

void moveBy(pet::Point& what, pet::Point by) {
  what.x += by.x;
  what.y += by.y;
}

void glideTo(pet::Glide& glide, SeatedPet& p, uint32_t now) {
  glide.to(now, feet(p.place));
  const pet::Point by = glide.offset(now);
  p.place.x += by.x;
  p.place.y += by.y;
  moveBy(p.name, by);
  moveBy(p.plate, by);
}

// ---------------------------------------------------------------- one pet

struct Pose {
  const art::Sprite* body = nullptr;
  int dx = 0, dy = 0;  // in pixels of the sprite
};

int hopHeight(uint32_t step) {
  static constexpr int8_t kHop[] = {0, -2, -4, -5, -4, -2, 0, 1, 0, -2, -3, -2, 0};
  return step < sizeof(kHop) ? kHop[step] : 0;
}

int popHeight(uint32_t step) {  // up, and down into the water; low enough to stay clear of the row behind
  static constexpr int8_t kPop[] = {-2, -4, -5, -4, -2, 1, 1, 1, 1, 0};
  return step < sizeof(kPop) ? kPop[step] : 0;
}
constexpr uint32_t kSplashFrom = 5 * kPoseMs, kSplashTo = 10 * kPoseMs, kHopMs = 13 * kPoseMs;

const art::Sprite* idleBody(const art::FormFrames& form, uint8_t seat, uint32_t now) {
  const uint32_t t = now + seat * 1100u;  // everybody breathes and blinks in an own rhythm
  const bool blink = t % 3700 < 140;
  if (t % 3200 >= 1600) return blink ? form.puff_blink : form.puff;
  return blink ? form.rest_blink : form.rest;
}

Pose poseOf(const PartyMember& m, const PartyView& v, uint32_t now) {
  const art::FormFrames& form = formFor(m.card.stage);
  const PartyActs& a = m.acts;
  const bool alternate = (now / kPoseMs) % 2;
  const bool finale = v.screen == pet::PartyScreen::Supper && v.course == pet::Course::Finale;
  Pose p;
  if (a.chew < kChewMs) p.body = (a.chew / kPoseMs / 2) % 2 ? form.chew : form.eat1;
  else if (a.hop < kHopMs || a.splash < kSplashTo || a.wave < kWaveMs) p.body = alternate ? form.happy1 : form.happy0;
  else if (finale || pet::motifAt(m.card.motif, a.glow).on) p.body = form.happy0;
  else if (m.own && v.wornOut) p.body = form.tired;
  else p.body = idleBody(form, m.seat, now);
  if (a.wave < kWaveMs) p.dx = (a.wave / kPoseMs) % 2 ? 1 : -1;
  p.dy = hopHeight(a.hop / kPoseMs) + popHeight(a.splash / kPoseMs);
  if (a.chew < kChewMs && (a.chew / kPoseMs) % 4 >= 2) ++p.dy;  // also seen when its plate hides the mouth
  return p;
}

// Draws `sprite` at a place on the pet's canvas, mirrored with it.
void drawOnPet(const SeatedPet& p, const art::Sprite& sprite, int x, int y, bool flip = false) {
  const pet::PetPlace& at = p.place;
  const int left = at.mirrored ? pet::kPetW - sprite.w - x : x;
  gfx::blit(sprite, at.x + left * at.scale, at.y + y * at.scale, at.scale, flip != at.mirrored);
}

void drawActs(const SeatedPet& p, uint32_t now) {
  const PartyActs& a = p.who->acts;
  const bool alternate = (now / kPoseMs) % 2;
  if (a.wave < kWaveMs || (a.splash >= kSplashFrom && a.splash < kSplashTo)) {
    const art::Sprite drops = inBank(alternate ? art::splash1 : art::splash0, p.bank);
    drawOnPet(p, drops, -2, 17);
    drawOnPet(p, drops, 28, 17, true);
  }
  if (a.sparkle < kSparkleMs) {
    const int rise = int(a.sparkle / kPoseMs) / 2;
    drawOnPet(p, alternate ? art::sparkle1 : art::sparkle0, 5, 5 - rise);
    drawOnPet(p, alternate ? art::sparkle0 : art::sparkle1, 30, 3 - rise);
  }
}

void drawNeed(const PartyView& v, int pets) {
  if (v.need == pet::Need::None) return;
  const pet::Point at = pet::needSpot(pets);
  const art::Sprite& icon = needIcon(v.need);
  gfx::fillEllipse(at.x, at.y, pet::kNeedRadius, pet::kNeedRadius, C_WHITE);
  gfx::fillEllipse(at.x + 10, at.y + 9, 2, 2, C_WHITE);
  gfx::blit(icon, at.x - icon.w / 2, at.y - icon.h / 2, 1);
}

// ---------------------------------------------------------------- strip and box

void drawPartyStrip(const AppContext& c, const PartyView& v) {
  if (!v.words.strip.text[0]) {
    statusStrip(c);
  } else {
    gfx::fillRect(0, 0, display::W, gfx::STAGE_Y, C_STRIP);
    display::text(display::W / 2, 2, v.words.strip.text, C_TEXT, 1);
  }
  if (v.timeLeft == kNoTimeBar) return;
  const int left = v.timeLeft < 1000 ? v.timeLeft : 1000;
  gfx::fillRect(0, 10, display::W, 2, C_BORDER);
  gfx::fillRect(0, 10, display::W * left / 1000, 2, C_ACCENT);
}

void drawBox(const PartyView& v) {
  constexpr int kX = 2, kY = 14, kW = display::W - 2 * kX, kH = 29;
  const bool two = v.words.box[0].text[0] && v.words.box[1].text[0];
  if (!v.words.box[0].text[0] && !v.words.box[1].text[0]) return;
  gfx::fillRect(kX, kY, kW, kH, C_CELL);
  gfx::frameRect(kX, kY, kW, kH, C_BORDER);
  if (two) {
    display::text(display::W / 2, kY + 5, v.words.box[0].text, C_TEXT, 1);
    display::text(display::W / 2, kY + 17, v.words.box[1].text, C_DIM, 1);
  } else {
    const pet::ShownLine& only = v.words.box[v.words.box[0].text[0] ? 0 : 1];
    display::text(display::W / 2, kY + 11, only.text, C_TEXT, 1);
  }
}

}  // namespace

// ---------------------------------------------------------------- parts for the supper too

art::Sprite inBank(const art::Sprite& sprite, uint8_t bank) {
  art::Sprite copy = sprite;
  copy.bank = bank;
  return copy;
}

void partyName(const PartyMember& m, char out[pet::kCardNameLen + 1]) {
  if (m.own) pet::ownName(m.card, out);
  else pet::friendName(m.card, out);
}

TableScene arrangeTable(const PartyView& v, uint32_t now) {
  TableScene s;
  s.pets = v.count() ? v.count() : 1;
  for (const PartyMember& m : v) {
    if (m.own && !s.own.who) {
      s.own = {&m, 2, pet::ownPlace(s.pets), {}, pet::ownPlate(s.pets)};
      glideTo(g_glides.own, s.own, now);
    } else if (s.friendCount < pet::kPartyMax) {
      const int k = s.friendCount++;
      s.friends[k] = {&m, uint8_t(kFriendBank + k), pet::friendPlace(s.pets, k), pet::nameSpot(s.pets, k),
                      pet::friendPlate(s.pets, k)};
      glideTo(g_glides.friends[m.seat % pet::kPartyMax], s.friends[k], now);
    }
  }
  s.leafInFront = s.pets == 2;
  s.leaf = pet::leafShape(s.pets);
  g_glides.leafMiddle.to(now, {s.leaf.x, s.leaf.y});
  g_glides.leafSize.to(now, {s.leaf.rx, s.leaf.ry});
  const pet::Point middle = g_glides.leafMiddle.offset(now), size = g_glides.leafSize.offset(now);
  s.leaf = {s.leaf.x + middle.x, s.leaf.y + middle.y, s.leaf.rx + size.x, s.leaf.ry + size.y};
  return s;
}

void setPartyColours(const TableScene& s, uint8_t mistColour) {
  static constexpr uint8_t kSeatRgb[pet::kPartyMax][3] = {
      {64, 200, 150}, {178, 216, 84}, {96, 132, 244}, {228, 100, 190}};  // clear of the four mood colours
  static constexpr int kMistPercent[4] = {0, 35, 60, 80};
  for (int i = 0; i < 4; ++i) gfx::setColour(P_GLOW + i, kGlowRgb[i][0], kGlowRgb[i][1], kGlowRgb[i][2]);
  for (int i = 0; i < pet::kPartyMax; ++i)
    gfx::setColour(P_SEAT + i, kSeatRgb[i][0], kSeatRgb[i][1], kSeatRgb[i][2]);
  for (int i = 0; i < 3; ++i) {  // the moss of the day, so that the leaf turns to night with the river
    uint8_t r, g, b;
    display::lutRgb(uint8_t(E_MOSS_DARK + i), r, g, b);
    gfx::setColour(uint8_t(P_LEAF_DARK + i), r, g, b);
  }
  gfx::setColour(P_PLATE_RIM, 205, 196, 168);
  gfx::setColour(P_PLATE, 236, 228, 204);
  for (int k = -1; k < s.friendCount; ++k) {
    const SeatedPet& p = k < 0 ? s.own : s.friends[k];
    if (!p.who) continue;
    const pet::PartyCard& card = p.who->card;
    const bool elder = card.stage == pet::Stage::Elder;
    if (k < 0) gfx::creatureTint(card.sick, elder);
    else gfx::creatureBank(p.bank, card.sick, elder, kMistPercent[p.who->mist < 3 ? p.who->mist : 3], mistColour);
    const pet::MotifGlow glow = pet::motifAt(card.motif, p.who->acts.glow);
    if (glow.on) showGlow(seamOf(p.bank), glow);
  }
}

void drawPartyBack(const AppContext& c, const TableScene& s) {
  const bool night = c.pet->inQuietHours(nowEpoch()) || c.pet->s.sleep == pet::Sleep::Bedtime;
  gfx::envPalette(night, c.pet->s.roomTheme, c.pet->season(), pet::Weather::Clear);
  setPartyColours(s, kWater);
  if (s.pets <= 2) {
    gfx::blitStage(art::riverbank, 0, 0);
    return;
  }
  gfx::setClip(0, 12, display::W, 46);  // the far bank moves up and makes room for a second row
  gfx::blit(art::riverbank, 0, -16);
  gfx::resetClip();
  gfx::fillRect(0, 58, display::W, 12, kWater);
  gfx::setClip(0, 70, display::W, kStageBottom - 70);
  gfx::blit(art::riverbank, 0, gfx::STAGE_Y);
  gfx::resetClip();
}

void drawSeated(const SeatedPet& p, const PartyView& v, uint32_t now) {
  if (!p.who) return;
  gfx::setClip(0, gfx::STAGE_Y, display::W, kStageBottom - gfx::STAGE_Y);
  const Pose pose = poseOf(*p.who, v, now);
  SeatedPet moved = p;
  moved.place.x += pose.dx * p.place.scale;
  moved.place.y += pose.dy * p.place.scale;
  drawOnPet(moved, inBank(*pose.body, p.bank), 0, 0);
  if (p.who->card.sick && ((now + p.who->seat * 700u) / 2500) % 2 == 0) drawOnPet(moved, art::sniffle_drip, 18, 13);
  const art::Sprite& ripples = (now / 500) % 2 ? art::waterline1 : art::waterline0;
  const int x = p.place.x - 4 * p.place.scale, y = p.place.y + 22 * p.place.scale;
  gfx::blit(ripples, x, y, p.place.scale);
  // The seam of a small friend is a few pixels, so its glow lights the water too.
  if (p.place.scale == 1 && pet::motifAt(p.who->card.motif, p.who->acts.glow).on)
    gfx::blitSolid(ripples, x, y, p.place.scale, seamOf(p.bank));
  drawActs(p, now);
  gfx::resetClip();
}

void drawPartyLeaf(const pet::LeafShape& leaf) {
  gfx::setClip(0, gfx::STAGE_Y, display::W, kStageBottom - gfx::STAGE_Y);
  gfx::fillEllipse(leaf.x, leaf.y, leaf.rx, leaf.ry, P_LEAF_DARK);
  gfx::fillEllipse(leaf.x, leaf.y - 1, leaf.rx - 2, leaf.ry - 2, P_LEAF);
  gfx::fillEllipse(leaf.x - leaf.rx / 3, leaf.y - leaf.ry / 3, leaf.rx / 3, leaf.ry > 7 ? leaf.ry / 4 : 1,
                   P_LEAF_LIGHT);
  gfx::fillRect(leaf.x - leaf.rx + 6, leaf.y, 2 * leaf.rx - 12, 1, P_LEAF_DARK);
  gfx::resetClip();
}

void drawNamePlate(const SeatedPet& p) {
  char name[pet::kCardNameLen + 1];
  partyName(*p.who, name);
  const int w = display::textWidth(name) + 1, right = display::W - w;
  int x = p.name.x - w / 2;
  if (x > right) x = right;
  if (x < 0) x = 0;
  gfx::fillRect(x, p.name.y, w, 9, C_STRIP);
  display::text(x + 1, p.name.y + 1, name, p.who->mist ? C_DIM : C_TEXT);
  gfx::fillRect(x, p.name.y + 9, w, 1, uint8_t(P_SEAT + p.who->seat % pet::kPartyMax));
  if (p.who->highlighted) gfx::frameRect(x - 1, p.name.y - 1, w + 2, 12, C_ACCENT);
}

void drawPartyChrome(const AppContext& c, const PartyView& v) {
  drawPartyStrip(c, v);
  drawBox(v);
  softKeys(c, v.words.keys[0].text, v.words.keys[1].text, v.words.keys[2].text);
}

// ---------------------------------------------------------------- the screens

void drawPartyTable(const AppContext& c, const PartyView& v, uint32_t now) {
  const TableScene s = arrangeTable(v, now);
  drawPartyBack(c, s);
  for (int k = 0; k < s.friendCount; ++k) drawSeated(s.friends[k], v, now);
  if (s.leafInFront) drawSeated(s.own, v, now);
  if (v.leafOut) drawPartyLeaf(s.leaf);
  if (!s.leafInFront) drawSeated(s.own, v, now);
  drawNeed(v, s.pets);
  for (int k = 0; k < s.friendCount; ++k) drawNamePlate(s.friends[k]);
  drawPartyChrome(c, v);
}

void drawParty(const AppContext& c, const PartyView& v, uint32_t now) {
  if (v.screen == pet::PartyScreen::Table) drawPartyTable(c, v, now);
  else if (v.screen == pet::PartyScreen::Round) drawRoundCard(c, v, now);
  else if (v.course == pet::Course::Card) drawPartyCard(c, v, now);
  else drawSupper(c, v, now);
}

}  // namespace app
