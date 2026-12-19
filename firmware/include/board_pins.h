// Pebblit - single source of truth for pins, levels and LEDC channels.
// Board: LilyGO TTGO TS v1.4. Status per line: CONFIRMED / PENDING. -1 = not available or not yet known.
//
// WARNING: this core's variants/esp32/pins_arduino.h defaults are SDA=21, SCL=22 (=our LED!),
// SCK=18, MISO=19 (=our I2C bus!). NEVER call Wire.begin(), SPI.begin() or SD.begin() without
// explicit pins. Use Wire.begin(pins::I2C_SDA, pins::I2C_SCL, 400000).
#pragma once

namespace pins {
constexpr int TFT_SCLK = 5, TFT_MOSI = 23, TFT_CS = 16, TFT_DC = 17;  // CONFIRMED; no MISO (-1)
constexpr int TFT_RST  = 9;    // CONFIRMED (flash pin -> flash mode must be DIO)
// Backlight: NOT controllable on this board (check 7, 2026-12-12). GPIO27 (LilyGO's label) and the
// free pins 4, 14, 21, 26, 32, 33 driven low do not change it: the LED is wired always-on.
// Brightness is fixed; "screen off" = paint black (NEVER put the TN panel to sleep: SLPIN shows bright white!).
constexpr int TFT_BL   = -1;
constexpr int TFT_BL_ON_LEVEL = 1;  // kept for a possible hardware mod (transistor on GPIO27)
// Panel: controller RAM 132x162, visible 128x160. CONFIRMED 2026-12-12: offset col 2, row 1
// in native portrait. Clear the whole RAM at init, or random dots show at the edges.
constexpr int TFT_MEM_W = 132, TFT_MEM_H = 162, TFT_OFS_COL = 2, TFT_OFS_ROW = 1;
constexpr bool TFT_BGR = true;      // CONFIRMED 2026-12-12 under LovyanGFX (Panel_ST7735S rgb_order = true)
constexpr int BTN_LEFT = 35, BTN_MID = 34, BTN_RIGHT = 39;  // CONFIRMED, active-low, input-only
constexpr int I2C_SDA = 19, I2C_SCL = 18;                   // CONFIRMED
constexpr int MPU_ADDR = 0x68;                              // CONFIRMED (WHO_AM_I 0x71, AK8963 0x48)
constexpr int MPU_INT  = -1;   // PENDING (check 18)
constexpr int SPEAKER  = 25;   // speaker REMOVED by the user (2026-12-12): no sound; GPIO25 kept INPUT_PULLDOWN
constexpr int AMP_EN   = -1;   // PENDING
constexpr int LED      = 22;   // CONFIRMED pin; NOT an RTC pin
constexpr int LED_ON_LEVEL = 1;     // PENDING check 9
constexpr int VBAT_ADC = -1;   // PENDING check 19: prefer GPIO36 if free (keeps 32/33 for a crystal mod)
constexpr int RGB_LED  = 26;   // unused: an RGB mood LED was considered, not planned
constexpr int SD_CS = 13, SD_MOSI = 15, SD_SCK = 14, SD_MISO = 2;  // CONFIRMED (card detected); unused in v1
// Never use as probe or mod pins: 0, 2, 12 (strapping), 6-11 (flash).
}  // namespace pins

namespace ledc {
// Arduino 4.0 picks timers by matching (freq, bits) or by taking a free timer. Channel numbers
// alone do NOT guarantee independent timers. Rules: unique (freq, bits) per channel in group 0;
// the speaker sits ALONE in group 1 (channels 8-15) because its frequency changes per note.
constexpr int CH_BACKLIGHT = 0;  constexpr int BL_FREQ = 20000, BL_BITS = 10;   // unused unless TFT_BL >= 0
constexpr int CH_LED       = 2;  constexpr int LED_FREQ = 5000, LED_BITS = 12;
constexpr int CH_SPEAKER   = 8;  constexpr int SPK_BITS = 10;                   // group 1, alone
}  // namespace ledc
