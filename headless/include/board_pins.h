// Pins of the firmware on a bare ESP32-S3: free ones, with nothing connected. In place of firmware/include/board_pins.h.
#pragma once

namespace pins {
constexpr int TFT_SCLK = 4, TFT_MOSI = 5, TFT_CS = 6, TFT_DC = 7, TFT_RST = 8;
constexpr int TFT_BL = -1, TFT_BL_ON_LEVEL = 1;
constexpr int TFT_MEM_W = 132, TFT_MEM_H = 162, TFT_OFS_COL = 2, TFT_OFS_ROW = 1;
constexpr bool TFT_BGR = true;
constexpr int I2C_SDA = 1, I2C_SCL = 2;
constexpr int MPU_ADDR = 0x68;
constexpr int SPEAKER = 12;
constexpr int LED = 13, LED_ON_LEVEL = 1;
}  // namespace pins

namespace ledc {
constexpr int CH_BACKLIGHT = 0, BL_FREQ = 20000, BL_BITS = 10;
constexpr int CH_LED = 2, LED_FREQ = 5000, LED_BITS = 12;
}  // namespace ledc
