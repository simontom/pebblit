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

void blitStage(const art::Sprite& s, int lx, int ly, bool hflip) {
  const int stride = (s.w + 1) / 2;
  const uint8_t base = bankBase(s.bank);
  for (int y = 0; y < s.h; ++y) {
    int sy = STAGE_Y + (ly + y) * 2;
    if (sy < STAGE_Y || sy + 1 >= STAGE_Y + STAGE_LH * 2) continue;  // clip to the stage
    const uint8_t* row = s.px + y * stride;
    for (int x = 0; x < s.w; ++x) {
      int srcX = hflip ? s.w - 1 - x : x;
      uint8_t b = row[srcX >> 1];
      uint8_t c = (srcX & 1) ? (b & 0x0F) : (b >> 4);
      if (!c) continue;
      int sx = (lx + x) * 2;
      if (sx < 0 || sx + 1 >= W) continue;
      uint8_t v = base + c;
      uint8_t* p = &fb[sy * W + sx];
      p[0] = p[1] = p[W] = p[W + 1] = v;
    }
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
