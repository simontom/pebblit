// Lamb Crossing screen (engine: lib/pet_games/src/game_lamb.h). The river runs across the stage; the near
// bank is on the left, the far bank on the right, five stepping stones between them.
#include <cstdio>
#include <cstring>

#include "hal/display.h"
#include "ui_internal.h"

namespace app {
namespace {

using pet::games::LambGame;
constexpr int kWaterY = 82;  // screen y of the water surface
constexpr int kBankY = 92;   // screen y where the lamb stands on a grassy bank (the corner mounds)

int stoneTop(LambGame::Level lv) { return kWaterY - (lv == LambGame::Up ? 6 : 3); }

// Where the lamb's feet are at a spot: on the grassy bank, or on the stone (which sits lower as it sinks).
int feetY(const LambGame& g, int pos, uint32_t now) {
  if (pos <= 0 || pos >= LambGame::kGoal) return kBankY;
  return stoneTop(g.stone(pos, now)) + 1;
}

int spotX(int pos) {  // screen x of a position's centre: 0 near bank .. kGoal far bank
  if (pos <= 0) return 12;
  if (pos >= LambGame::kGoal) return 148;
  return 30 + (pos - 1) * 25;
}

void drawStones(const LambGame& g, uint32_t now) {
  for (int i = 1; i <= LambGame::kStones; ++i) {
    const int x = spotX(i);
    const LambGame::Level lv = g.stone(i, now);
    if (lv != LambGame::Under) gfx::blit(art::step_stone, x - 10, stoneTop(lv), 2);
    if (lv != LambGame::Up) {  // ripples: it is going under (or is under)
      int r = lv == LambGame::Under ? 9 : 6 + int((now / 120) % 3);
      gfx::fillEllipse(x, kWaterY + 2, r, 2, E_FOAM);
      gfx::fillEllipse(x, kWaterY + 2, r - 2, 1, E_WATER_LIGHT);
    }
  }
}

void drawLambSprite(const LambGame& g, uint32_t now) {
  int x = spotX(g.pos()), feet = feetY(g, g.pos(), now);
  bool air = false;
  if (g.splashing(now)) {  // under for a moment: only the splash and its rings show
    int r = 6 + int((LambGame::kSplashMs - g.busyLeftMs(now)) / 90u);
    gfx::fillEllipse(x, kWaterY + 2, r > 14 ? 14 : r, 3, E_FOAM);
    gfx::fillEllipse(x, kWaterY + 2, r > 14 ? 12 : r - 2, 2, E_WATER_LIGHT);
    gfx::blit((now / 150) % 2 ? art::splash1 : art::splash0, x - 14, kWaterY - 10, 2);
    return;
  }
  if (g.hopping(now)) {  // an arc from the last spot
    int t = int(1000u - g.busyLeftMs(now) * 1000u / LambGame::kHopMs);
    x = spotX(g.hopFrom()) + (x - spotX(g.hopFrom())) * t / 1000;
    const int f0 = feetY(g, g.hopFrom(), now);
    feet = f0 + (feet - f0) * t / 1000 - t * (1000 - t) * 40 / 1000000;
    air = true;
  } else if (g.cheering(now)) {
    feet -= int((now / 120) % 2) * 4;
    air = true;
  }
  gfx::blit(air ? art::lamb1 : art::lamb0, x - 12, feet - 16, 2);
}

}  // namespace

void drawLamb(AppContext& c, uint32_t now) {
  const LambGame& g = c.lamb;
  std::memset(display::fb, C_STRIP, sizeof(display::fb));
  gfx::blitStage(art::riverbank, 0, 0);
  drawStones(g, now);
  drawLambSprite(g, now);
  statusStrip(c);
  char hud[32];
  std::snprintf(hud, sizeof(hud), "Lamb Crossing  %d  %lus", g.crossings(), (unsigned long)(g.timeLeftMs(now) / 1000));
  display::text(80, 16, hud, C_TEXT, 1);
  if (g.splashing(now)) display::text(80, 30, "splash! back to the start", C_ACCENT, 1);
  else if (g.cheering(now)) display::text(80, 30, "across! here comes another", C_ACCENT, 1);
  else if (g.crossings() == 0 && g.pos() == 0) display::text(80, 30, "hop when a stone is up", C_DIM, 1);
  const bool idle = !g.hopping(now) && !g.splashing(now) && !g.cheering(now);
  softKeys(c, idle && g.pos() > 0 ? "Back" : "", idle ? "Hop" : "", "");
}

}  // namespace app
