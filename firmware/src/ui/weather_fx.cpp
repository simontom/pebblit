#include "ui_internal.h"

#include <Arduino.h>

#include "hal/display.h"
#include "hal/mood_light.h"

namespace app {

namespace {

int posMod(int v, int m) {
  int r = v % m;
  return r < 0 ? r + m : r;
}

void drawRainStreak(int sx, int sy, int len, int slant, uint8_t col) {
  for (int k = 0; k < len; ++k) {
    int px = sx - (k * slant) / len;
    int py = sy + k;
    if (px >= 0 && px < display::W && py >= gfx::STAGE_Y && py < gfx::STAGE_Y + gfx::STAGE_LH * 2) {
      display::fb[py * display::W + px] = col;
    }
  }
}

void drawClearSeasonBack(uint32_t now, pet::Season season, bool night, int stageH) {
  if (season == pet::Season::Spring) {  // 5 drifting pink blossom petals
    for (int i = 0; i < 5; ++i) {
      int t = int(now / 160) + i * 19;
      int sx = posMod(i * 31 + t * 2 + ((t / 3) % 3) - 1, display::W);
      int sy = gfx::STAGE_Y + posMod(i * 23 + t, stageH - 12);
      gfx::fillRect(sx, sy, 2, 2, W_PETAL);
    }
  } else if (season == pet::Season::Summer && !night) {  // 5 warm sun-motes (night already has glow-specks)
    for (int i = 0; i < 5; ++i) {
      if (((now / 350 + i * 2) % 4) == 0) continue;
      int sx = posMod(i * 33 + int(now / 260) * (i % 2 ? 1 : -1), display::W);
      int sy = gfx::STAGE_Y + 14 + (i * 15) % 52 + int((now / 600 + i) % 3) * 2;
      gfx::fillRect(sx, sy, 2, 2, E_GLOW);
    }
  } else if (season == pet::Season::Autumn) {  // 5 tumbling leaves
    static const uint8_t kLeafCol[3] = {W_LEAF, 11, 9};
    for (int i = 0; i < 5; ++i) {
      int t = int(now / 150) + i * 23;
      int sx = posMod(i * 37 + t * 2, display::W);
      int sy = gfx::STAGE_Y + posMod(i * 19 + t * 2, stageH - 10);
      gfx::fillRect(sx, sy, 3, 2, kLeafCol[i % 3]);
    }
  } else if (season == pet::Season::Winter) {  // 5 faint frosty horizon glints
    for (int i = 0; i < 5; ++i) {
      if (((now / 250 + i * 3) % 4) != 0) continue;
      int sx = 12 + posMod(i * 31 + int(now / 1000) * 5, display::W - 24);
      int sy = gfx::STAGE_Y + 8 + (i * 11) % 36;
      gfx::fillRect(sx, sy, 2, 2, E_FOAM);
    }
  }
}

}  // namespace

const char* weatherToast(pet::Weather w) {
  switch (w) {
    case pet::Weather::Mist: return "mist drifts in";
    case pet::Weather::Rain: return "rain begins...";
    case pet::Weather::Storm: return "a storm rolls in";
    case pet::Weather::Snow: return "snowflakes drift";
    default: return "the sky clears";
  }
}

void resetWeatherFx(AppContext& c, pet::Weather current) {
  c.weather.lastShown = current;
  c.weather.init = true;
  c.weather.snowDust = 0;
  c.weather.nextSnowDustMs = 0;
  c.weather.lightningStage = 0;
  c.weather.nextLightningMs = 0;
}

// These timers are only checked with the screen on, maybe weeks late: hence deadlineOver().
constexpr uint32_t kFirstStrikeMinMs = 5000, kFirstStrikeVaryMs = 7000;  // lightning: the first one comes sooner
constexpr uint32_t kStrikeMinMs = 10000, kStrikeVaryMs = 8000;
constexpr uint32_t kSnowDustMs = 8000, kSnowAfterPuffMs = 15000;  // snow settling on the pet

void triggerSnowPuff(AppContext& c, uint32_t now) {
  c.weather.snowDust = 0;
  c.weather.snowPuffFrames = 8;
  uint32_t next = now + kSnowAfterPuffMs;
  c.weather.nextSnowDustMs = next ? next : 1u;
  if (c.pet->shakeOffSnow()) {
    showToast(c, "fluffy snow puff!", now);
    app::markDirty();
  }
}

void weatherStep(AppContext& c, uint32_t now) {
  pet::Weather w = c.pet->weather();
  if (!c.weather.init) {
    c.weather.lastShown = w;
    c.weather.init = true;
  } else if (w != c.weather.lastShown) {
    resetWeatherFx(c, w);
    if (c.screenOn && c.scene == Scene::Home && c.pet->s.stage != pet::Stage::Dewstone) {
      showToast(c, weatherToast(w), now);
    }
  }
  bool onStage = (c.scene == Scene::Home || c.scene == Scene::Carousel || c.scene == Scene::Pantry ||
                  c.scene == Scene::Brush || c.scene == Scene::WakeAsk || c.scene == Scene::SendOff);
  if (w == pet::Weather::Storm && onStage) {
    if (c.weather.lightningStage > 0) {
      --c.weather.lightningStage;
    } else if (c.weather.nextLightningMs == 0) {
      uint32_t next = now + kFirstStrikeMinMs + esp_random() % kFirstStrikeVaryMs;
      c.weather.nextLightningMs = next ? next : 1u;
    } else if (pet::deadlineOver(now, c.weather.nextLightningMs, kStrikeMinMs + kStrikeVaryMs)) {
      c.weather.lightningStage = 2;
      uint32_t next = now + kStrikeMinMs + esp_random() % kStrikeVaryMs;
      c.weather.nextLightningMs = next ? next : 1u;
      if (c.screenOn && !c.pet->inQuietHours(nowEpoch()) && hal::moodLight().get() == hal::MoodPattern::Off) {
        hal::moodLight().set(hal::MoodPattern::StormPulse);
      }
    }
  } else {
    c.weather.lightningStage = 0;
    c.weather.nextLightningMs = 0;
  }
  bool canSnow = (w == pet::Weather::Snow && !c.pet->s.dormant && c.pet->s.sleep == pet::Sleep::Awake &&
                  c.pet->s.stage != pet::Stage::Dewstone);
  if (!canSnow) {
    c.weather.snowDust = 0;
    c.weather.nextSnowDustMs = 0;
  } else if (c.scene == Scene::Home && c.anim == Anim::None && c.rollX == 0) {
    if (c.weather.nextSnowDustMs == 0) {
      uint32_t next = now + kSnowDustMs;
      c.weather.nextSnowDustMs = next ? next : 1u;
    } else if (c.weather.snowDust < 3 && pet::deadlineOver(now, c.weather.nextSnowDustMs, kSnowAfterPuffMs)) {
      ++c.weather.snowDust;
      uint32_t next = now + kSnowDustMs;
      c.weather.nextSnowDustMs = next ? next : 1u;
    }
  }
  if (c.weather.snowPuffFrames > 0) --c.weather.snowPuffFrames;
}

void drawWeatherBack(uint32_t now, pet::Season season, pet::Weather weather, bool night) {
  constexpr int kStageH = gfx::STAGE_LH * 2;
  gfx::setClip(0, gfx::STAGE_Y, display::W, kStageH);
  switch (weather) {
    case pet::Weather::Clear:
      drawClearSeasonBack(now, season, night, kStageH);
      break;
    case pet::Weather::Mist: {  // 5 soft drifting horizontal river-mist ribbons
      for (int i = 0; i < 5; ++i) {
        int baseX = posMod(int(now / 180) * (i % 2 ? 1 : -1) + i * 37, display::W + 44) - 22;
        int sy = gfx::STAGE_Y + 34 + i * 5;
        uint8_t col = (i % 2) ? E_WATER_LIGHT : E_FOAM;
        for (int k = 0; k < 36; k += 4) gfx::fillRect(baseX + k, sy, 3, 1, col);
        for (int k = 2; k < 30; k += 6) gfx::fillRect(baseX + k, sy + 1, 2, 1, E_WATER_LIGHT);
      }
      break;
    }
    case pet::Weather::Rain: {  // 12 slanted back-layer drops
      int t = int(now / 55);
      for (int i = 0; i < 12; ++i) {
        int sx = posMod(i * 17 - (t + i * 5), display::W);
        int sy = gfx::STAGE_Y + posMod(i * 19 + t * 4, kStageH);
        drawRainStreak(sx, sy, 4, 1, E_WATER_LIGHT);
      }
      break;
    }
    case pet::Weather::Storm: {  // 18 steeper storm streaks
      int t = int(now / 45);
      for (int i = 0; i < 18; ++i) {
        int sx = posMod(i * 13 - (t * 2 + i * 7), display::W);
        int sy = gfx::STAGE_Y + posMod(i * 17 + t * 6, kStageH);
        drawRainStreak(sx, sy, 6, 2, E_WATER_LIGHT);
      }
      break;
    }
    case pet::Weather::Snow: {  // 12 slow drifting snowflakes
      int t = int(now / 170);
      static const int8_t kSway[8] = {0, 1, 2, 1, 0, -1, -2, -1};
      for (int i = 0; i < 12; ++i) {
        int sx = posMod(i * 15 + 7 + kSway[(t + i) & 7] * 2, display::W);
        int sy = gfx::STAGE_Y + posMod(i * 13 + t * 2, kStageH);
        gfx::fillRect(sx, sy, 2, 2, E_FOAM);
      }
      break;
    }
  }
  gfx::resetClip();
}

void drawWeatherFront(const AppContext& c, uint32_t now, pet::Weather weather, int bx, int by, bool petPresent) {
  constexpr int kStageH = gfx::STAGE_LH * 2;
  gfx::setClip(0, gfx::STAGE_Y, display::W, kStageH);
  if (weather == pet::Weather::Rain || weather == pet::Weather::Storm) {
    bool storm = (weather == pet::Weather::Storm);
    int nDrops = storm ? 4 : 3;
    int t = int(now / (storm ? 45 : 55));
    for (int i = 0; i < nDrops; ++i) {
      // Constrain foreground streaks to side lanes so crack-eyes & burrs stay unobstructed
      int lane = (i % 2 == 0) ? (4 + ((i * 19 + 40 - (t % 40)) % 38)) : (118 + ((i * 17 + 40 - (t % 40)) % 38));
      int sy = gfx::STAGE_Y + ((i * 29 + t * (storm ? 6 : 4)) % kStageH);
      drawRainStreak(lane, sy, storm ? 6 : 4, storm ? 2 : 1, E_FOAM);
    }
    int nSplash = storm ? 5 : 3;
    int st = int(now / 125);
    static const uint8_t kSpX[5] = {10, 68, 22, 58, 40};
    static const uint8_t kSpY[5] = {34, 36, 44, 43, 45};
    for (int i = 0; i < nSplash; ++i) {
      int ph = (st + i * 3) % 6;
      int sx = kSpX[i] * 2, sy = stagePy(kSpY[i]);
      if (ph == 0) gfx::fillRect(sx, sy - 1, 2, 2, E_FOAM);
      else if (ph == 1) gfx::fillRect(sx - 2, sy, 6, 1, E_WATER_LIGHT);
    }
  } else if (weather == pet::Weather::Snow) {
    int t = int(now / 170);
    for (int i = 0; i < 3; ++i) {
      int lane = (i % 2 == 0) ? (6 + (i * 13) % 34) : (120 + (i * 11) % 34);
      int sy = gfx::STAGE_Y + ((i * 31 + t * 2) % kStageH);
      gfx::fillRect(lane, sy, 2, 2, i == 0 ? C_WHITE : E_FOAM);
    }
    // Subtle 1-logical-px frost specks perched on the foreground moss mounds
    static const uint8_t kMossSnow[6][2] = {{4, 41}, {8, 43}, {12, 42}, {69, 43}, {73, 42}, {76, 45}};
    for (auto& p : kMossSnow) gfx::fillRect(p[0] * 2, stagePy(p[1]), 2, 2, E_FOAM);
    // Light 1-logical-px frost specks hugging Pebblit's back contour (never floating above head)
    if (petPresent && c.weather.snowDust > 0 && c.anim == Anim::None) {
      int yOff = (c.pet->s.stage == pet::Stage::Skimmer) ? 4 : (c.pet->s.stage == pet::Stage::Elder) ? 2
               : (c.pet->s.stage == pet::Stage::Teen) ? 1 : 0;
      static const int8_t kBackSnow[3][2] = {{11, 7}, {20, 6}, {28, 8}};
      for (int i = 0; i < c.weather.snowDust && i < 3; ++i)
        gfx::fillRect((bx + kBackSnow[i][0]) * 2, stagePy(by + kBackSnow[i][1] + yOff), 2, 2, C_WHITE);
    }
  }
  if (c.weather.snowPuffFrames > 0) {
    int step = 8 - c.weather.snowPuffFrames;
    static const int8_t kDx[8] = {-3, -2, -1, 0, 1, 2, 3, 0};
    static const int8_t kDy[8] = {-1, -2, -3, -3, -3, -2, -1, -2};
    for (int i = 0; i < 8; ++i) {
      int sx = (bx + 20) * 2 + kDx[i] * (3 + step * 2);
      int sy = stagePy(by + 7) + kDy[i] * (2 + step);
      gfx::fillRect(sx, sy, 2, 2, (i % 2) ? C_WHITE : E_FOAM);
    }
  }
  gfx::resetClip();
}

}  // namespace app
