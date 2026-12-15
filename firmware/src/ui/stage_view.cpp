#include "ui_internal.h"

#include <Arduino.h>

#include "hal/display.h"

namespace app {

namespace {

using pet::Need;
using pet::Season;
using pet::Sleep;
using pet::Stage;
using pet::Weather;

const art::Sprite& idleFrame(AppContext& c, uint32_t now, bool& puff) {
  puff = (now % 3200) >= 1600;
  if (pet::timeReached(now, c.nextBlinkMs)) {
    uint32_t blinkEnd = now + 140;
    c.blinkUntilMs = blinkEnd ? blinkEnd : 1u;
    c.nextBlinkMs = now + 2500 + esp_random() % 4000;
  }
  bool blink = activeDeadline(now, c.blinkUntilMs);
  const auto& F = form(c);
  return puff ? (blink ? *F.puff_blink : *F.puff)
              : (blink ? *F.rest_blink : *F.rest);
}

void drawBurrs(const AppContext& c, int bx, int by, bool flip) {
  static const int8_t kPos[4][2] = {{9, 6}, {27, 4}, {16, 3}, {32, 10}};
  int n = c.pet->burrs();
  for (int i = 0; i < n; ++i) {
    int lx = flip ? (40 - art::burr.w - kPos[i][0]) : kPos[i][0];
    gfx::blitStage(art::burr, bx + lx, by + kPos[i][1]);
  }
}

}  // namespace

const art::FormFrames& formFor(pet::Stage st) {
  switch (st) {
    case pet::Stage::Child: return art::kForms[1];
    case pet::Stage::Brightstone: return art::kForms[2];
    case pet::Stage::Cobble: return art::kForms[3];
    case pet::Stage::Elder: return art::kForms[4];
    case pet::Stage::Skimmer: return art::kForms[5];
    case pet::Stage::Driftle: return art::kForms[6];
    default: return art::kForms[0];
  }
}

const art::FormFrames& form(const AppContext& c) { return formFor(c.pet->s.stage); }

void drawStage(AppContext& c, uint32_t now, const StageOverride* ov) {
  const auto& s = c.pet->s;
  const auto& F = form(c);
  bool night = c.pet->inQuietHours(nowEpoch()) || s.sleep == Sleep::Bedtime;
  Season curSeason = c.pet->season();
  Weather curWeather = c.pet->weather();
  uint8_t flashAmt = c.weather.lightningStage == 2 ? 180 : c.weather.lightningStage == 1 ? 80 : 0;
  gfx::envPalette(night, s.roomTheme, curSeason, curWeather, flashAmt);
  gfx::sickTint(s.sick);
  gfx::blitStage(art::riverbank, 0, 0);
  if (night) {  // drifting glow-specks over the water
    for (int i = 0; i < 6; ++i) {
      int x = (i * 23 + int(now / 300) * (i % 2 ? 1 : -1) + 400) % 80;
      int y = 24 + (i * 7) % 14 + int((now / 700 + i) % 3);
      gfx::fillRect(x * 2, gfx::STAGE_Y + y * 2, 2, 2, E_GLOW);
    }
  }
  drawWeatherBack(now, curSeason, curWeather, night);

  int dx = 0, dy = 0;
  bool flip = false;
  const art::Sprite* body = nullptr;
  bool puff = false, idleDream = false;
  const bool nuzzleGlow = activeDeadline(now, c.nuzzleGlowUntil);

  static const int8_t kHop[] = {0, -2, -4, -5, -4, -2, 0, 1, 0, -2, -3, -2, 0, 0};
  const int f = c.animFrame;
  if (c.anim == Anim::Tuck) {  // yawn, sink, settle into the moss bed
    body = f < 6 ? F.eat0 : f < 12 ? F.tired : F.sleep;
    dy = f < 6 ? -1 : f < 12 ? 1 : 1;
  } else if (s.dormant) {
    body = F.sleep;
    dy = ((now / 1000) % 2) ? 0 : 1;  // tiny breathing bob
  } else if (s.sleep != Sleep::Awake) {
    body = F.sleep;
    dy = ((now / 1600) % 2);
  } else if (ov && ov->body) {
    body = ov->body;
    dx = ov->dx;
    dy = ov->dy;
    flip = ov->flip;
  } else if (c.anim != Anim::None) {
    switch (c.anim) {
      case Anim::Eat:
        if (f < 6) { body = F.eat0; dy = -1; }                         // mouth open, leaning in
        else if (f == 6) { body = F.chew; }                           // chomp!
        else if (f < 20) { body = (f / 2) % 2 ? F.chew : F.eat1; dy = (f % 4 < 2) ? 0 : 1; }
        else { body = f % 2 ? F.happy1 : F.happy0; dy = kHop[(f - 20) % 14]; }
        break;
      case Anim::Snack:
        if (f < 6) { body = F.eat0; dy = -2; }                         // looking up, mouth open
        else if (f < 10) { body = f % 2 ? F.happy1 : F.happy0; dy = f % 2 ? -1 : 1; }
        else if (f < 16) { body = (f / 2) % 2 ? F.chew : F.eat1; }
        else { body = F.happy0; dy = kHop[(f - 16) % 14]; }
        break;
      case Anim::Happy:
      case Anim::Hi:
        body = f % 2 ? F.happy1 : F.happy0;
        dy = kHop[f % 14];
        break;
      case Anim::Revive:
        if (f < 6) body = F.tired;
        else { body = f % 2 ? F.happy1 : F.happy0; dy = kHop[(f - 6) % 14]; }
        break;
      case Anim::Wake:
        if (f < 6) { body = F.tired; dy = 1; }
        else if (f < 9) { body = F.eat0; dy = -1; }                    // a big yawn
        else { body = f % 2 ? F.happy1 : F.happy0; dy = kHop[(f - 9) % 14]; }
        break;
      case Anim::Refuse:
        body = F.refuse;
        dx = f < 8 ? ((f % 2) ? 1 : -1) : 0;
        break;
      case Anim::Read:
        if (f < 28) {
          body = (f % 10 == 4) ? F.rest_blink : F.rest;
          dx = ((f / 6) % 2) ? 1 : -1;
        } else {
          body = f % 2 ? F.happy1 : F.happy0;
          dy = kHop[(f - 28) % 14];
        }
        break;
      case Anim::Brush:
        body = F.happy0;
        dx = (f % 2) ? 1 : -1;  // a ticklish giggle
        break;
      case Anim::Tea:
        if (f < 5) body = F.happy0;
        else if (f < 18) { body = (f / 3) % 2 ? F.chew : F.eat0; dy = 0; }  // sip, sip
        else { body = F.happy0; dy = kHop[(f - 18) % 14] / 2; }
        break;
      case Anim::Evolve: body = F.happy0; dy = (f / 2) % 2 ? -1 : 0; break;
      case Anim::Dizzy: body = F.refuse; dx = (f % 4 < 2) ? 1 : -1; break;
      case Anim::Farewell:
        body = F.rest;
        dx = f * 2;  // rolls off the stage edge into the water
        flip = true;
        break;
      default: break;
    }
  } else if (c.nuzzling || nuzzleGlow) {
    body = F.happy0;
    dy = 2;  // presses toward the glass
  } else {
    Need n = c.pet->topNeed();
    if (n == Need::Hungry || n == Need::Tired) {
      body = n == Need::Tired ? F.tired : F.sad;
      dy = 2;  // sunk low into the water
    } else if (n == Need::Bored) {
      body = F.sad;
      dx = ((now / 600) % 4 == 1) ? 1 : ((now / 600) % 4 == 3) ? -1 : 0;  // slow rocking
    } else if (s.sick) {
      body = &idleFrame(c, now, puff);
      dx = (c.frame % 4 == 0) ? 1 : (c.frame % 4 == 2 ? -1 : 0);  // shiver
    } else {
      body = &idleFrame(c, now, puff);
      dy = -1;  // perched high: content
      uint32_t ph = now % 8000;  // every 8 s, a little personality moment
      if (ph < 1600) {
        switch (c.pet->dominant()) {
          case pet::Trait::Curious:  // looks around
            flip = ph < 800;
            dx = ph < 800 ? -2 : 2;
            break;
          case pet::Trait::Playful:  // two little bounces
            body = F.happy0;
            dy = (ph / 200) % 2 ? -3 : 0;
            break;
          case pet::Trait::Shy:  // ducks into the water, then peeks
            body = F.rest_blink;
            dy = ph < 1000 ? 3 : 1;
            break;
          case pet::Trait::HungryHearted:  // daydreams of crackers
            body = (ph / 200) % 2 ? F.chew : F.rest;
            idleDream = true;
            break;
          case pet::Trait::Calm:  // a long, slow, contented breath
            body = F.rest_blink;
            dy = ph < 800 ? 0 : 1;
            break;
          default: break;
        }
      }
    }
    if (s.groggy && (now / 4000) % 2 == 0) body = F.tired;
    if (curWeather == Weather::Storm) {  // hunkers down slightly in a storm, blinks at distant sky-flash
      dy += (c.pet->dominant() == pet::Trait::Shy) ? 2 : 1;
      if (c.weather.lightningStage > 0) {
        body = F.rest_blink;
        dx += (c.weather.lightningStage == 2 ? -1 : 1);
      }
    }
  }

  const int bx = PET_LX + dx + c.rollX, by = PET_LY + dy;
  if (s.wanderedOff && s.dormant) {  // only its leaf note is here, and a rolled trail leading downstream
    gfx::blitStage(art::leaf_note, 29, 25);
    gfx::blitStage(art::tiny_tracks, 51, 36);
  } else
    gfx::blitStage(*body, bx, by, flip);
  if (s.sleep == Sleep::Bed && !s.dormant) gfx::blitStage(art::moss_bed, 17, 33);  // over the pet's base
  if (!s.dormant && s.sleep == Sleep::Awake && !(ov && ov->hideBurrs)) drawBurrs(c, bx, by, flip);
  if (ov && ov->drawProp) ov->drawProp(c, dx, now);
  if (c.anim == Anim::Dizzy)  // little stars circling its head
    for (int i = 0; i < 3; ++i) {
      int a = (c.animFrame * 2 + i * 4) % 12;
      static const int8_t kCx[12] = {0, 3, 5, 6, 5, 3, 0, -3, -5, -6, -5, -3},
                          kCy[12] = {-3, -3, -2, 0, 2, 3, 3, 3, 2, 0, -2, -3};
      gfx::blitStage((i % 2) ? art::sparkle0 : art::sparkle1, PET_LX + 18 + c.rollX + kCx[a] * 2, PET_LY - 3 + kCy[a]);
    }
  const bool present = !s.dormant && c.scene != Scene::Hatch;
  if (present && s.clean < 60) {  // dirt: one spot, then two, then three (under the waterline)
    gfx::blitStage(art::mud_spot_a, bx + 5, by + 16);
    if (s.clean < 40) gfx::blitStage(art::mud_spot_b, bx + 25, by + 18);
    if (s.clean < 20) gfx::blitStage(art::mud_spot_c, bx + 5, by + 10);
  }
  gfx::blitStage((c.frame / 4) % 2 ? art::waterline1 : art::waterline0, (gfx::STAGE_LW - 48) / 2, 38);
  bool backSnowOk = present && s.sleep == Sleep::Awake && body != F.sad && body != F.tired;
  drawWeatherFront(c, now, curWeather, bx, by, backSnowOk);
  if (s.dormant && !s.wanderedOff) gfx::blitStage(art::leaf_blanket, 19, 37);
  if (present && s.sleep == Sleep::Awake && c.anim == Anim::None) {
    const bool alt = (c.frame / 4) % 2;
    if (s.clean < 20) {  // very dirty: dust and a little smell
      gfx::blitStage(alt ? art::dust_puff1 : art::dust_puff0, bx - 6, by + 13);
      gfx::blitStage(alt ? art::stink_wisp1 : art::stink_wisp0, alt ? bx + 2 : bx + 34, by - 2 - int(c.frame % 4) / 2);
    }
    if (s.sick && (now / 2500) % 2 == 0) gfx::blitStage(art::sniffle_drip, bx + 18, by + 13);
    if (c.scene == Scene::Home) {
      Need n = c.pet->topNeed();
      if (n == Need::Hungry && (now / 700) % 2 == 0) gfx::blitStage(art::tummy_rumble, bx + 37, by + 13);
      if (n == Need::Bored) gfx::blitStage(art::bored_dots, bx + 31, by);
      if (activeDeadline(now, c.sweatyUntil)) gfx::blitStage(art::sweat_beads, bx + 14, by + 6);
    }
  }  // tucked up to the chin, after the waterline

  // floating z's while asleep / dormant
  if ((s.dormant && !s.wanderedOff) || (!s.dormant && s.sleep != Sleep::Awake)) {
    for (int i = 0; i < 2; ++i) {
      int t = int((now / 200 + i * 8) % 16);
      gfx::blitStage(art::zz, PET_LX + 30 + t / 4, PET_LY - 2 - t / 2);
    }
  }
  if (idleDream) {  // a tiny thought of a cracker
    gfx::fillEllipse((bx + 34) * 2, gfx::STAGE_Y + (by - 4) * 2, 9, 7, C_WHITE);
    gfx::blitStage(art::cracker, bx + 31, by - 7);
  }
  // reaction overlays
  const int mx = PET_LX + 17 + c.rollX, my = PET_LY + 15;  // the mouth
  if (c.anim == Anim::Eat) {
    if (f < 6) {  // the cracker arcs in from the right
      int x = mx + 26 - f * 26 / 5, y = my - 12 + f * 12 / 5 - f * (5 - f) / 2;
      gfx::blitStage(art::cracker, x, y);
    } else if (f < 20) {
      for (int i = 0; i < 4; ++i) {  // crumbs burst out, then tumble into the water
        int t = f - 6;
        int x = mx + (i - 2) * (2 + t / 3), y = my + 1 + t * (i % 2 ? 2 : 1) / 2;
        if (y < 40) gfx::blitStage(i % 2 ? art::crumb2 : art::crumb, x, y);
      }
    } else if (f < 25) {
      gfx::blitStage(art::sparkle_big, PET_LX + 30, PET_LY - 2 + (f - 20) / 2);
    }
  }
  if (c.anim == Anim::Snack) {
    if (f < 6) gfx::blitStage(art::raindrop, mx + 1, PET_LY - 10 + f * 3);  // the drop falls in
    else if (f < 10) gfx::blitStage(f % 2 ? art::splash1 : art::splash0, mx - 5, PET_LY + 1);
    else if (f >= 16) gfx::blitStage(art::sparkle_big, PET_LX + 30, PET_LY - 1);
  }
  if (c.anim == Anim::Brush) {  // the leaf brush sweeps across the fluff from the pressed side, a burr flies off
    bool fromRight = (c.brushLast == int(Btn::R));
    const art::Sprite& br = f % 2 ? art::bristle1 : art::bristle0;
    int brX = fromRight ? (bx + 38 - br.w - f * 3) : (bx + 2 + f * 3);
    gfx::blitStage(br, brX, by + 1 + (f % 2), fromRight);
    if (f >= 2) {
      int buX = fromRight ? (bx + 12 - art::burr.w - f * 2) : (bx + 28 + f * 2);
      gfx::blitStage(art::burr, buX, by + 2 - f * 2);
    }
  }
  if (c.anim == Anim::Tea) {
    if (f < 18) {
      int x = f < 5 ? mx + 26 - f * 3 : mx + 9;
      gfx::blitStage((c.frame / 3) % 2 ? art::teacup1 : art::teacup0, x, my - 4);
    } else {
      for (int i = 0; i < 2; ++i)  // warmth spreads through it
        gfx::blitStage(art::warmth_puff, PET_LX + 10 + i * 16, PET_LY + 2 - (f - 18) - i * 3);
    }
  }
  if (c.anim == Anim::Tuck && f >= 12) {
    gfx::blitStage(art::moss_bed, 17, 33);
    gfx::blitStage(art::zz_big, PET_LX + 30, PET_LY - 2 - (f - 12) / 2);
  }
  if (c.anim == Anim::Read) {
    // Open storybook in front of Pebblit, turning pages every ~0.75 s
    gfx::blitStage((f / 6) % 2 ? art::book1 : art::book0, PET_LX + 15, PET_LY + 19);
    if (f >= 10 && f < 28 && (f % 8) < 4)
      gfx::blitStage(art::warmth_puff, PET_LX + 28, PET_LY + 2 - (f % 8));
    if (f >= 28) gfx::blitStage(art::sparkle_big, PET_LX + 30, PET_LY - 2);
  }
  if (c.anim == Anim::Refuse || c.anim == Anim::Dizzy)
    gfx::blitStage(art::sweat_drop, bx + 33, by + 2 + (f % 8) / 2);
  if (c.anim == Anim::Hi || c.anim == Anim::Revive) {
    gfx::blitStage(art::sparkle_big, PET_LX + 2, PET_LY - 3 + (f % 4));
    gfx::blitStage(art::sparkle_big, PET_LX + 32, PET_LY - 1 - (f % 4));
  }
  if ((c.nuzzling || nuzzleGlow) && c.anim == Anim::None)  // warm glows float up after a nuzzle
    for (int i = 0; i < 2; ++i) {
      int t = int((c.frame + i * 6) % 12);
      gfx::blitStage(art::warmth_puff, bx + 12 + i * 12, by + 4 - t);
    }
  if (c.anim == Anim::Evolve && c.animFrame < 32 && c.animFrame % 3 == 0)  // shrink-and-grow flash
    gfx::blitStage(art::evolve_flash, PET_LX, PET_LY);
  if (s.stage == Stage::Child && s.sleep != Sleep::Awake && !s.dormant) {  // dreams of its leaning form
    gfx::fillEllipse(134, 30, 22, 14, C_STRIP);
    gfx::fillEllipse(112, 46, 3, 3, C_STRIP);
    gfx::blitSolid(*formFor(c.pet->leaningAdult()).rest, 114, 18, 1, C_DIM);
  }
  if (c.anim == Anim::Happy || c.anim == Anim::Revive || c.anim == Anim::Evolve) {
    for (int i = 0; i < 3; ++i) {
      int x = PET_LX + 4 + int((c.animFrame * 7 + i * 13) % 32);
      int y = PET_LY + int((c.animFrame * 3 + i * 5) % 12);
      gfx::blitStage((c.animFrame + i) % 2 ? art::sparkle0 : art::sparkle1, x, y);
    }
  }
}

void drawBubble(AppContext& c, uint32_t now) {
  Need n = c.pet->topNeed();
  const auto& s = c.pet->s;
  if (s.dormant) {
    gfx::fillRect(4, 15, 152, 12, C_CELL);
    display::text(80, 17, s.wanderedOff ? "exploring - call it home" : "deep asleep - wake gently", C_TEXT, 1);
    return;
  }
  if (n == Need::None || c.anim != Anim::None) return;
  // thought bubble, upper left, with the need's icon
  gfx::fillEllipse(24, 32, 17, 14, C_WHITE);
  gfx::fillEllipse(44, 50, 3, 3, C_WHITE);
  gfx::fillEllipse(49, 57, 2, 2, C_WHITE);
  const art::Sprite* icon = &art::icon_pantry;
  switch (n) {
    case Need::Sick: icon = &art::icon_mend; break;
    case Need::Tired: icon = &art::icon_bed; break;
    case Need::Mossy: icon = &art::icon_brush; break;
    case Need::Bored: icon = &art::icon_play; break;
    default: break;
  }
  gfx::blit(*icon, 12, 20, 2);
  if (c.pet->needCount() > 1) gfx::fillEllipse(38, 22, 2, 2, C_WARN);  // "+" more needs waiting
  c.pet->markShown(n);
  (void)now;
}

const char* bubbleAction(const AppContext& c) {
  if (c.pet->s.dormant) return "Nuzzle";
  if (c.pet->asleep()) return "Wake";
  switch (c.pet->topNeed()) {
    case Need::Hungry: return "Feed";
    case Need::Mossy: return "Brush";
    case Need::Bored: return "Play";
    case Need::Tired: return "Bed";
    case Need::Sick: return "Tea";
    default: return "Hi!";
  }
}

}  // namespace app
