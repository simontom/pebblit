// Display backend (PLAN.md 4.6): our own 8bpp framebuffer, converted through a 256-entry
// RGB565 LUT into two 160x8 line buffers and pushed by DMA. Only src/hal/display* knows
// which library drives the panel (LovyanGFX 1.3.1, check 0).
#pragma once
#include <cstdint>

namespace display {

constexpr int W = 160, H = 128;   // landscape
constexpr int STRIP_H = 8;

extern uint8_t fb[W * H];         // palette indices

bool begin();                                   // init panel, clear the whole controller RAM
void setLut(uint8_t index, uint8_t r, uint8_t g, uint8_t b);
void lutRgb(uint8_t index, uint8_t& r, uint8_t& g, uint8_t& b);  // for screenshots
uint32_t push();                                // full frame; returns microseconds
void setRgbOrder(bool bgr);
void setInvert(bool invert);
bool rgbOrder();
bool inverted();
uint32_t spiHz();
void sleep(bool on);          // "off" = whole panel RAM black (no SLPIN: a sleeping TN panel shows white)
void setFlipped(bool flip);   // 180 degree turn (diagnostics)
bool flipped();

// Text into the framebuffer (built-in 6x8 font), colour = palette index.
// align: 0 left, 1 centre on x, 2 right edge at x. Returns the width in pixels.
int text(int x, int y, const char* s, uint8_t colour, int align = 0);
int textWidth(const char* s);

// Direct text overlay drawn on the panel (debug screens only; not part of the frame path).
void debugText(int x, int y, const char* s, uint16_t fg565, uint16_t bg565);

}  // namespace display
