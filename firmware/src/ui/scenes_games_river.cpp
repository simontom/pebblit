#include "ui_internal.h"

#include <cstdio>

#include "hal/display.h"

namespace app {

namespace {

using pet::Sleep;

void drawRiverbankBg(const AppContext& c) {
  bool night = c.pet->inQuietHours(nowEpoch()) || c.pet->s.sleep == Sleep::Bedtime;
  gfx::envPalette(night, c.pet->s.roomTheme, c.pet->season(), c.pet->weather(), 0);
  gfx::blitStage(art::riverbank, 0, 0);
}

int slotX(int slot) { return 30 + slot * 50; }

void drawLeaf(int cx, int cy, bool lifted) {
  int y = cy - (lifted ? 14 : 0);
  gfx::fillEllipse(cx, y, 20, 11, E_MOSS_DARK);
  gfx::fillEllipse(cx, y - 1, 18, 9, E_MOSS);
  gfx::fillEllipse(cx - 5, y - 4, 7, 3, E_MOSS_LIGHT);
  gfx::fillRect(cx - 16, y, 32, 1, E_MOSS_DARK);
}

}  // namespace

void drawLeaves(AppContext& c, uint32_t now) {
  drawRiverbankBg(c);
  int base = 78;
  int t = c.leaves.swapProgressPermille(now);
  int ph = c.leaves.phase();
  int hid = c.leaves.hiddenLeaf();
  int pk = c.leaves.pickedLeaf();
  for (int i = 0; i < 3; ++i) {
    int x = slotX(c.leaves.slotOfLeaf(i)), y = base;
    if (ph == 1 && (i == c.leaves.swapA() || i == c.leaves.swapB())) {
      int other = i == c.leaves.swapA() ? c.leaves.swapB() : c.leaves.swapA();
      int x0 = slotX(c.leaves.slotOfLeaf(i)), x1 = slotX(c.leaves.slotOfLeaf(other));
      x = x0 + (x1 - x0) * t / 1000;
      int arc = (t * (1000 - t)) * 40 / 1000000;
      y = base + (i == c.leaves.swapA() ? -arc : arc / 3);
    }
    bool showReveal = (ph == 0 && (now - c.leaves.phaseStartMs()) < 1400u);
    bool lifted = (showReveal && i == hid) || (ph >= 3 && (i == hid || i == pk));
    if ((showReveal && i == hid) || (ph >= 3 && i == hid)) {
      gfx::fillEllipse(x, base + 2, 5, 4, C_OUTLINE);
      gfx::fillEllipse(x, base + 1, 4, 3, 32 + 5);
      gfx::fillRect(x - 1, base - 1, 2, 1, C_WHITE);  // the glint
    }
    drawLeaf(x, y, lifted);
  }
  char s[32];
  snprintf(s, sizeof(s), "round %d/3   found %d", c.leaves.round() + 1, c.leaves.wins());
  statusStrip(c);
  display::text(80, 18, s, C_TEXT, 1);
  if (ph == 3) display::text(80, 32, pk == hid ? "found it!" : "not there...", C_ACCENT, 1);
  if (ph == 2) softKeys(c, "this", "this", "this");
  else softKeys(c, "", "", "");
}

void drawEcho(AppContext& c) {
  drawRiverbankBg(c);
  static const uint8_t kGlow[3][3] = {{255, 184, 92}, {150, 222, 255}, {255, 140, 132}};
  int lit = c.echo.litStone();
  for (int i = 0; i < 3; ++i) {  // three stones in the shallows; the lit one glows its colour
    int x = 30 + i * 50, y = 70;
    gfx::fillEllipse(x, y + 2, 17, 10, C_OUTLINE);
    gfx::fillEllipse(x, y, 15, 8, lit == i ? uint8_t(C_SEAM) : uint8_t(32 + 4));
    gfx::fillEllipse(x - 4, y - 3, 5, 2, 32 + 5);
  }
  if (lit >= 0) gfx::setColour(C_SEAM, kGlow[lit][0], kGlow[lit][1], kGlow[lit][2]);
  statusStrip(c);
  char s[24];
  snprintf(s, sizeof(s), "length %d", c.echo.length());
  display::text(80, 18, s, C_TEXT, 1);
  if (c.echo.phase() == 1) display::text(80, 32, "your turn", C_ACCENT, 1);
  if (c.echo.phase() == 2) display::text(80, 32, c.echo.roundOk() ? "lovely!" : "oops...", C_ACCENT, 1);
  if (c.echo.phase() == 1) softKeys(c, "glow", "glow", "glow");
  else softKeys(c, "", "", "");
}

void drawDrip(AppContext& c, uint32_t now) {
  drawRiverbankBg(c);
  bool stunned = c.drip.stunned(now);
  bool happy = c.drip.celebratingCatch(now);
  const art::FormFrames& F = form(c);
  const art::Sprite* body = stunned ? F.sad : (happy ? F.happy0 : ((c.frame / 4) % 2 ? F.puff : F.rest));
  int px = c.drip.playerLogicalX();
  int bx = px - 20;
  gfx::blitStage(*body, bx, PET_LY);
  gfx::blitStage((c.frame / 4) % 2 ? art::waterline1 : art::waterline0, (gfx::STAGE_LW - 48) / 2, 38);
  for (int i = 0; i < pet::games::DripGame::kMaxDrops; ++i) {
    const auto& drop = c.drip.drop(i);
    if (!drop.active) continue;
    if (drop.grit) gfx::blitStage(art::burr, drop.x - 3, drop.y);
    else gfx::blitStage(art::raindrop, drop.x - 2, drop.y);
  }
  if (happy) gfx::blitStage(art::sparkle0, px - 2, PET_LY - 3);
  if (stunned) gfx::blitStage(art::sweat_drop, px + 10, PET_LY + 2);
  statusStrip(c);
  char t[28];
  snprintf(t, sizeof(t), "drips %d   %lus", c.drip.caught(), (unsigned long)c.drip.remainingSec(now));
  display::text(80, 16, t, C_TEXT, 1);
  softKeys(c, "<", "Tilt/L/R", ">");
}

void drawSkip(AppContext& c, uint32_t now) {
  drawRiverbankBg(c);
  const art::FormFrames& F = form(c);
  const int ph = c.skip.phase();
  const art::Sprite* body = ph == 1 ? (c.skip.lastSkips() > 0 ? F.happy0 : F.refuse)
                                    : ((c.frame / 4) % 2 ? F.puff : F.rest);
  gfx::blitStage(*body, -2, PET_LY);

  if (ph == 0) {
    const int x0 = 20, y0 = 92, w = 120, h = 8;
    gfx::fillRect(x0 - 1, y0 - 1, w + 2, h + 2, C_OUTLINE);
    gfx::fillRect(x0, y0, w, h, C_CELL);
    int zLo = c.skip.target() - 9;
    int zHi = c.skip.target() + 9;
    int zx = x0 + zLo * w / 100;
    int zw = (zHi - zLo) * w / 100;
    gfx::fillRect(zx, y0, zw, h, uint8_t(13));
    int cx = x0 + c.skip.target() * w / 100;
    gfx::fillRect(cx - 4, y0, 9, h, E_MOSS_LIGHT);
    int mx = x0 + c.skip.meter() * w / 100;
    gfx::fillRect(mx - 1, y0 - 3, 3, h + 6, C_WHITE);
  } else if (ph == 1) {
    const uint32_t el = c.skip.throwElapsedMs(now);
    const int skips = c.skip.lastSkips();
    const int waterY = 82, startX = 42;
    if (skips == 0) {
      if (el < 360u) {
        int t = int(el * 1000u / 360u);
        int px = startX + 26 * t / 1000;
        int py = waterY - (t * (1000 - t)) * 88 / 1000000;
        gfx::fillEllipse(px, py, 4, 2, C_OUTLINE);
        gfx::fillEllipse(px, py, 3, 1, uint8_t(32 + 5));
      } else {
        int r = 3 + int((el - 360u) / 30u);
        if (r > 12) r = 12;
        gfx::fillEllipse(startX + 26, waterY + 1, r, r / 3 + 1, E_FOAM);
      }
      display::text(80, 30, "plunk!", C_ACCENT, 1);
    } else {
      constexpr uint32_t kHopMs = 260u;
      const int stepX = 104 / (skips + 1);
      for (int b = 1; b <= skips; ++b) {
        uint32_t bounceAt = uint32_t(b) * kHopMs;
        if (el < bounceAt) continue;
        uint32_t age = el - bounceAt;
        if (age < 650u) {
          int bx = startX + b * stepX;
          int rx = 3 + int(age / 45u);
          int ry = 1 + rx / 3;
          gfx::fillEllipse(bx, waterY + 1, rx, ry, E_FOAM);
          if (rx > 4) gfx::fillEllipse(bx, waterY + 1, rx - 2, ry > 1 ? ry - 1 : 1, E_WATER_LIGHT);
        }
      }
      if (el < uint32_t(skips + 1) * kHopMs) {
        int hop = int(el / kHopMs);
        int t = int((el % kHopMs) * 1000u / kHopMs);
        int px = startX + hop * stepX + stepX * t / 1000;
        int peak = 22 - hop * 3;
        if (peak < 8) peak = 8;
        int py = waterY - (t * (1000 - t)) * peak * 4 / 1000000;
        gfx::fillEllipse(px, py, 4, 2, C_OUTLINE);
        gfx::fillEllipse(px, py, 3, 1, uint8_t(32 + 5));
      }
      char lbl[20];
      snprintf(lbl, sizeof(lbl), "+%d %s!", skips, skips == 1 ? "skip" : "skips");
      display::text(80, 30, lbl, C_ACCENT, 1);
    }
  }

  statusStrip(c);
  int r = c.skip.round() < pet::games::SkipGame::kThrows ? c.skip.round() : pet::games::SkipGame::kThrows - 1;
  const char* breeze = c.skip.wind() < -3 ? "<~" : c.skip.wind() > 3 ? "~>" : "calm";
  char hud[36];
  snprintf(hud, sizeof(hud), "Skip %d/3  %d  %s", r + 1, c.skip.totalSkips(), breeze);
  display::text(80, 16, hud, C_TEXT, 1);
  if (ph == 0) softKeys(c, "", "Throw", "Back");
  else softKeys(c, "", "", "");
}

}  // namespace app
