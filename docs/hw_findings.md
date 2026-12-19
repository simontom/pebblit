# Hardware findings - LilyGO TTGO TS v1.4

Facts verified on this exact board. Every pin-dependent decision goes through
`firmware/include/board_pins.h`; this file records how each fact was found.

## Board
- ESP32-D0WDQ6 per eFuse (package marked D0WDQ5), CP210x USB-UART (VID:PID 10C4:EA60, COM4 on the dev PC).
- Toolchain: PlatformIO `espressif32@9.0.0` = Arduino-ESP32 4.0.0 on ESP-IDF 6.1.1 (pinned in both projects).

## Verified (date, how)
| Item | Result | How |
|---|---|---|
| Display | ST7735, `INITR_BLACKTAB` colours correct | board_test RGB bars, 2026-12-11 |
| Backlight | **wired always-on, not controllable.** LEDC duty 2-100 % on GPIO27, and GPIO27 plain low/high (read back OK), change nothing. Free pins 4, 14, 21, 26, 32, 33 driven low change nothing; all of them float (follow the internal pull-up/down) | M0 tests, user observation, 2026-12-12 |
| Display offset | controller RAM 132x162, visible 128x160 at **col 2, row 1** (native portrait). Whole RAM must be cleared at init or random dots show at the bottom/right edges | board_test offset test, 2026-12-12 |
| Buttons | LEFT 35, MIDDLE 34, RIGHT 39; active-low, board pull-ups | board_test, 2026-12-11 |
| LED | GPIO22, toggles | board_test, 2026-12-11 |
| Speaker | **GPIO25**; GPIO26 silent (free header pin). **Removed by the user 2026-12-12**; GPIO25 kept INPUT_PULLDOWN | board_test beep on each, 2026-12-11 |
| IMU | MPU9250 WHO_AM_I 0x71, AK8963 WIA 0x48 via bypass; I2C SDA 19 / SCL 18 | board_test serial log, 2026-12-11 |
| microSD | HSPI CS 13, MOSI 15, SCK 14, MISO 2; card detected with size | board_test, 2026-12-11 |

## Check 0 - display library gate (M0a)
- **LovyanGFX 1.3.1 compiles on espressif32 9.0.0 / IDF 6.1.1** with `Panel_ST7735S`, `Bus_SPI` on SPI3_HOST, DMA auto (2026-12-12).
- On device (2026-12-12): `init()` ok, DMA strip push works. **Full 160x128 push = 13.0 ms at 80 MHz CPU, SPI 26.67 MHz** (target <= 15 ms). 240 MHz timing: middle button on the M0a screen.
- Under LovyanGFX `Panel_ST7735S` the panel needs **rgb_order = true (BGR)**, invert = false (user check, 2026-12-12). Offset col 2 / row 1 also holds under LovyanGFX, in rotation 1 and 3: frames and mirror-symmetric bars look identical top and bottom.
- Lesson: the first test pattern (bright swatches at the top, dark at the bottom) made the bottom look faint. Use mirror-symmetric patterns for uniformity checks.
- **Decision: LovyanGFX 1.3.1** (check 0 passed). Fallbacks in PLAN.md 4.6 not needed.

## Check 2 - flash and chip (2026-12-12, esptool v5.4.0)
- eFuse reports **ESP32-D0WDQ6, revision v1.0** (the package is marked D0WDQ5); dual core, 240 MHz, 40 MHz crystal, coding scheme None.
- Flash: Winbond (mfr 0xEF, device 0x4016), **4 MB**, 3.3 V set by strapping pin. Flash mode DIO (TFT RST on GPIO9).
- The default 4 MB partition table leaves the app 1.25 MB (M0a uses 29%). Now `huge_app.csv`: 3 MB app, no OTA (HANDOFF §2).

## LEDC timer map (M0a boot log, 2026-12-12)
- backlight GPIO27: channel 0, group 0, **timer 0**, 20 kHz, 10 bits
- LED GPIO22: channel 2, group 0, **timer 1**, 5 kHz, 12 bits
- speaker GPIO25: removed (2026-12-12); the pin stays INPUT_PULLDOWN, no audio driver
- Separate timers as intended.

## Heap (M0a)
- Boot at 80 MHz: free 303,680 B, largest block 110,580 B. After the display (20 KB static framebuffer in .bss): free 301,268 B, min ever 271,256 B. Static RAM 52.6 KB of 320 KB.

## Monitor reset behaviour (2026-12-12)
- Opening the port with DTR = 0 and RTS = 0: **no reset**, the board keeps running (0 boot bytes). So `monitor_dtr = 0` / `monitor_rts = 0` in platformio.ini are correct.
- A reset pulsed on RTS (EN) is reported as `rst:0x1 POWERON_RESET`, esp_reset_reason = power-on, not "external": an EN-pin reset cannot be told apart from a real power-on.

## M0 measurements (2026-12-12)
- Home scene: **8.0 fps** steady; full push 12.9 ms avg (max 12.9 ms) at 80 MHz, 12.5 ms at 240 MHz. The push is wire-bound (SPI 26.67 MHz), so Home stayed at 80 MHz then (the CPU now runs at 240 MHz, see below); no dirty-rect work needed.
- Heap with the scene running: free 300,520 B, largest block 110,580 B, min ever 270,976 B; stable over time.
- User: no flicker; all 48 palette swatches distinguishable; buttons light the right cells.

## Display SPI clock (2026-12-12)
- **40 MHz glitches** on this board (user saw visible corruption); 26.67 MHz (80/3) is clean. ESP32 SPI dividers are 80/n, so there is nothing in between. Push: 8.4 ms at 40 MHz (unusable), **12.5 ms at 26.67 MHz** with the CPU at 240 MHz.
- CPU now 240 MHz by default (USB desk pet, user's choice).

## Backlight - final (2026-12-12, extended 2026-12-14)
- A minimal sketch that only blinks GPIO22 (no display init, no other pin touched) still has the backlight lit: it is powered by the board, not switched by any pin.
- Probed both levels on 27, 4, 14, 21, 26, 32, 33 (MPU INT set to open-drain first for the HIGH probe): no effect.
- Probed `HIGH`, `LOW`, and `OPEN` (`INPUT`, Hi-Z) on all 11 safe output GPIOs (`0, 4, 12, 20, 21, 22, 25, 26, 27, 32, 33`) with `pin_probe` (user observation, 2026-12-13/14): `0, 12, 20, 22, 25` also had no effect.
- Not probed in `pin_probe`: display (`5, 9, 16, 17, 23`), SD (`2, 13, 14, 15`), IMU (`18, 19`), UART (`1, 3`), flash (`6-11`), input-only (`34-39`). Only fix: a transistor in the backlight path, driven from GPIO27.

## Still unknown
MPU INT wiring (check 18), VBAT ADC pin (19), LED polarity (9). Remaining untested output-capable pins for backlight: `2, 13, 15` (SD), `18, 19` (IMU), `5, 9, 16, 17, 23` (display), `1, 3` (UART).
