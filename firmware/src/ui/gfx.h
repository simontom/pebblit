// Framebuffer drawing: 2x chunky blitter for 4bpp sprites, rectangles, palette banks.
#pragma once
#include <cstdint>

#include "gen/art.h"
#include "pet.h"

namespace gfx {

// Stage = 80x48 logical (2x) pixels at screen y 12..107 (PLAN.md 3.1).
constexpr int STAGE_Y = 12, STAGE_LW = 80, STAGE_LH = 48;

void loadPalette();                                            // all 3 banks into the LUT
void setColour(uint8_t index, uint8_t r, uint8_t g, uint8_t b);  // LUT animation
// Draw at logical stage coords (2x). Local index 0 is transparent. hflip mirrors.
void blitStage(const art::Sprite& s, int lx, int ly, bool hflip = false);
// Draw at screen coords with integer scale, clipped to the clip rect (default whole screen).
void blit(const art::Sprite& s, int x, int y, int scale = 2, bool hflip = false);
// Every opaque pixel in one colour (silhouettes, dream bubbles).
void blitSolid(const art::Sprite& s, int x, int y, int scale, uint8_t colour);
void setClip(int x, int y, int w, int h);
void resetClip();
void fillRect(int x, int y, int w, int h, uint8_t colour);      // screen pixels
void fillEllipse(int cx, int cy, int rx, int ry, uint8_t colour);
void nightPalette(bool night, uint8_t theme = 0);  // LUT swap of the environment bank (16-31)
void envPalette(bool night, uint8_t theme, pet::Season season, pet::Weather weather, uint8_t flashAmt = 0);
void creatureTint(bool sick, bool elder = false);  // creature bank (33-47): Elder silver + sick tint, seam excluded
// The same colours in another bank, seam included (amber), then `fadePercent` of the way to the colour in slot `fadeTo`.
void creatureBank(uint8_t bank, bool sick, bool elder, int fadePercent, uint8_t fadeTo);
void sickTint(bool sick);        // damp-dark tint of the creature bank (33-47), seam excluded
void frameRect(int x, int y, int w, int h, uint8_t colour);

constexpr uint8_t bankBase(uint8_t bank) { return bank * 16; }

}  // namespace gfx
