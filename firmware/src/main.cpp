// Pebblit - M0 "It breathes": Pebbling on the riverbank, breathing and blinking at ~8 fps.
// Buttons (M0 only): LEFT = blink, MIDDLE = happy hop, RIGHT = turn around.
// Hold LEFT at boot = palette screen (48 swatches) for the photo check.
#include <Arduino.h>
#include <esp32-hal-periman.h>
#include <esp_system.h>

#include "board_pins.h"
#include "gen/m0_art.h"
#include "hal/backlight.h"
#include "hal/buttons.h"
#include "hal/display.h"
#include "pcg32.h"
#include "ui/gfx.h"

namespace {

constexpr uint32_t kFrameMs = 125;  // ~8 fps idle (PLAN.md 3.5)
constexpr uint8_t SEAM = 32 + 10;   // creature bank, seam amber: animated through the LUT

// UI bank colours
constexpr uint8_t C_BLACK = 0, C_TEXT = 1, C_CELL = 2, C_CELL_HELD = 3, C_DIM = 6, C_STRIP = 7, C_BORDER = 8;

pet::Pcg32 rng(esp_random(), 0x9e3779b97f4a7c15ULL);
bool facingLeft = false;

struct Anim {
  uint32_t frame = 0;
  uint32_t nextBlinkMs = 3000;
  uint32_t blinkUntilMs = 0;
  bool doubleBlink = false;
  int hopFrame = -1;  // -1 = not hopping
} anim;

const char* resetReasonName(esp_reset_reason_t r) {
  switch (r) {
    case ESP_RST_POWERON: return "power-on";
    case ESP_RST_EXT: return "external";
    case ESP_RST_SW: return "software";
    case ESP_RST_PANIC: return "panic";
    case ESP_RST_INT_WDT: return "int-wdt";
    case ESP_RST_TASK_WDT: return "task-wdt";
    case ESP_RST_WDT: return "other-wdt";
    case ESP_RST_DEEPSLEEP: return "deep-sleep";
    case ESP_RST_BROWNOUT: return "brownout";
    default: return "other";
  }
}

void logLedc(const char* what, int pin) {
  auto* h = static_cast<ledc_channel_handle_t*>(perimanGetPinBus(pin, ESP32_BUS_TYPE_LEDC));
  if (!h) {
    Serial.printf("  %-9s pin %2d: not attached\n", what, pin);
    return;
  }
  Serial.printf("  %-9s pin %2d: channel %2u timer %u  %lu Hz  %u bits\n", what, pin, h->channel, h->timer_num,
                (unsigned long)h->freq_hz, h->channel_resolution);
}

void logHeap(const char* when) {
  Serial.printf("heap %s: free %lu, largest block %lu, min ever %lu\n", when, (unsigned long)ESP.getFreeHeap(),
                (unsigned long)heap_caps_get_largest_free_block(MALLOC_CAP_8BIT), (unsigned long)ESP.getMinFreeHeap());
}

// ---------------------------------------------------------------- screens
void drawStatusStrip() {
  gfx::fillRect(0, 0, display::W, 12, C_STRIP);
  display::text(3, 2, "--:--", C_DIM);
  display::text(display::W - 3, 2, "Pebblit", C_DIM, 2);
}

void drawSoftKeys() {
  static const char* kLabels[3] = {"blink", "hop!", "turn"};
  static const int kX[3] = {0, 53, 107}, kW[3] = {53, 54, 53};
  gfx::fillRect(0, 108, display::W, 20, C_BLACK);
  for (int i = 0; i < 3; ++i) {
    bool held = buttons::held(static_cast<buttons::Id>(i));
    gfx::fillRect(kX[i] + 2, 110, kW[i] - 4, 16, held ? C_CELL_HELD : C_CELL);
    gfx::frameRect(kX[i] + 2, 110, kW[i] - 4, 16, C_BORDER);
    display::text(kX[i] + kW[i] / 2, 114, kLabels[i], C_TEXT, 1);
  }
}

void animateSeam(uint32_t nowMs) {
  // Glow-seam "breathes" with the pet: amber, 70-100 % brightness, 4 s period.
  uint32_t t = nowMs % 4000;
  uint32_t tri = t < 2000 ? t : 4000 - t;            // 0..2000
  uint32_t k = 700 + tri * 300 / 2000;               // 700..1000
  gfx::setColour(SEAM, 255 * k / 1000, 184 * k / 1000, 92 * k / 1000);
}

void drawHome(uint32_t nowMs) {
  const uint32_t f = anim.frame;
  // Breathing: 3.2 s cycle = rest for ~1.4 s, puffed for ~1.4 s (squash-and-stretch of the fuzz).
  bool puff = (nowMs % 3200) >= 1600;

  // Random blink every 2.5-6.5 s; one in four is a double blink.
  if (nowMs >= anim.nextBlinkMs) {
    anim.blinkUntilMs = nowMs + 140;
    if (anim.doubleBlink) {
      anim.doubleBlink = false;
      anim.nextBlinkMs = nowMs + 2500 + rng.below(4000);
    } else if (rng.below(4) == 0) {
      anim.doubleBlink = true;
      anim.nextBlinkMs = nowMs + 300;
    } else {
      anim.nextBlinkMs = nowMs + 2500 + rng.below(4000);
    }
  }
  bool blink = nowMs < anim.blinkUntilMs;

  // Happy hop: crouch (puff) -> up 2 -> up 4 -> up 2 -> land squashed (puff).
  static const int8_t kHopY[] = {0, -2, -4, -4, -2, 0, 0};
  static const bool kHopPuff[] = {true, false, false, false, false, true, true};
  int dy = 0;
  if (anim.hopFrame >= 0) {
    dy = kHopY[anim.hopFrame];
    puff = kHopPuff[anim.hopFrame];
    if (++anim.hopFrame >= (int)sizeof(kHopY)) anim.hopFrame = -1;
  }

  const art::Sprite& body = puff ? (blink ? art::pebbling_puff_blink : art::pebbling_puff)
                                 : (blink ? art::pebbling_rest_blink : art::pebbling_rest);
  gfx::blitStage(art::riverbank, 0, 0);
  gfx::blitStage(body, (gfx::STAGE_LW - body.w) / 2, 40 - 24 + dy, facingLeft);
  gfx::blitStage((f / 4) % 2 ? art::waterline1 : art::waterline0, (gfx::STAGE_LW - 48) / 2, 38);
  drawStatusStrip();
  drawSoftKeys();
  animateSeam(nowMs);
}

void paletteScreen() {
  memset(display::fb, 0, sizeof(display::fb));
  // 3 banks x 16, each swatch 10x30 with a 1 px gap, labelled by bank.
  for (int b = 0; b < 3; ++b)
    for (int i = 0; i < 16; ++i) gfx::fillRect(i * 10, 14 + b * 38, 9, 30, b * 16 + i);
  display::text(2, 2, "palette  (M = continue)", C_TEXT);
  display::text(2, 46, "UI", C_TEXT);
  display::text(2, 84, "env", C_TEXT);
  display::text(2, 122 - 8, "creature", C_TEXT);
  display::push();
}

uint32_t benchPush() {
  uint32_t a = display::push();
  setCpuFrequencyMhz(240);
  uint32_t b = display::push();
  setCpuFrequencyMhz(80);
  Serial.printf("full push: %lu us @80 MHz, %lu us @240 MHz (SPI 26.67 MHz)\n", (unsigned long)a, (unsigned long)b);
  return a;
}

}  // namespace

void setup() {
  pinMode(pins::SPEAKER, INPUT_PULLDOWN);  // amp input must not float until the audio driver exists
  buttons::begin();
  Serial.begin(115200);
  delay(50);
  Serial.printf("\n\nPebblit M0 \"It breathes\"\n");
  Serial.printf("reset reason: %s, cpu %lu MHz\n", resetReasonName(esp_reset_reason()),
                (unsigned long)getCpuFrequencyMhz());

  backlight::begin(0);  // dark until the first frame is in the panel
  ledcAttachChannel(pins::LED, ledc::LED_FREQ, ledc::LED_BITS, ledc::CH_LED);
  ledcWrite(pins::LED, pins::LED_ON_LEVEL ? 0 : (1 << ledc::LED_BITS) - 1);  // content = LED off
  Serial.println("LEDC timer map:");
  logLedc("backlight", pins::TFT_BL);
  logLedc("led", pins::LED);

  bool ok = display::begin();
  Serial.printf("display: %s\n", ok ? "ok" : "FAIL");
  gfx::loadPalette();
  logHeap("after display");

  if (digitalRead(pins::BTN_LEFT) == LOW) {
    paletteScreen();
    Serial.println("palette screen: press MIDDLE to continue");
    while (digitalRead(pins::BTN_MID) == HIGH) delay(10);
    while (digitalRead(pins::BTN_MID) == LOW) delay(10);
  }

  drawHome(millis());
  benchPush();
  backlight::set(100);
}

void loop() {
  static uint32_t nextPollMs = 0, nextFrameMs = 0, nextLogMs = 5000;
  static uint32_t frames = 0, pushes = 0, pushUsSum = 0, pushUsMax = 0;
  uint32_t now = millis();

  if ((int32_t)(now - nextPollMs) >= 0) {
    nextPollMs = now + 5;
    buttons::poll(now);
    if (buttons::pressedEdge(buttons::LEFT)) anim.blinkUntilMs = now + 400;  // a slow, deliberate wink
    if (buttons::pressedEdge(buttons::RIGHT)) facingLeft = !facingLeft;
    if (buttons::pressedEdge(buttons::MID) && anim.hopFrame < 0) anim.hopFrame = 0;
    for (int i = 0; i < buttons::COUNT; ++i)
      if (buttons::releasedEdge(static_cast<buttons::Id>(i)))
        Serial.printf("button %c released, raw level changes %u (2 = clean)\n", "LMR"[i],
                      buttons::lastBounce(static_cast<buttons::Id>(i)));
  }

  if ((int32_t)(now - nextFrameMs) >= 0) {
    nextFrameMs += kFrameMs;
    if ((int32_t)(now - nextFrameMs) > 0) nextFrameMs = now + kFrameMs;  // never try to catch up
    ++anim.frame;
    drawHome(now);
    uint32_t us = display::push();
    ++frames;
    ++pushes;
    pushUsSum += us;
    if (us > pushUsMax) pushUsMax = us;
  }

  if ((int32_t)(now - nextLogMs) >= 0) {
    Serial.printf("fps %.1f, push avg %lu us max %lu us, ", frames / 5.0f,
                  (unsigned long)(pushes ? pushUsSum / pushes : 0), (unsigned long)pushUsMax);
    logHeap("now");
    nextLogMs = now + 5000;
    frames = pushes = pushUsSum = pushUsMax = 0;
  }
  delay(1);
}
