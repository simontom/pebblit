#include "display.h"

#define LGFX_USE_V1
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wunused-parameter"
#pragma GCC diagnostic ignored "-Wnon-virtual-dtor"
#include <LovyanGFX.hpp>
#pragma GCC diagnostic pop

#include "board_pins.h"

namespace display {

uint8_t fb[W * H];

namespace {

class Lgfx : public lgfx::LGFX_Device {
 public:
  lgfx::Panel_ST7735S panel;
  lgfx::Bus_SPI bus;

  Lgfx() {
    auto b = bus.config();
    b.spi_host = SPI3_HOST;       // VSPI
    b.spi_mode = 0;
    b.freq_write = 27000000;      // -> 80/3 = 26.67 MHz. 40 MHz glitches on this board (user, 2026-12-12)
    b.freq_read = 16000000;
    b.spi_3wire = false;
    b.use_lock = true;
    b.dma_channel = SPI_DMA_CH_AUTO;
    b.pin_sclk = pins::TFT_SCLK;
    b.pin_mosi = pins::TFT_MOSI;
    b.pin_miso = -1;
    b.pin_dc = pins::TFT_DC;
    bus.config(b);
    panel.setBus(&bus);
    panel.config(fullRamConfig());
    setPanel(&panel);
  }

  lgfx::Panel_Device::config_t baseConfig() {
    auto p = panel.config();
    p.pin_cs = pins::TFT_CS;
    p.pin_rst = pins::TFT_RST;
    p.pin_busy = -1;
    p.memory_width = pins::TFT_MEM_W;
    p.memory_height = pins::TFT_MEM_H;
    p.offset_rotation = 0;
    p.readable = false;
    p.invert = false;
    p.rgb_order = false;
    p.dlen_16bit = false;
    p.bus_shared = false;
    return p;
  }
  // Whole controller RAM, no offset: used once at boot to wipe the edge garbage.
  lgfx::Panel_Device::config_t fullRamConfig() {
    auto p = baseConfig();
    p.panel_width = pins::TFT_MEM_W;
    p.panel_height = pins::TFT_MEM_H;
    p.offset_x = 0;
    p.offset_y = 0;
    return p;
  }
  lgfx::Panel_Device::config_t visibleConfig(bool bgr, bool inv) {
    auto p = baseConfig();
    p.panel_width = 128;
    p.panel_height = 160;
    p.offset_x = pins::TFT_OFS_COL;
    p.offset_y = pins::TFT_OFS_ROW;
    p.rgb_order = bgr;
    p.invert = inv;
    return p;
  }
};

Lgfx lcd;
lgfx::swap565_t lut[256];   // stored in panel byte order -> DMA sends it untouched
lgfx::swap565_t strip[2][W * STRIP_H];
lgfx::LGFX_Sprite textSpr;  // 1-bit scratch: font rasteriser for fb text
bool g_bgr = pins::TFT_BGR, g_inv = false, g_flip = false;

void applyConfig() {
  lcd.panel.config(lcd.visibleConfig(g_bgr, g_inv));
  lcd.setRotation(g_flip ? 3 : 1);  // landscape, long edge above the buttons (check 3)
  lcd.invertDisplay(g_inv);
}

}  // namespace

bool begin() {
  if (!lcd.init()) return false;
  lcd.setRotation(0);
  lcd.fillScreen(TFT_BLACK);  // all 132x162 pixels
  applyConfig();
  for (int i = 0; i < 256; ++i) lut[i] = lgfx::swap565_t(0, 0, 0);
  textSpr.setColorDepth(1);
  if (!textSpr.createSprite(W, 8)) return false;
  textSpr.setFont(&fonts::Font0);
  textSpr.setTextColor(1, 0);
  return true;
}

void setLut(uint8_t index, uint8_t r, uint8_t g, uint8_t b) { lut[index] = lgfx::swap565_t(r, g, b); }
void lutRgb(uint8_t index, uint8_t& r, uint8_t& g, uint8_t& b) {
  const auto& c = lut[index];
  r = uint8_t(c.r5 << 3);
  g = uint8_t(((c.gh << 3) | c.gl) << 2);
  b = uint8_t(c.b5 << 3);
}

uint32_t push() {
  uint32_t t0 = micros();
  lcd.startWrite();
  for (int y = 0, n = 0; y < H; y += STRIP_H, ++n) {
    lgfx::swap565_t* dst = strip[n & 1];  // the other buffer may still be on the wire
    const uint8_t* src = &fb[y * W];
    for (int i = 0; i < W * STRIP_H; ++i) dst[i] = lut[src[i]];
    lcd.pushImageDMA(0, y, W, STRIP_H, dst);
  }
  lcd.waitDMA();
  lcd.endWrite();
  return micros() - t0;
}

void setRgbOrder(bool bgr) { g_bgr = bgr; applyConfig(); }
void setInvert(bool invert) { g_inv = invert; applyConfig(); }
bool rgbOrder() { return g_bgr; }
bool inverted() { return g_inv; }
void sleep(bool on) {
  // The backlight is wired always-on and a sleeping TN panel (SLPIN/DISPOFF) shows WHITE.
  // So "screen off" keeps the panel driven and paints it black: as dark as this board allows.
  if (on) {
    lcd.setRotation(0);
    lcd.fillScreen(TFT_BLACK);
    applyConfig();
  }
}
uint32_t spiHz() { return lcd.bus.config().freq_write; }
void setFlipped(bool flip) { g_flip = flip; applyConfig(); }
bool flipped() { return g_flip; }

int textWidth(const char* s) { return textSpr.textWidth(s); }

int text(int x, int y, const char* s, uint8_t colour, int align) {
  int w = textSpr.textWidth(s);
  if (w > W) w = W;
  if (align == 1) x -= w / 2;
  if (align == 2) x -= w;
  textSpr.fillSprite(0);
  textSpr.drawString(s, 0, 0);
  for (int py = 0; py < 8; ++py) {
    int fy = y + py;
    if (fy < 0 || fy >= H) continue;
    for (int px = 0; px < w; ++px) {
      int fx = x + px;
      if (fx < 0 || fx >= W) continue;
      if (textSpr.readPixelValue(px, py)) fb[fy * W + fx] = colour;
    }
  }
  return w;
}

void debugText(int x, int y, const char* s, uint16_t fg, uint16_t bg) {
  lcd.setTextColor(fg, bg);
  lcd.setTextSize(1);
  lcd.drawString(s, x, y);
}

}  // namespace display
