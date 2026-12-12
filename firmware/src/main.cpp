// Pebblit - M0a "Foundation": boot, pin hygiene, LEDC timer map, display gate (check 0).
// Screen: mirror-symmetric colour bars + edge frames. LEFT = toggle RGB/BGR, RIGHT = toggle invert,
// MIDDLE = turn the picture 180 degrees and time a full push at 80 and 240 MHz.
#include <Arduino.h>
#include <esp32-hal-periman.h>
#include <esp_system.h>

#include "board_pins.h"
#include "hal/display.h"

namespace {

struct Swatch {
  const char* name;
  uint8_t r, g, b;
};
// Index 0..15 = palette bank 0 for this test.
const Swatch kSwatches[16] = {
    {"blk", 0, 0, 0},       {"wht", 255, 255, 255}, {"RED", 255, 0, 0},     {"GRN", 0, 255, 0},
    {"BLU", 0, 0, 255},     {"yel", 255, 255, 0},   {"cyn", 0, 255, 255},   {"mag", 255, 0, 255},
    {"gry", 128, 128, 128}, {"org", 255, 128, 0},   {"pnk", 255, 160, 200}, {"pur", 128, 0, 192},
    {"brn", 120, 70, 20},   {"dgn", 0, 100, 0},     {"nvy", 0, 0, 110},     {"lgy", 200, 200, 200},
};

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
    case ESP_RST_SDIO: return "sdio";
    default: return "other";
  }
}

void logLedc(const char* what, int pin) {
  auto* h = static_cast<ledc_channel_handle_t*>(perimanGetPinBus(pin, ESP32_BUS_TYPE_LEDC));
  if (!h) {
    Serial.printf("  %-9s pin %2d: NOT attached\n", what, pin);
    return;
  }
  Serial.printf("  %-9s pin %2d: channel %2u group %u timer %u  %lu Hz  %u bits\n", what, pin, h->channel,
                h->channel / 8, h->timer_num, (unsigned long)h->freq_hz, h->channel_resolution);
}

void drawTestFrame() {
  using namespace display;
  memset(fb, 0, sizeof(fb));
  auto hline = [](int y, uint8_t c) { for (int x = 0; x < W; ++x) fb[y * W + x] = c; };
  auto vline = [](int x, uint8_t c) { for (int y = 0; y < H; ++y) fb[y * W + x] = c; };
  // Mirror-symmetric pattern: row y and row H-1-y hold the SAME colour, so any top/bottom
  // difference on the glass comes from the panel or the push, not from the picture.
  // Outer white frame, red frame inside it.
  hline(0, 1); hline(H - 1, 1); vline(0, 1); vline(W - 1, 1);
  for (int x = 1; x < W - 1; ++x) fb[W + x] = fb[(H - 2) * W + x] = 2;
  for (int y = 1; y < H - 1; ++y) fb[y * W + 1] = fb[y * W + W - 2] = 2;
  // 6 px bars from the edge inwards: red, green, blue, white, grey - mirrored top and bottom.
  const uint8_t bars[5] = {2, 3, 4, 1, 8};
  for (int i = 0; i < 5; ++i)
    for (int k = 0; k < 6; ++k) {
      int y = 4 + i * 8 + k;
      for (int x = 4; x < W - 4; ++x) fb[y * W + x] = fb[(H - 1 - y) * W + x] = bars[i];
    }
}

void drawLabels(uint32_t pushUs) {
  char s[40];
  snprintf(s, sizeof(s), " %s %s %s %lums ", display::rgbOrder() ? "BGR" : "RGB",
           display::inverted() ? "INV" : "nrm", display::flipped() ? "FLIP" : "up", (unsigned long)(pushUs / 1000));
  display::debugText(26, 60, s, 0xFFFF, 0x0000);
}

uint32_t redraw() {
  drawTestFrame();
  uint32_t us = display::push();
  drawLabels(us);
  return us;
}

bool pressed(int pin) {  // simple poll + 20 ms debounce; the real input layer comes in M0
  static uint32_t lastMs[40];
  static bool last[40];
  bool down = digitalRead(pin) == LOW;
  if (down != last[pin] && millis() - lastMs[pin] > 20) {
    last[pin] = down;
    lastMs[pin] = millis();
    return down;
  }
  return false;
}

}  // namespace

void setup() {
  // Pin hygiene first: the amplifier input must not float before the audio driver exists.
  pinMode(pins::SPEAKER, INPUT_PULLDOWN);
  pinMode(pins::BTN_LEFT, INPUT);
  pinMode(pins::BTN_MID, INPUT);
  pinMode(pins::BTN_RIGHT, INPUT);

  Serial.begin(115200);
  delay(50);
  Serial.printf("\n\nPebblit M0a hello\n");
  Serial.printf("reset reason: %s (%d)\n", resetReasonName(esp_reset_reason()), (int)esp_reset_reason());
  Serial.printf("cpu %lu MHz, apb %lu Hz\n", (unsigned long)getCpuFrequencyMhz(), (unsigned long)getApbFrequency());
  Serial.printf("heap before fb use: free %lu, largest block %lu\n", (unsigned long)ESP.getFreeHeap(),
                (unsigned long)heap_caps_get_largest_free_block(MALLOC_CAP_8BIT));

  bool okBl = ledcAttachChannel(pins::TFT_BL, ledc::BL_FREQ, ledc::BL_BITS, ledc::CH_BACKLIGHT);
  bool okLed = ledcAttachChannel(pins::LED, ledc::LED_FREQ, ledc::LED_BITS, ledc::CH_LED);
  ledcWrite(pins::TFT_BL, pins::TFT_BL_ON_LEVEL ? (1 << ledc::BL_BITS) - 1 : 0);
  Serial.printf("LEDC attach: backlight %s, led %s\n", okBl ? "ok" : "FAIL", okLed ? "ok" : "FAIL");
  Serial.println("LEDC timer map:");
  logLedc("backlight", pins::TFT_BL);
  logLedc("led", pins::LED);
  logLedc("speaker", pins::SPEAKER);

  bool okLcd = display::begin();
  Serial.printf("display (LovyanGFX 1.3.1): %s\n", okLcd ? "ok" : "FAIL");
  for (int i = 0; i < 16; ++i) display::setLut(i, kSwatches[i].r, kSwatches[i].g, kSwatches[i].b);
  uint32_t us = redraw();
  Serial.printf("full push @%lu MHz: %lu us\n", (unsigned long)getCpuFrequencyMhz(), (unsigned long)us);
  Serial.printf("heap after display: free %lu, largest block %lu, min ever %lu\n", (unsigned long)ESP.getFreeHeap(),
                (unsigned long)heap_caps_get_largest_free_block(MALLOC_CAP_8BIT), (unsigned long)ESP.getMinFreeHeap());
}

void loop() {
  // LED breathing on ch2 (2 s period) - proves LEDC + the LED pin.
  uint32_t t = millis() % 2000;
  uint32_t tri = t < 1000 ? t : 2000 - t;  // 0..1000..0
  uint32_t duty = (tri * tri / 1000) * ((1 << ledc::LED_BITS) - 1) / 1000;
  ledcWrite(pins::LED, pins::LED_ON_LEVEL ? duty : ((1 << ledc::LED_BITS) - 1) - duty);

  if (pressed(pins::BTN_LEFT)) {
    display::setRgbOrder(!display::rgbOrder());
    redraw();
    Serial.printf("rgb_order -> %s\n", display::rgbOrder() ? "BGR" : "RGB");
  }
  if (pressed(pins::BTN_RIGHT)) {
    display::setInvert(!display::inverted());
    redraw();
    Serial.printf("invert -> %d\n", display::inverted());
  }
  if (pressed(pins::BTN_MID)) {
    display::setFlipped(!display::flipped());
    Serial.printf("flipped -> %d\n", display::flipped());
    uint32_t a = redraw();
    setCpuFrequencyMhz(240);
    uint32_t b = redraw();
    setCpuFrequencyMhz(80);
    Serial.printf("full push: %lu us @80 MHz, %lu us @240 MHz\n", (unsigned long)a, (unsigned long)b);
  }
  delay(5);
}
