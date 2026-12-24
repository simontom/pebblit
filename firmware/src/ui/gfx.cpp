#include "gfx.h"

#include "hal/display.h"

namespace gfx {

using display::fb;
using display::H;
using display::W;

void loadPalette() {
  for (int i = 0; i < 48; ++i) display::setLut(i, art::kPalette[i][0], art::kPalette[i][1], art::kPalette[i][2]);
}

void setColour(uint8_t index, uint8_t r, uint8_t g, uint8_t b) { display::setLut(index, r, g, b); }

namespace {
int cx0 = 0, cy0 = 0, cx1 = W, cy1 = H;
}

void setClip(int x, int y, int w, int h) {
  cx0 = x < 0 ? 0 : x;
  cy0 = y < 0 ? 0 : y;
  cx1 = x + w > W ? W : x + w;
  cy1 = y + h > H ? H : y + h;
}
void resetClip() { setClip(0, 0, W, H); }

void blit(const art::Sprite& s, int x0, int y0, int scale, bool hflip) {
  const int stride = (s.w + 1) / 2;
  const uint8_t base = bankBase(s.bank);
  for (int y = 0; y < s.h; ++y) {
    const uint8_t* row = s.px + y * stride;
    for (int x = 0; x < s.w; ++x) {
      int srcX = hflip ? s.w - 1 - x : x;
      uint8_t b = row[srcX >> 1];
      uint8_t c = (srcX & 1) ? (b & 0x0F) : (b >> 4);
      if (!c) continue;
      uint8_t v = base + c;
      for (int dy = 0; dy < scale; ++dy) {
        int sy = y0 + y * scale + dy;
        if (sy < cy0 || sy >= cy1) continue;
        for (int dx = 0; dx < scale; ++dx) {
          int sx = x0 + x * scale + dx;
          if (sx < cx0 || sx >= cx1) continue;
          fb[sy * W + sx] = v;
        }
      }
    }
  }
}

void blitSolid(const art::Sprite& s, int x0, int y0, int scale, uint8_t colour) {
  const int stride = (s.w + 1) / 2;
  for (int y = 0; y < s.h; ++y)
    for (int x = 0; x < s.w; ++x) {
      uint8_t b = s.px[y * stride + (x >> 1)];
      if (!((x & 1) ? (b & 0x0F) : (b >> 4))) continue;
      for (int dy = 0; dy < scale; ++dy)
        for (int dx = 0; dx < scale; ++dx) {
          int sx = x0 + x * scale + dx, sy = y0 + y * scale + dy;
          if (sx >= cx0 && sx < cx1 && sy >= cy0 && sy < cy1) fb[sy * W + sx] = colour;
        }
    }
}

void blitStage(const art::Sprite& s, int lx, int ly, bool hflip) {
  setClip(0, STAGE_Y, W, STAGE_LH * 2);
  blit(s, lx * 2, STAGE_Y + ly * 2, 2, hflip);
  resetClip();
}

void fillEllipse(int cx, int cy, int rx, int ry, uint8_t colour) {
  for (int y = -ry; y <= ry; ++y)
    for (int x = -rx; x <= rx; ++x)
      if (x * x * ry * ry + y * y * rx * rx <= rx * rx * ry * ry) {
        int sx = cx + x, sy = cy + y;
        if (sx >= cx0 && sx < cx1 && sy >= cy0 && sy < cy1) fb[sy * W + sx] = colour;
      }
}

namespace {
uint8_t clampByte(int v) { return v < 0 ? 0 : (v > 255 ? 255 : uint8_t(v)); }
uint8_t blendByte(uint8_t a, uint8_t b, int num, int den) {
  return clampByte(int(a) + (int(b) - int(a)) * num / den);
}

struct Rgb {
  uint8_t r, g, b;
};

struct SlotRole {
  int idx;
  bool sky;
  bool foliage;
  bool water;
  bool foam;
};

SlotRole slotRole(int i) {
  return {i, (i >= 1 && i <= 4) || i == 13 || i == 15, (i >= 5 && i <= 7) || i == 14, i >= 8 && i <= 10, i == 11};
}

// 1. Subtle seasonal tint (~12-20% day, halved at night)
void applySeasonTint(Rgb& c, const SlotRole& role, pet::Season season, int sDiv) {
  switch (season) {
    case pet::Season::Spring:
      if (role.foliage) {
        c.g = clampByte(int(c.g) + int(c.g) * 8 / (100 * sDiv));
        c.b = clampByte(int(c.b) + int(c.b) * 4 / (100 * sDiv));
      } else if (role.sky) {
        c.r = clampByte(int(c.r) + 10 / sDiv);
        c.g = clampByte(int(c.g) + 8 / sDiv);
        c.b = clampByte(int(c.b) + 10 / sDiv);
      }
      break;
    case pet::Season::Summer:
      if (role.sky || role.water) {
        c.r = clampByte(int(c.r) + int(c.r) * 6 / (100 * sDiv));
        c.g = clampByte(int(c.g) + int(c.g) * 4 / (100 * sDiv));
      } else if (role.foliage) {
        c.g = clampByte(int(c.g) + int(c.g) * 4 / (100 * sDiv));
      }
      break;
    case pet::Season::Autumn:
      if (role.foliage) {
        c.r = blendByte(c.r, 180, 22, 100 * sDiv);
        c.g = blendByte(c.g, 120, 22, 100 * sDiv);
        c.b = blendByte(c.b, 62, 22, 100 * sDiv);
      }
      break;
    case pet::Season::Winter:
      if (role.foliage || role.sky) {
        c.r = blendByte(c.r, 150, 20, 100 * sDiv);
        c.g = blendByte(c.g, 175, 20, 100 * sDiv);
        c.b = blendByte(c.b, 205, 20, 100 * sDiv);
      } else if (role.water) {
        c.r = blendByte(c.r, 90, 14, 100 * sDiv);
        c.b = blendByte(c.b, 175, 14, 100 * sDiv);
      }
      break;
  }
}

// 2. Weather mood modifier on top of the active theme + season
void applyWeatherTint(Rgb& c, const SlotRole& role, pet::Weather weather, bool night) {
  switch (weather) {
    case pet::Weather::Clear: break;
    case pet::Weather::Mist:
      if (role.sky || role.foliage) {
        int amt = role.sky ? 24 : 18;
        uint8_t mr = night ? 105 : 178, mg = night ? 120 : 192, mb = night ? 148 : 206;
        c.r = blendByte(c.r, mr, amt, 100);
        c.g = blendByte(c.g, mg, amt, 100);
        c.b = blendByte(c.b, mb, amt, 100);
      }
      break;
    case pet::Weather::Rain:
      if (role.sky) {
        c.r = blendByte(uint8_t(int(c.r) * 78 / 100), 80, 25, 100);
        c.g = blendByte(uint8_t(int(c.g) * 78 / 100), 92, 25, 100);
        c.b = blendByte(uint8_t(int(c.b) * 82 / 100), 118, 25, 100);
      } else if (role.water) {
        c.r = uint8_t(int(c.r) * 85 / 100);
        c.g = uint8_t(int(c.g) * 88 / 100);
        c.b = uint8_t(int(c.b) * 92 / 100);
      } else if (role.foliage) {
        c.r = uint8_t(int(c.r) * 90 / 100);
        c.g = uint8_t(int(c.g) * 95 / 100);
      }
      break;
    case pet::Weather::Storm:
      if (role.sky) {
        c.r = blendByte(uint8_t(int(c.r) * 58 / 100), 48, 40, 100);
        c.g = blendByte(uint8_t(int(c.g) * 58 / 100), 56, 40, 100);
        c.b = blendByte(uint8_t(int(c.b) * 64 / 100), 78, 40, 100);
      } else if (role.water) {
        c.r = uint8_t(int(c.r) * 72 / 100);
        c.g = uint8_t(int(c.g) * 76 / 100);
        c.b = uint8_t(int(c.b) * 84 / 100);
      } else if (role.foliage) {
        c.r = uint8_t(int(c.r) * 76 / 100);
        c.g = uint8_t(int(c.g) * 82 / 100);
        c.b = uint8_t(int(c.b) * 88 / 100);
      } else if (role.foam) {
        c.r = uint8_t(int(c.r) * 92 / 100);
        c.g = uint8_t(int(c.g) * 94 / 100);
      }
      break;
    case pet::Weather::Snow:
      if (role.idx >= 1 && role.idx <= 3) {
        c.r = blendByte(c.r, 190, 12, 100);
        c.g = blendByte(c.g, 205, 12, 100);
        c.b = blendByte(c.b, 225, 12, 100);
      } else if (role.idx == 7) {  // moss highlight frost
        c.r = blendByte(c.r, 226, 28, 100);
        c.g = blendByte(c.g, 238, 28, 100);
        c.b = blendByte(c.b, 250, 28, 100);
      }
      break;
  }
}
}  // namespace

void nightPalette(bool night, uint8_t theme) {
  const uint8_t (*env)[3] = night ? art::kNightEnv : art::kThemeEnv[theme & 3];
  for (int i = 1; i < 16; ++i) {
    const uint8_t* c = env[i];
    display::setLut(16 + i, c[0], c[1], c[2]);
  }
}

void envPalette(bool night, uint8_t theme, pet::Season season, pet::Weather weather, uint8_t flashAmt) {
  const uint8_t (*env)[3] = night ? art::kNightEnv : art::kThemeEnv[theme & 3];
  const int sDiv = night ? 2 : 1;  // halve seasonal tint at night so moonlit mood stays serene
  for (int i = 1; i < 16; ++i) {
    Rgb c{env[i][0], env[i][1], env[i][2]};
    SlotRole role = slotRole(i);
    applySeasonTint(c, role, season, sDiv);
    applyWeatherTint(c, role, weather, night);
    // 3. Soft upper-sky + water-light lightning lift (never a harsh strobe)
    if (flashAmt > 0 && (role.sky || i == 10)) {
      c.r = blendByte(c.r, 220, flashAmt, 255);
      c.g = blendByte(c.g, 232, flashAmt, 255);
      c.b = blendByte(c.b, 255, flashAmt, 255);
    }
    display::setLut(16 + i, c.r, c.g, c.b);
  }
  // Extra seasonal particle LUT entries (48 = spring petal pink, 49 = autumn leaf rust)
  if (night) {
    display::setLut(48, 150, 116, 148);
    display::setLut(49, 120, 62, 54);
  } else {
    display::setLut(48, 255, 196, 214);
    display::setLut(49, 216, 108, 72);
  }
}

namespace {
constexpr int kSeamSlot = 10;  // animated separately: neither silver nor sick

Rgb creatureColour(int slot, bool sick, bool elder) {
  static constexpr uint8_t kElderSilver[6][3] = {
      {172, 182, 206},  // 3: shadow
      {212, 222, 240},  // 4: mid
      {238, 244, 255},  // 5: light
      {250, 253, 255},  // 6: sheen
      {192, 202, 222},  // 7: strata
      {255, 255, 255},  // 8: wet glint
  };
  const uint8_t* c = (elder && slot >= 3 && slot <= 8) ? kElderSilver[slot - 3] : art::kPalette[32 + slot];
  if (!sick || slot == kSeamSlot) return {c[0], c[1], c[2]};
  return {uint8_t(int(c[0]) * 78 / 100), uint8_t(int(c[1]) * 88 / 100), uint8_t(int(c[2]) * 72 / 100)};
}
}  // namespace

void creatureTint(bool sick, bool elder) {
  for (int i = 1; i < 16; ++i) {
    if (i == kSeamSlot) continue;
    const Rgb c = creatureColour(i, sick, elder);
    display::setLut(32 + i, c.r, c.g, c.b);
  }
}

void creatureBank(uint8_t bank, bool sick, bool elder, int fadePercent, uint8_t fadeTo) {
  Rgb to{};
  display::lutRgb(fadeTo, to.r, to.g, to.b);
  for (int i = 1; i < 16; ++i) {
    const Rgb c = creatureColour(i, sick, elder);
    display::setLut(bankBase(bank) + i, blendByte(c.r, to.r, fadePercent, 100), blendByte(c.g, to.g, fadePercent, 100),
                    blendByte(c.b, to.b, fadePercent, 100));
  }
}

void sickTint(bool sick) { creatureTint(sick, false); }

void fillRect(int x, int y, int w, int h, uint8_t colour) {
  int x0 = x < cx0 ? cx0 : x, y0 = y < cy0 ? cy0 : y;
  int x1 = x + w > cx1 ? cx1 : x + w, y1 = y + h > cy1 ? cy1 : y + h;
  for (int yy = y0; yy < y1; ++yy)
    for (int xx = x0; xx < x1; ++xx) fb[yy * W + xx] = colour;
}

void frameRect(int x, int y, int w, int h, uint8_t colour) {
  fillRect(x, y, w, 1, colour);
  fillRect(x, y + h - 1, w, 1, colour);
  fillRect(x, y, 1, h, colour);
  fillRect(x + w - 1, y, 1, h, colour);
}

}  // namespace gfx
