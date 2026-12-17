# Pebblit — project status and handoff (2026-12-12)

An original virtual pet ("Pebblit", a fluffy living river stone) for the **LilyGO TTGO TS v1.4**
(ESP32-D0WDQ6, 1.8" ST7735 160x128, MPU9250, 3 buttons, microSD). Written in C++ with PlatformIO.
This file is the entry point for anyone (human or AI) continuing the work.

- **Full design and plan:** [PLAN.md](PLAN.md) (vision, rules, balancing contract, milestones; the
  "Decisions from the user" and "Progress" sections at the top are the most current).
- **Hardware facts verified on this board:** [docs/hw_findings.md](docs/hw_findings.md).
- **World / art bible:** [docs/world_bible.md](docs/world_bible.md). **Originality rules + log:** [docs/originality.md](docs/originality.md).
- **Play-test checklist:** [docs/smoke_test.md](docs/smoke_test.md).
- **Player's manual:** [MANUAL.md](MANUAL.md) (keep it in step with gameplay changes).
- **Clean-code & 4-phase refactoring roadmap (specs, plans & worker handoff):** [docs/superpowers/REFACTORING_HANDOFF.md](docs/superpowers/REFACTORING_HANDOFF.md).
- **Git:** local repo in this folder, every milestone committed (`git log --oneline`).

## 1. Build, flash, test

Tools: PlatformIO at `%USERPROFILE%\.platformio\penv\Scripts\pio.exe` (platform `espressif32@9.0.0`
= Arduino-ESP32 4.0.0 / ESP-IDF 6.1.1, pinned). Host gcc (WinLibs) is on the user PATH for native tests.

```powershell
cd D:\Work\Coding\tamagotchi\firmware
pio run -e ttgo                                # build
pio run -e ttgo -t upload --upload-port COM4   # flash (board = CP210x on COM4)
pio test -e native                             # 176 unit tests on the PC (contracts, core, games, gestures, motion, rules)
pio device monitor                             # serial console 115200 (type: help)
C:/Python314/python tools/gen_art.py           # regenerate all art -> src/gen/art.*, art/preview.png
```
Build output lives in `%USERPROFILE%\.pio-ws\pebblit` (short path: avoids the Windows 260-char limit).

Other projects in the repo: `board_test/` (hardware test sketch, Adafruit lib), `blink_test/`
(LED-only sanity sketch).

## 2. Hardware facts that matter (all verified)
| Thing | Fact |
|---|---|
| Display | ST7735, `Panel_ST7735S` in LovyanGFX 1.3.1, **BGR**, no invert, RAM 132x162 with **offset col 2 / row 1**; clear the whole RAM at init |
| SPI | **26.67 MHz** (40 MHz glitches). Full frame push 12.5 ms. CPU 240 MHz |
| Backlight | **wired always-on**, not controllable (GPIO27 and 6 free pins tried). "Screen off" = paint black (a sleeping TN panel shows white) |
| Buttons | LEFT 35, MIDDLE 34, RIGHT 39, active-low, input-only |
| LED | GPIO22 (LEDC ch2), the only "notification" light |
| Speaker | **removed by the user** → no sound anywhere; GPIO25 kept INPUT_PULLDOWN |
| IMU | MPU9250 0x68 on SDA 19 / SCL 18; accel only, gyro off, AK8963 powered down |
| SD | HSPI CS13 MOSI15 SCK14 MISO2 (unused) |
| Flash | 4 MB, DIO mode (TFT RST is on GPIO9). Partitions `huge_app.csv` (3 MB app, no OTA); NVS at 0x9000 |
| Pins map | `firmware/include/board_pins.h` is the single source of truth |

## 3. Code map (firmware/)
| Path | What |
|---|---|
| `lib/pet_core/src/pet.h, pet_{time,sim,care,life,save}.cpp` | **All game rules & save codec**, pure C++17, no Arduino: stats/decay, burrs, naps, bedtime/quiet hours, need calls (seen/answered/unanswered), Sniffles, Dormant/revive, bond, stages + Brightstone/Cobble/Skimmer/Driftle branching, Send-off, routine histogram, glow motif, time zone + EU summer time, clock rebase (`onClockStepped`), `pet_save.*` binary codec (schema 10) |
| `lib/pet_games/src/*` | **Mini-game logic**, pure C++17, no Arduino: `game_leaves`, `game_echo`, `game_lift`, `game_dance`, `game_drip`, `game_skip` + `pet_games.h` |
| `lib/pet_core/src/gestures.*` | Button gestures (short/long/repeat/nuzzle) from debounced levels |
| `lib/pet_core/src/motion.*` | Accelerometer gestures: tilt (lean), shake, face-down (4 s), and `RockDetector` (gentle 0.4–1.5 Hz rock-to-sleep + desk button fallback) |
| `lib/pet_core/src/pcg32.*` | Deterministic RNG |
| `test/test_*` | Unity tests: contracts, core (incl. save codec & time math), games, gestures, motion, rules |
| `src/main.cpp` | Boot: pins, display, load save, clock, `app::begin`, serial console |
| `src/ui/*` | Modularized UI & scenes (`app.cpp`, `ui_internal.h`, `chrome`, `weather_fx`, `stage_view`, `motion_net`, `scenes_{care,bed,games,games_river,setup,status}`, `console`): Home, Carousel, Pantry, Brush, Bed (Rock-to-sleep), Mend, Status, Settings, Shop, Clock set, Name, Hatch, games, Send-off, Motion setup, WiFi setup; animations; mood dot; LED policy; save policy; console commands |
| `src/ui/gfx.*` | 8bpp framebuffer drawing: 4bpp sprite blitter (2x), clip, ellipse, LUT night/sick tints |
| `src/hal/display_lgfx.cpp` | LovyanGFX panel, own framebuffer → LUT → DMA strips, direct fb text via original 5×7 font (`src/hal/font5x7.h`) |
| `src/hal/save.*` | NVS A/B pet record, CRC32, **schema 10** (schemas 1-9 migrate; 9 = rotateMode 0/1/2, 10 = `skipBest`), `past` send-off lines |
| `src/hal/net.*` | WiFi setup AP + captive page, NTP over UDP in a background task, radio off afterwards |
| `src/hal/imu.*` | MPU9250 driver + `imucal` (axis mapping) in NVS |
| `src/hal/led.*`, `buttons.*`, `backlight.*` | LED patterns, debounced buttons, backlight (no-op on this board) |
| `src/gen/art.*` | **Generated** sprites + palette (do not edit by hand; edit `tools/gen_art.py`) |
| `art/preview.png` | Picture of every sprite/scene; `art/PROVENANCE.txt` (all art made from scratch by Claude) |

## 4. What works today (v0.9 "desk pet on USB")
- Dewstone hatch: waits for Nudge/Listen/Wait (user likes that), then ~4 min with a countdown; hold Wait (R) = Settings → name picker → Pebbling (24 h lived) → Pebblit child (96 h) → adult
  **Brightstone** (attentive) or **Cobble** (uneven) with an evolution flash; child dreams of its leaning form.
- Home: need bubble (priority sick > hungry > tired > burrs > bored, "+" when more), mood dot +
  glow-seam colour/pulse, posture by mood, burrs in the fluff, night palette in quiet hours.
- Buttons on Home: L click = Look (quick peek at meters, click again or 4 s hides), hold L = nuzzle, M = act on the bubble or "Hi!",
  R = menu, hold R = screen off. **While asleep R opens a quiet menu (Status, Settings only)** and never asks to
  wake it (user, 2026-12-13); waking is M ("Wake").
- Care: Pantry (cracker / rain drop), Brush (alternate L/R), Bed, Mend (tea), Status (Needs/Life),
  Settings (clock, time zone, summer time, quiet hours, pause, WiFi setup, sync time, motion setup,
  **Reset pet** (own warning screen, hold OK to erase), about).
- Games (R → Play): Three Leaves (track the pebble under swapping leaves), Echo Glow (repeat light sequences,
  from the child stage), and **exercise**: **Pebble Lift** (stop the swinging marker in the green zone to lift an
  acorn, a pebble, a river stone on a twig barbell; zone shrinks each lift) and **River Dance** (12 notes L/M/R
  glide into a ring, press the matching button; the pet dances on the beat). A workout also costs Fullness 4,
  Clean 4, Energy 5 extra, and gives Health +3 for the first 2 workouts a day; personal bests saved (schema 6).
- Motion: tilt → it rolls; shake → dizzy (Joy -5, floor 30); face-down 4 s → bed; **Rock-to-sleep (M5b):** Menu → Bed (or Tired bubble) opens the cozy Rock-to-sleep scene — gently rock the board side-to-side (or tap RIGHT "Rock" rhythmically on a desk) to fill the drowsiness meter for a once-per-day cozy bonus (Calm +1, Bond +2, Dew +1), or tap MIDDLE "Tuck" to put it straight to bed immediately. Needs Settings → Motion setup once for IMU gestures.
- Kindness: never dies; Dormant (leaf blanket) revived by 3 gentle actions; Sniffles cured by tea + rest.
- **Elder + graduation (M8a):** after 10 adult days Brightstone/Cobble becomes an **Elder** (own art, needs food a bit less). After 5 Elder days it may ask to graduate downriver ("not yet" asks again after 3 days). The next Dewstone inherits 2 glow-motif steps **and its strongest trait**. Journal line keeps the adult form.
- **Second branching axis (M8b):** attentive pets now branch into **Brightstone** (balanced), **Skimmer** (play-heavy, thin skipping stone), or **Driftle** (calm/routine-heavy, tranquil loaf); uneven care yields **Cobble**. Child dreams of its exact leaning adult; all 4 evolve to Elder after 10 days keeping `adultForm`.
- **Drip Catch (M5b) & Stone Skip:** Drip Catch is a 30-second tilt/button mini-game (`dripBest`); **Stone Skip** is a 3-throw timing game across the river with shifting breeze and parabolic water-ring skips (6+ total skips wins, nudges Calm +1, personal best saved in `skipBest`, schema 10).
- **Dew & Shop (M8d) + extra souvenir sources (M8c):** Dew earned from answering calls, routine check-ins, games, and tilting/rolling (cap 30/day); spent in Menu → Shop on **River Berries** (special treat in Pantry), 3 unlockable **riverbank palettes** (Dawn Mist, Autumn Gold, Moonlit Cove), and **Mystery Pebbles** (souvenirs). Souvenirs also drop on Adult and Elder milestones, and Dew/themes/souvenirs/berries carry across graduation.
- **Seasons & Weather:** calendar-driven seasons (`Spring`, `Summer`, `Autumn`, `Winter`) and deterministic 4-hour weather blocks (`Clear`, `Mist`, `Rain`, `Storm`, `Snow`) via throwaway `Pcg32` (never mutates `s.rngState`, zero save-schema bump). Layered `gfx::envPalette()` tints compose with all 4 shop themes and night mode, plus two-layer 80×48 stage particles, subtle lightning sky-lift + soft `led::Pattern::StormPulse`, and kindness-first gameplay hooks (fresh raindrops & cozy reading in Rain/Storm, storm comfort nuzzle, snow-dust puff on tilt/brush/shake). Shown on Status → Life.
- **Wandering off (M8c):** Dormant for 48 h while powered → it goes exploring and leaves a note on the stone. The same 3 gentle actions call it home; it brings one of 8 souvenirs (river glass, snail shell, heron feather, ...). Journal shows the souvenir collection.
- **Personality (M6):** 5 traits (curious, playful, shy, foodie = hungry-hearted, calm); every pet hatches with a leaning, care nudges them (meals → foodie, games → playful, nuzzles → less shy, bed → calm, long neglect → shy). The dominant trait (≥ 60) shifts one decay rate by 10 %, sets a favourite food (+5 Joy, "its favourite!") and favourite game (+5 Joy), and plays its own idle moment every 8 s. Chronotype (early bird / night owl) from the check-in hours. Status has 4 pages: Needs, Life, Personality, Journal (past send-offs).
- Saves to flash (A/B), survives unplugging/reflashing; time while unplugged is NOT simulated.
- Clock: **never asked after a reset** (user): kept in RTC memory + NVS `clk/e` every 10 min, restored at boot
  as approximate "~" (verified: ~15 s behind after a reset). Asked only on a brand-new board. Settings → Clock
  or **WiFi NTP** (at boot and daily; untested on the user's network) make it exact.
- State overlays (Art D): mud spots by Clean (<60/<40/<20), dust + smell (<20), sniffle drip (sick), tummy
  rumble (hungry), "..." (bored), sweat beads (1 min after a workout), leaf note + rolled trail (exploring).
  The fever blush sprite exists but is unused (world bible: no blush cheeks).
- Top strip: time ("~" approx) and date dd.mm. on the left, name on the right beside the mood dot. Life page: age + hatch date dd.mm.yyyy.
  Clock screen: hour, minute, day, month, year.
- Screen sleeps after 30 s without activity (presses, tilting, reactions). LED pulses softly for needs / sick while the screen is off.

## 5. Rule decisions made during implementation (all documented in PLAN.md "Progress")
- Joy does not fall while asleep (needed for contract 3: fed 3x + brushed 1x never gets sick).
- Nuzzle gives Joy only for the first 5 nuzzles a day (no spamming).
- Workouts: Clean -10 (dance) / -6 (lift).
- Timing games (user, 2026-12-13/17): presses count on button-DOWN (not release). Lift: swing
  1.7/1.45/1.2 s, green zone ±14/11/8 % around 65 %. Dance: 12 notes, beat 780 ms (900 Pebbling), ±300 ms
  window, win at half.
- Bedtime (19:00-07:00 quiet hours) decays at 3/8 rate so a 12 h night costs what a 9.5 h night did.
- Bed rest lasts at least 30 min; Energy 0 forces a nap in the same minute.
- First `advanceTo()` on an unanchored pet just anchors (no 72 h catch-up).

## 6. Serial console (115200, `help`)
`stat`, `set full|joy|clean|energy|health|bond|sick|dormant|wander|stage|adultdays <v>` (stage 5 = Elder), `warp <min>`,
`heap`, `time <epoch>`, `led on|need|sick|off`, `save`, `save dump`, `hatch`, `reset` (erases the pet!),
`imu`, `wifi <ssid> <pass>`, `ntp`, `weather [clear|mist|rain|storm|snow|auto]`, `season [spring|summer|autumn|winter|auto]`,
**test driving:** `btn l|m|r [long|hold|release]` (virtual buttons), `go home|bed|lift|dance|drip|skip|echo|leaves|status|settings`, `rng <seed>`,
`do nuzzle|brush|tea|cracker|rain|bed`, `shot` (framebuffer dump).

**On-board test driver:** `python firmware/tools/drive.py [--reset] "cmd" wait:500 shot:name ...` sends console
commands over COM4 and saves 3x PNG screenshots to `firmware/tools/shots/`. Example screenshots from the
2026-12-12 on-board test run are in `docs/shots/`.

## 7. Known gaps / next steps (in suggested order)
1. **On-board test run 2026-12-12 (via drive.py, all OK):** wake, feeding + chew, Pebble Lift (stats), River Dance
   (stats), wandering + souvenir, Elder, Status pages, Echo, Leaves, bedtime tuck. Fixed: overflowing status
   texts, z's while away, cut-off toast. The pet was then **reset to a fresh Dewstone** (user request).
   Still user-only: WiFi setup + NTP, Motion setup + gestures, real button feel.
3. **Battery (M4/M7):** light/deep sleep and VBAT reading. Blocked by the always-on backlight
   (it drains the battery); needs a hardware mod (transistor on the backlight from GPIO27) or acceptance.
4. Originality: the friend silhouette test + reverse image search (user task, now including the Elder).
10. ~~Elder art uses existing palette entries (no true silver)~~ — **Done:** `gfx::creatureTint()` overrides creature bank indices 3..8 with a cool river-silver ramp for Elder (composing with sick tint).
7. Code health: `src/ui/` is modularized (`<= 380` lines/file), `lib/pet_core` is split into focused modules, and `lib/pet_games` holds pure mini-game engines.
8. Save format: any new field → bump `pet::kSaveSchema` in `lib/pet_core/src/pet_save.h/.cpp` (and update `th::sameState()` + `test_save_codec.cpp`), gating migrations like schemas 2-8.
9. ~~M6 leftovers: original 5x7 font~~ — **Done:** original 5×7 rounded bitmap font in `src/hal/font5x7.h` blitted directly into `display::fb` (LovyanGFX `textSpr` removed).

## 8. Gotchas
- Never call `Wire.begin()`/`SPI.begin()` without explicit pins (core defaults collide with our pins).
- Don't use `ledcWriteTone`; don't put the panel to sleep (white screen).
- The board sometimes drops off USB (loose cable?) — check `pio device list` before flashing.
- Opening the serial port with DTR/RTS low does not reset the board; the helper resets via RTS.
- `pet.tick()` doesn't move `lastSimEpoch`; use `advanceTo()` (console `warp` uses `tick()` on purpose).
