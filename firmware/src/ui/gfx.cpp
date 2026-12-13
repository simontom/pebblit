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

void nightPalette(bool night, uint8_t theme) {
  const uint8_t (*env)[3] = night ? art::kNightEnv : art::kThemeEnv[theme & 3];
  for (int i = 1; i < 16; ++i) {
    const uint8_t* c = env[i];
    display::setLut(16 + i, c[0], c[1], c[2]);
  }
}

void sickTint(bool sick) {
  for (int i = 1; i < 16; ++i) {
    if (i == 10) continue;  // the seam is animated separately
    const uint8_t* c = art::kPalette[32 + i];
    if (sick) display::setLut(32 + i, c[0] * 78 / 100, c[1] * 88 / 100, c[2] * 72 / 100);
    else display::setLut(32 + i, c[0], c[1], c[2]);
  }
}

void fillRect(int x, int y, int w, int h, uint8_t colour) {
  for (int yy = y < 0 ? 0 : y; yy < y + h && yy < H; ++yy)
    for (int xx = x < 0 ? 0 : x; xx < x + w && xx < W; ++xx) fb[yy * W + xx] = colour;
}

void frameRect(int x, int y, int w, int h, uint8_t colour) {
  fillRect(x, y, w, 1, colour);
  fillRect(x, y + h - 1, w, 1, colour);
  fillRect(x, y, 1, h, colour);
  fillRect(x + w - 1, y, 1, h, colour);
}

}  // namespace gfx
