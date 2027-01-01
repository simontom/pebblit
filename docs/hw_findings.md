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
- Home scene: **8.0 fps** steady; full push 12.9 ms avg (max 12.9 ms) at 80 MHz, 12.5 ms at 240 MHz. The push is wire-bound (SPI 26.67 MHz), so Home stayed at 80 MHz then (240 MHz from 2026-12-12, 80 MHz again since 2026-12-21, see below); no dirty-rect work needed.
- Heap with the scene running: free 300,520 B, largest block 110,580 B, min ever 270,976 B; stable over time.
- User: no flicker; all 48 palette swatches distinguishable; buttons light the right cells.

## Display SPI clock (2026-12-12)
- **40 MHz glitches** on this board (user saw visible corruption); 26.67 MHz (80/3) is clean. ESP32 SPI dividers are 80/n, so there is nothing in between. Push: 8.4 ms at 40 MHz (unusable), **12.5 ms at 26.67 MHz** with the CPU at 240 MHz.
- CPU was 240 MHz by default from 2026-12-12; **80 MHz since 2026-12-21** (the board ran warm; see below).

## Temperature inside the case (console `temp`, 2026-12-23)
- MPU9250 die sensor, no offset applied; USB power, CPU 80 MHz.
- **Offset: the case reads about 15.6 °C above the room, give or take 0.3 °C** (two pairs against a room thermometer:
  37.5 - 22.2 = 15.3 °C and 38.9 - 23.0 = 15.9 °C; the rooms were only 0.8 °C apart).

| Situation | Reading | raw |
|---|---|---|
| Just after flashing and a reset | 37.5 °C | 5520 |
| Screen on, idle (Settings), first ~3 min | 37.6-37.9 °C | 5536-5648 |
| Phone portal open (home WiFi), ~30 s | 37.9-38.1 °C | 5648-5696 |
| Later the same day, within 15 s of a flash and reset (4 flashes) | 38.9-39.4 °C | 5984-6128 |
| **Room at 22.2 °C**, 14:32, screen just turned on, 6 readings in 50 s | 37.3-37.6 °C, average 37.5 °C | 5456-5536 |
| Screen on for an hour (Settings), 14:43-15:43, 180 readings, nothing flashed; room not measured | 37.6-38.8 °C | 5552-5952 |
| **Room at 23.0 °C**, 18:51, screen state before unknown, 6 readings in 50 s | 38.7-39.0 °C, average 38.9 °C | 5904-6000 |

- The hour in 10-minute averages: 38.2, 38.5, 38.1, 38.1, 38.2, 38.2 °C. Minutes 20-60 are level at 38.1 °C
  (single readings 37.8-38.5 °C), so average a few minutes before using a value.
- With an offset of 15.3-15.9 °C that level means a room of 22.2-22.8 °C.
- The sensor updates with the gyro in standby, and reads normally again after an IMU sleep and wake.
- The 38.9-39.4 °C readings after a flash fit a room of about 23-24 °C: 18:51 read 38.7-39.0 °C at 23.0 °C, hours after the
  last flash. The room was not measured then, so some heat from flashing is not ruled out.
- 30 s of WiFi made no clear difference; too short to rule one out. Not measured: a warm hand, a cold start, longer WiFi.

## CPU clock: 80 MHz is enough (console `perf`, 2026-12-21; 160 MHz added 2026-12-22)
- `perf` prints the window since the last `perf`: frames and fps, draw (scene logic + framebuffer drawing) and
  push times, frames that started >5 ms late, the busy share of `app::update()`, and its longest single call.
- Sweep, 6-7 s per scene, same scenes at each clock (draw avg; push avg 12.8 ms at 240, 12.9 ms at 160, 13.1 ms at
  80 with this build; the 12.5 / 12.9 ms of 2026-12-12 were the same push, measured then):

| Scene | fps | draw 240 MHz | draw 160 MHz | draw 80 MHz | busy 240 / 160 / 80 |
|---|---|---|---|---|---|
| Home (also storm, snow) | 8 | 6.4 ms | 8.7 ms | 15.8 ms | 22 / 25 / 34 % |
| Status, Shop | 8 | 1.4-1.8 ms | 1.8-2.2 ms | 2.9-3.7 ms | 20 / 22 / 27 % |
| Bed, Lift, Dance | 25 | 6.7-6.9 ms | 8.9-9.4 ms | 16.2-17.3 ms | 55 / 62 / 82 % |
| Drip, Skip, Lamb, Echo, Leaves | 25 | 4.9-5.9 ms | 6.8-8.1 ms | 12.8-15.0 ms | 51-53 / 56-59 / 72-77 % |
| Screen off (no frames) | - | - | - | - | 4.6 / 5.6 / 10.5 % |
| Worst frame (max draw + max push) | 25 | 20.0 ms | 22.6 ms | 30.7 ms | of the 40 ms budget |

- **Measured again on 2027-01-01, same board and same pet, 80 MHz:** 24655c3 gives 34.8 % on Home and 10.3 % with the
  screen off, as in the table. 89e3af1 gives 39.6 % and 19.5 % (695be0f: 41.1 % and 19.7 %). Draw and push are unchanged: the extra time is
  in the part of `app::update()` that runs on every loop (~500 times a second with the screen off, ~360 on Home).
  No single new step explains it: unchanged code (the LED fade) got slower, too, so it is probably code fetched from
  flash because the loop no longer fits the cache. Not proven. Moving all code by 5 or 10 KB changes 1-2 points.
  Trial builds on Home / screen off: no Friends step 39.7 / 19.3 %; LED every 20 ms 36.8 / 9.4 %; simulation every
  100 ms 35.2 / 13.4 %.
  Since then the simulation runs every 100 ms and the LED every 20 ms (`kSimStepMs`, `kLedStepMs`): Home 34.0 %, screen
  off 8.2 %, River Dance 80.7 % and Pebble Lift 79.1 % when played alone, all at 8 or 25 fps. With friends: not measured.

- At 80 MHz every scene holds its rate (8 / 25 fps), at most one frame per window starts 5-10 ms late (once 112 ms in
  Lift: a pet save, see below; 240 MHz has the same). Worst game
  frame (max draw + max push): 17.5 + 13.2 = ~31 ms of the 40 ms budget.
- **Pet save hitch is the flash, not the CPU:** a forced `save` during Lift delays a frame by 15-86 ms at 80 MHz
  and 14-76 ms at 240 MHz (flash writes stall both cores). At 160 MHz three forced saves cost at most 13 ms, but a
  clock sync run had one 64 ms late frame: the size varies from save to save, too few samples to rank the clocks.
  Until 2026-12-22 the UI saved ~10 s after every minute tick; now ordinary ticks are saved every 10 min and
  wait for a running game to end, at most 2 min (`pet::SaveTimer`); urgent events are still written at once.
- **Wi-Fi clock sync** (daily, `ntp`) during Lift: 6-7 late frames (max ~24 ms, plus the save that follows the
  sync) at 80 MHz vs 0-1 at 160 and 240 MHz. Sync still works at 80 MHz.
- Not measured: temperature or current at any clock, and frames while the phone portal serves a page.
- If games ever need more: 160 MHz while the screen is on and 80 MHz while it is off (`setCpuFrequencyMhz`, the
  APB stays at 80 MHz from 80 MHz up, so SPI, LEDC and UART are unaffected). The prebuilt Arduino core has
  `CONFIG_PM_ENABLE` off, so IDF automatic frequency scaling (`esp_pm_configure`) is not available.

## ESP-NOW between two ESP32-S3 Super Minis (2026-12-24, `peer_test/`)
- Both boards on one desk (-31 to -40 dBm), broadcasts of 176 bytes on channel 1, 20 a second each, no modem sleep.
- Radio on: 15 ms, the first time after a boot up to 62 ms. Off: 9 ms. 20 times on and off: no failure, and the heap
  came back to within 12 bytes. The radio takes about 42 KB of heap while it is on.
- Loss, 26 runs of 4 s per channel: channel 1 0.09 % (worst run 1.2 %), channel 6 1.1 % (3.8 %), channel 11 0.4 % (one
  run 11 %). In all 19 of the 78 runs that lost anything, both boards lost the same share. Both sent every 50 ms and
  were started at the same moment, so some of it may be two frames that met in the air. A party spreads its frames.
- **Bursts of heavy loss happen.** The first run of 20 s lost 64 and 70 %, two later ones 21 and 26 % in one
  direction; the same program lost nothing in the runs after that. Not the cause: the time between the WiFi start and
  `esp_now_init()`, a missing send callback, 20 starts in a row. Frames sent at the same moment made no difference in
  steps of 0.5 ms (offsets of -5 to +5 ms: 40 of 40 heard each); a closer match was not tried. Other traffic on the
  channel is possible. The cause is not known.
- The start and stop times, the heap and the bursts come from `peer_test/`. The loss per channel, the offsets and the
  other causes were measured with throwaway sketches. The boards ran at their default clock, not at the 80 MHz of the
  Pebblit.
- Not measured: range, walls, and how long the lookup of a time
  server blocks when the DNS server is dead (about 14 s for two of them, by reading the library).

## The party radio at 11 dBm (2027-01-01, 695be0f)
Until then it sent at the driver's default, the maximum. All boards on one desk; the dBm above are from full power.
- Two Super Minis, `ping 20` four times at each power: -45 to -47 dBm at full power, -52 dBm at 11 dBm.
- Loss in the same runs: 2 to 84 % at full power, 0 to 0.2 % at 11 dBm. **This does not show that less power helps:**
  the boards were flashed and restarted in between, and bursts of heavy loss were known before.
- On and off 20 times on both: no failure, open at most 16 ms, close at most 9 ms.
- With the Pebblit itself, which had passed a supper, a game and an hour at the leaf at full power before: a supper of four (the Pebblit, `headless/`, two `peer_test/`) up to the
  finale. The boards heard each other at -45 to -52 dBm with 0 % loss, but for the friend that was muted for 5 s: it was
  shown as away and came back. The Pebblit left during the finale, then the host, and a guest kept the leaf 0.1 s later.
- The Pebblit had 184 KB of heap free during the visit and 217 KB before and after it.
- The clock sync of the Pebblit right after a party still works (5.5 s).
- A game of Three Leaves by `headless/` and two friends: 0 % loss from the offer to the results, and a guest kept the leaf
  0.1 s after the host left. The heap of the host came back to the same 251440 bytes.
- After that party the phone portal of `headless/` opens, in direct mode, as it has no saved network. No phone joined it.
- An hour at the leaf, `headless/` and one friend: 0 % loss in all 21 samples at -45 to -50 dBm, no restart, nothing
  dropped or refused. The free heap of the host fell once by 148 bytes, and was 148 bytes lower after the visit, too.
- Not tested at 11 dBm: range and walls; on the Pebblit a game, the phone portal, and an hour at the leaf.

## A leaf supper of three ESP32-S3 Super Minis (2026-12-24, `peer_test/`, commands `friend`, script `table.py`)
Each board runs one `PartyFriend`: the session, the supper and the radio code of the firmware, with a script that
presses the keys. All three lay on one desk. The times are those of the lines on the PC, so they are good to about 20 ms.
- **A whole supper:** Join to seat 10-60 ms. Each course began on all three boards within 45 ms, most within 20 ms.
  The host heard 798 of the 800 frames that its guests sent in 92 s, and one guest 821 of 822.
- **The host goes home:** the next pet keeps the leaf 100 ms after the first goodbye, at the table and in the middle of
  Serve. That supper went on in the same course and reached its card.
- **The host falls silent** (`mute`): mist after 2.4 s, a new host after 7.9 s. When the old host was heard again it sat
  as a guest after 60 ms.
- **A guest restarts:** mist for the others, and after Join its old seat, without a second one.
- **All three set a leaf at the same moment:** the first to do so got the other two, since a friend looks for a leaf
  again just before it sets its own.
- **7.5 minutes with 25 random leaves, silences of 1 to 14 s and restarts:** in 18 of 18 checks, each after 12 s of
  calm, all three boards named the same table, epoch and host, and three pets here. Nothing refused, nothing dropped, no
  heap lost, longest gap between two loops 4 ms.
- Not measured: four boards, range, walls, a Pebblit among them, other WiFi traffic on the channel.

## Games together on a bare ESP32-S3 (2026-12-24, `headless/`, console `perf`)
The whole firmware at 80 MHz on an ESP32-S3 Super Mini without buttons or sensors. It draws and sends every frame over SPI as
the Pebblit does, but to no panel. The friends of the first two rows are two boards with `peer_test/` over ESP-NOW, those
of the other rows are three virtual friends on the same board: with the radio on (`party sim 3 air`) or without it (`party sim 3`).

| Game | fps | draw avg | push avg | busy |
|---|---|---|---|---|
| Pebble Lift, three boards | 25.0 | 15.4 ms | 13.3 ms | 84.7 % |
| River Dance, three boards | 25.0 | 16.3 ms | 13.3 ms | 86.1 % |
| Pebble Lift, four pets and the radio | 25.0 | 15.9 ms | 13.2 ms | 88.3 % |
| River Dance, four pets and the radio | 25.0 | 16.9 ms | 13.2 ms | 89.4 % |
| Lamb Crossing, three virtual friends (one of them watched) | 25.0 | 13.0 ms | 13.3 ms | 84.2 % |
| Echo Glow, a window that includes the result card | 17.8 | 6.8 ms | 13.2 ms | 69.6 % |

- The spec asks for at least 24 fps and at most 90 % busy in Lift and Dance. Both games stay within that, also in
  the hardest case, four pets and the radio at the same time (two windows of 6 s each). River Dance has little room left.
  The CPU stays at 80 MHz; the step up to 160 MHz, which the spec allows if games are too slow, was not built.
- The lower rate for Echo Glow does not mean that the game is slow: the window includes the result card, and the leaf scene
  draws 16 frames a second by design.
- Free heap at the leaf: 209 KB with the radio on and two real friends, unchanged over 18 games; 240 KB with three virtual
  friends and no radio; 198 KB with both.
- Three boards at one leaf for 25 minutes and 18 games: nobody lost, 0 % of the frames lost, nothing refused or dropped,
  longest gap between two loops 4 ms.
- Size of the `ttgo` build with all of it: RAM 94680 bytes (28.9 %), flash 1389231 bytes (44.2 %).
- On the Pebblit itself (2026-12-31, full radio power): leaf and supper 16.1 fps, 83 % busy; Pebble Lift with real friends
  24.9-25.0 fps, 88 %, also with four boards. An hour at the leaf: heap the same from minute 3 on, 0 % lost, at most
  46.2 °C inside (38.0 °C before), the back only warm.

## Checks of the friend visits (2026-12-25, `headless/`, three boards or virtual friends)
| Check | Result |
|---|---|
| Supper with four pets and the radio, `perf` | 16.1 fps as intended, 83 to 84.5 % busy |
| Free heap | 198 KB with four pets and the radio, 189 KB with the phone portal open |
| Friends opened and left 20 times | heap the same to the byte: 245264 before and after. Longest loop 152 ms |
| Phone portal opened during a visit | the visit ends, the portal opens. The first use of the portal keeps 6 KB for good |
| `go home` and `do bed` during a visit | the visit ends, the radio is off |
| `ntp` during a visit, with a saved network | `ntp: busy`, the visit goes on |
| Friends opened with the screen off | the screen wakes and shows it |
| List of games open for 40 s | the friends are still there, and the chosen game starts |
| Growing up at the leaf | the friends stay, the pet has its new form |
| A supper across 19:00 | goes on to its card, the pet stays up |
| `save` ten times during a supper of three boards | nobody in the mist, 0 % lost |
| First supper of the day | +8 Joy, +2 Bond, +3 Dew, once |
| Second supper on the same day | nothing changes |
| The same day after a restart | still "had it" |
| Friends opened during a time sync, and 1.5 s after a restart | the leaf opens, the sync comes back later. The network was an invented one that is not there |
| The host goes home, or restarts, during a game | another board keeps the leaf after 0.1 s, or 7.9 s. The points stay, the round goes on |
| 35 min with three boards, 15 games and 4 suppers | 0 % lost in 80 samples, heap the same to 8 bytes, step gap 5 ms at the most, no restart |
| A game left alone for 30 s | it ends, the strip says `rested`, the others play on |

### Restarts of one bench board
One of the two bare ESP32-S3 friends (COM5) restarted four times: on 2026-12-24 three times between 23:00 and 23:20, and on
2026-12-25 at 03:44. Its twin never did it, with the same program and for longer. Both hold the same flash content.

| Run | Panic | Core 1 | Core 0 |
|---|---|---|---|
| plain `ping`, no party | interrupt watchdog, core 1 | `loopTask`: `vTaskSwitchContext` > `esp_timer_impl_get_time` > `systimer_hal_get_counter_value` | idle task, in its tick, waits for the lock of the scheduler |
| party, 03:44 | interrupt watchdog, core 1 | the same loop | the same |
| two parties | interrupt watchdog, core 1, then "Double exception" in its handler | the first place is lost | the same |

- The loop waits, without a limit, until the chip's system timer says that its value is valid. It never did.
- No code of this repository holds a lock or runs in an interrupt there.
- Before some of the restarts frames were lost in both directions: 23 to 27 % each, once 53 and 26 %.
- Radio and system timer run from the same crystal. A bad crystal, solder joint or supply would explain both. Not proven.
- The Pebblit's ESP32 takes its time from another timer (`CONFIG_ESP_TIMER_IMPL_TG0_LAC`) and has no such loop.

## Backlight - final (2026-12-12, extended 2026-12-14)
- A minimal sketch that only blinks GPIO22 (no display init, no other pin touched) still has the backlight lit: it is powered by the board, not switched by any pin.
- Probed both levels on 27, 4, 14, 21, 26, 32, 33 (MPU INT set to open-drain first for the HIGH probe): no effect.
- Probed `HIGH`, `LOW`, and `OPEN` (`INPUT`, Hi-Z) on all 11 safe output GPIOs (`0, 4, 12, 20, 21, 22, 25, 26, 27, 32, 33`) with `pin_probe` (user observation, 2026-12-13/14): `0, 12, 20, 22, 25` also had no effect.
- Not probed in `pin_probe`: display (`5, 9, 16, 17, 23`), SD (`2, 13, 14, 15`), IMU (`18, 19`), UART (`1, 3`), flash (`6-11`), input-only (`34-39`). Only fix: a transistor in the backlight path, driven from GPIO27.

## Still unknown
MPU INT wiring (check 18), VBAT ADC pin (19), LED polarity (9). Remaining untested output-capable pins for backlight: `2, 13, 15` (SD), `18, 19` (IMU), `5, 9, 16, 17, 23` (display), `1, 3` (UART).
