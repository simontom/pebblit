// Framebuffer drawing: 2x chunky blitter for 4bpp sprites, rectangles, palette banks.
#pragma once
#include <cstdint>

#include "gen/m0_art.h"

namespace gfx {

// Stage = 80x48 logical (2x) pixels at screen y 12..107 (PLAN.md 3.1).
constexpr int STAGE_Y = 12, STAGE_LW = 80, STAGE_LH = 48;

void loadPalette();                                            // all 3 banks into the LUT
void setColour(uint8_t index, uint8_t r, uint8_t g, uint8_t b);  // LUT animation
// Draw at logical stage coords (2x). Local index 0 is transparent. hflip mirrors.
void blitStage(const art::Sprite& s, int lx, int ly, bool hflip = false);
void fillRect(int x, int y, int w, int h, uint8_t colour);      // screen pixels
void frameRect(int x, int y, int w, int h, uint8_t colour);

constexpr uint8_t bankBase(uint8_t bank) { return bank * 16; }

}  // namespace gfx
