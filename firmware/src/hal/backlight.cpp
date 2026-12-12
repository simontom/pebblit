#include "backlight.h"

#include <Arduino.h>

#include "board_pins.h"

namespace backlight {
namespace {
uint8_t g_level = 0;
}

void begin(uint8_t percent) {
  if (pins::TFT_BL < 0) {  // always-on backlight: nothing to drive
    g_level = 100;
    return;
  }
  ledcAttachChannel(pins::TFT_BL, ledc::BL_FREQ, ledc::BL_BITS, ledc::CH_BACKLIGHT);
  set(percent);
}

void set(uint8_t percent) {
  if (pins::TFT_BL < 0) return;
  if (percent > 100) percent = 100;
  g_level = percent;
  const uint32_t maxDuty = (1u << ledc::BL_BITS) - 1;
  uint32_t duty = (uint32_t)percent * percent * maxDuty / 10000;  // square curve: finer steps when dim
  if (percent && !duty) duty = 1;
  ledcWrite(pins::TFT_BL, pins::TFT_BL_ON_LEVEL ? duty : maxDuty - duty);
}

uint8_t get() { return g_level; }

}  // namespace backlight
