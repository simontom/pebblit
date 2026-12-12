// Backlight on LEDC ch0 (20 kHz, 10 bit), level in percent with a perceptual curve.
// On the TTGO TS v1.4 the backlight is wired always-on (pins::TFT_BL = -1): every call is a no-op.
#pragma once
#include <cstdint>

namespace backlight {
void begin(uint8_t percent);
void set(uint8_t percent);
uint8_t get();
}  // namespace backlight
