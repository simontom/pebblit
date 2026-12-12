# Hardware findings - LilyGO TTGO TS v1.4

Facts verified on this exact board. Every pin-dependent decision goes through
`firmware/include/board_pins.h`; this file records how each fact was found.

## Board
- ESP32-D0WDQ5, CP210x USB-UART (VID:PID 10C4:EA60, COM4 on the dev PC).
- Toolchain: PlatformIO `espressif32@9.0.0` = Arduino-ESP32 4.0.0 on ESP-IDF 6.1.1 (pinned in both projects).

## Verified (date, how)
| Item | Result | How |
|---|---|---|
| Display | ST7735, `INITR_BLACKTAB` colours correct; backlight GPIO27 | board_test RGB bars, 2026-12-11 |
| Display offset | controller RAM 132x162, visible 128x160 at **col 2, row 1** (native portrait). Whole RAM must be cleared at init or random dots show at the bottom/right edges | board_test offset test, 2026-12-12 |
| Buttons | LEFT 35, MIDDLE 34, RIGHT 39; active-low, board pull-ups | board_test, 2026-12-11 |
| LED | GPIO22, toggles | board_test, 2026-12-11 |
| Speaker | **GPIO25**; GPIO26 silent (free header pin) | board_test beep on each, 2026-12-11 |
| IMU | MPU9250 WHO_AM_I 0x71, AK8963 WIA 0x48 via bypass; I2C SDA 19 / SCL 18 | board_test serial log, 2026-12-11 |
| microSD | HSPI CS 13, MOSI 15, SCK 14, MISO 2; card detected with size | board_test, 2026-12-11 |

## Check 0 - display library gate (M0a)
- **LovyanGFX 1.3.1 compiles on espressif32 9.0.0 / IDF 6.1.1** with `Panel_ST7735S`, `Bus_SPI` on SPI3_HOST, DMA auto (2026-12-12).
- On-device result (swatch, DMA push, frame clean on all 4 edges): _pending flash_.
- Decision: _pending on-device result_. Fallbacks in PLAN.md 4.6.

## Check 2 - flash and chip
_pending (esptool flash-id / chip-id)_

## LEDC timer map (M0a boot log)
_pending_

## Monitor reset behaviour
_pending_ (monitor_dtr = 0, monitor_rts = 0 should NOT reset the board when the monitor opens)

## Still unknown
MPU INT wiring (check 18), VBAT ADC pin (19), amp enable, LED and backlight polarity (7, 9).
