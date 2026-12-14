#include "led.h"

#include <Arduino.h>

#include "board_pins.h"

namespace led {
namespace {
Pattern g_pattern = Pattern::Off;
uint32_t g_startMs = 0;
constexpr uint32_t kMax = (1u << ledc::LED_BITS) - 1;

void write(uint32_t level1000) {  // 0..1000, squared for a soft perceptual fade
  uint32_t duty = level1000 * level1000 / 1000 * kMax / 1000;
  ledcWrite(pins::LED, pins::LED_ON_LEVEL ? duty : kMax - duty);
}

// Triangle pulse of `widthMs`, 0..1000..0.
uint32_t pulse(uint32_t t, uint32_t widthMs) {
  if (t >= widthMs) return 0;
  uint32_t half = widthMs / 2;
  return t < half ? t * 1000 / half : (widthMs - t) * 1000 / half;
}
}  // namespace

void begin() {
  ledcAttachChannel(pins::LED, ledc::LED_FREQ, ledc::LED_BITS, ledc::CH_LED);
  write(0);
}

void set(Pattern p) {
  if (p == g_pattern) return;
  g_pattern = p;
  g_startMs = millis();
}

Pattern get() { return g_pattern; }

void update(uint32_t now) {
  uint32_t t = now - g_startMs;
  switch (g_pattern) {
    case Pattern::Off: write(0); break;
    case Pattern::Test: write(1000); break;
    case Pattern::NeedPulse: {
      // Gentle dimmed double-fade every 8 s (~13% peak duty) to call you over without glaring
      uint32_t c = t % 8000;
      uint32_t v = c < 500 ? pulse(c, 500) : (c >= 750 && c < 1250) ? pulse(c - 750, 500) : 0;
      write(v * 36 / 100);
      break;
    }
    case Pattern::SickPulse: {
      // Distinct dimmed triple-fade every 6 s (~25% peak duty)
      uint32_t c = t % 6000;
      uint32_t v = (c < 900 && (c % 300) < 200) ? pulse(c % 300, 200) : 0;
      write(v * 50 / 100);
      break;
    }
    case Pattern::Breathe: {
      // Soft slow breathe (~9% peak duty) while Dormant
      uint32_t c = t % 4000;
      write(pulse(c, 4000) * 30 / 100);
      break;
    }
    case Pattern::Blink:
      write(t < 120 ? 1000 : 0);
      if (t >= 120) g_pattern = Pattern::Off;
      break;
    case Pattern::StormPulse:
      write(pulse(t, 260) * 50 / 100);  // squared in write() -> ~25% peak duty
      if (t >= 260) g_pattern = Pattern::Off;
      break;
  }
}

}  // namespace led
