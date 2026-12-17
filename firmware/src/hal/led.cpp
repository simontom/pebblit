#include "mood_light.h"

#include <Arduino.h>

#include "board_pins.h"

namespace hal {
namespace {

constexpr uint32_t kMax = (1u << ledc::LED_BITS) - 1;

void writeLevel(uint32_t level1000) {  // 0..1000, squared for a soft perceptual fade
  uint32_t duty = level1000 * level1000 / 1000 * kMax / 1000;
  ledcWrite(pins::LED, pins::LED_ON_LEVEL ? duty : kMax - duty);
}

// Triangle pulse of `widthMs`, 0..1000..0.
uint32_t pulse(uint32_t t, uint32_t widthMs) {
  if (t >= widthMs) return 0;
  uint32_t half = widthMs / 2;
  return t < half ? t * 1000 / half : (widthMs - t) * 1000 / half;
}

class GreenLedMoodLight final : public IMoodLight {
 public:
  void begin() override {
    ledcAttachChannel(pins::LED, ledc::LED_FREQ, ledc::LED_BITS, ledc::CH_LED);
    writeLevel(0);
  }

  void set(MoodPattern p, MoodColor color = {}) override {
    (void)color;
    if (p == pattern_) return;
    pattern_ = p;
    startPending_ = true;
  }

  MoodPattern get() const override { return pattern_; }

  void update(uint32_t nowMs) override {
    if (startPending_) {
      startMs_ = nowMs;
      startPending_ = false;
    }
    uint32_t t = nowMs - startMs_;
    switch (pattern_) {
      case MoodPattern::Off: writeLevel(0); break;
      case MoodPattern::Test: writeLevel(1000); break;
      case MoodPattern::NeedPulse: {
        // Gentle dimmed double-fade every 8 s (~13% peak duty) to call you over without glaring
        uint32_t c = t % 8000;
        uint32_t v = c < 500 ? pulse(c, 500) : (c >= 750 && c < 1250) ? pulse(c - 750, 500) : 0;
        writeLevel(v * 36 / 100);
        break;
      }
      case MoodPattern::SickPulse: {
        // Distinct dimmed triple-fade every 6 s (~25% peak duty)
        uint32_t c = t % 6000;
        uint32_t v = (c < 900 && (c % 300) < 200) ? pulse(c % 300, 200) : 0;
        writeLevel(v * 50 / 100);
        break;
      }
      case MoodPattern::Breathe: {
        // Soft slow breathe (~9% peak duty) while Dormant
        uint32_t c = t % 4000;
        writeLevel(pulse(c, 4000) * 30 / 100);
        break;
      }
      case MoodPattern::Blink:
        writeLevel(t < 120 ? 1000 : 0);
        if (t >= 120) pattern_ = MoodPattern::Off;
        break;
      case MoodPattern::StormPulse:
        writeLevel(pulse(t, 260) * 50 / 100);  // squared in writeLevel() -> ~25% peak duty
        if (t >= 260) pattern_ = MoodPattern::Off;
        break;
    }
  }

 private:
  MoodPattern pattern_ = MoodPattern::Off;
  uint32_t startMs_ = 0;
  bool startPending_ = false;
};

}  // namespace

IMoodLight& moodLight() {
  static GreenLedMoodLight instance;
  return instance;
}

}  // namespace hal
