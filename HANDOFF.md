# Pebblit — project status and handoff (2026-12-24)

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
- **Batch 2 (Teen, IMU toys, beds/Memories, Phone portal) specs + review amendments:** [docs/superpowers/BATCH2_HANDOFF.md](docs/superpowers/BATCH2_HANDOFF.md).
- **Feature 5 (home-network portal, saved networks, pairing security) spec + review amendments:** [docs/superpowers/FEATURE5_HOME_WIFI_SPEC.md](docs/superpowers/FEATURE5_HOME_WIFI_SPEC.md).
- **Feature 5b (sealed portal: QR pairing key, encrypted + signed requests/responses) spec + reviews:** [docs/superpowers/FEATURE5B_SEALED_PORTAL_SPEC.md](docs/superpowers/FEATURE5B_SEALED_PORTAL_SPEC.md).
- **Feature 6 (OTA firmware updates: A/B slots, rollback-safe boot, sealed upload, Hold OK install) spec, draft, not implemented:** [docs/superpowers/FEATURE6_OTA_SPEC.md](docs/superpowers/FEATURE6_OTA_SPEC.md).
- **Feature 7 (Friends: visits of 2-4 boards over ESP-NOW, the leaf supper and games together) spec + reviews + "As built". Built and tried on bare ESP32-S3 boards, not yet on a Pebblit with its display:** [docs/superpowers/FEATURE7_FRIEND_VISITS_SPEC.md](docs/superpowers/FEATURE7_FRIEND_VISITS_SPEC.md), plan: [docs/superpowers/plans/2026-12-23-friend-visits.md](docs/superpowers/plans/2026-12-23-friend-visits.md). **What is done, on which branch, and how to go on: [docs/superpowers/FEATURE7_PROGRESS.md](docs/superpowers/FEATURE7_PROGRESS.md).**
- **Git:** local repo in this folder, every milestone committed (`git log --oneline`).

## 1. Build, flash, test

Tools: PlatformIO at `%USERPROFILE%\.platformio\penv\Scripts\pio.exe` (platform `espressif32@9.0.0`
= Arduino-ESP32 4.0.0 / ESP-IDF 6.1.1, pinned). Host gcc (WinLibs) is on the user PATH for native tests.

```powershell
cd D:\Work\Coding\pebblit\firmware
pio run -e ttgo                                # build
pio run -e ttgo -t upload --upload-port COM4   # flash (board = CP210x on COM4)
pio test -e native                             # all unit tests on the PC (contracts, core, games, gestures, motion, party, rules). On the board: pio test -e ttgo, without party (too big)
node tools/portal_js_test.mjs                  # phone-portal page script (38 checks, same vectors as C++/Python)
node tools/portal_page_test.mjs [<URL>]        # page glue on a fake DOM (52 checks; + typed key on the live board)
python tools/portal_client.py <URL>            # sealed-portal end-to-end test against the board (console `portal` prints the URL)
python tools/qr_check.py tools/shots/<x>.png   # decode + verify a QR from a drive.py screenshot
pio device monitor                             # serial console 115200 (type: help)
powershell -ExecutionPolicy Bypass -File tools/gate.ps1   # all checks of AGENTS.md side by side; the unit tests in two lanes
C:/Python314/python tools/gen_art.py           # regenerate all art -> src/gen/art.*, art/preview.png
```
**Manual:** edit [MANUAL.md](MANUAL.md) and its print twin [docs/manual/manual.html](docs/manual/manual.html) together, then print
the HTML to `Pebblit_Manual.pdf` (A5 from its CSS; keep it at 16 pages so it folds into a booklet) with headless Edge, from the
repo root. Use a fresh `--user-data-dir` and wait for the process: otherwise Edge can exit without writing anything.
```powershell
$edge = "${env:ProgramFiles(x86)}\Microsoft\Edge\Application\msedge.exe"; $prof = Join-Path $env:TEMP ("pe_" + (Get-Random))
$url = "file:///" + ($PWD.Path -replace '\\','/') + "/docs/manual/manual.html"
Start-Process $edge -Wait -ArgumentList @('--headless','--disable-gpu','--no-pdf-header-footer',"--user-data-dir=$prof","--print-to-pdf=$PWD\Pebblit_Manual.pdf",$url)
```
Build output lives in `%USERPROFILE%\.pio-ws\pebblit` (short path: avoids the Windows 260-char limit).

Other projects in the repo: `board_test/` (hardware test sketch, Adafruit lib), `blink_test/`
(LED-only sanity sketch), `pin_probe/` (backlight/pin probe sketch), and two for Friends on a bare ESP32-S3 (no panel, buttons or sensors):
- `headless/`: the whole firmware; only `board_pins.h` and the buttons are replaced. `python headless/party.py PORT OUTDIR "SECONDS command" ...`
  presses the keys by the clock and saves `log.txt`, the screens and `sheet.png`.
- `peer_test/`: the session, the supper and the radio code with a scripted friend that also plays the games, and a bench for the radio.
  Commands: `friend <0-2> [leaf]`, `friend off`, `leave`, `back`, `mute <s>`, `sick`, `well`, `old`, `rules`, `table`, `offer <game>`, `play`, `watch`,
  `skill <0-100>`; `open`, `close`, `cycle [n]`, `ping [s] [random|fixed|listen]`, `stats`, `restart`. `table.py` drives several boards on
  one clock, `bench.py` sends one command to several boards. All three scripts need pyserial (PlatformIO's own Python has it).

## 2. Hardware facts that matter (all verified)
| Thing | Fact |
|---|---|
| Display | ST7735, `Panel_ST7735S` in LovyanGFX 1.3.1, **BGR**, no invert, RAM 132x162 with **offset col 2 / row 1**; clear the whole RAM at init |
| SPI | **26.67 MHz** (40 MHz glitches). Full frame push ~13 ms (12.5-13.1 ms measured; SPI-bound). **CPU 80 MHz** (cooler; games hold 25 fps at 72-82 % busy; `perf`, docs/hw_findings.md) |
| Backlight | **wired always-on**, not controllable (GPIO27 and 6 free pins tried). "Screen off" = paint black (a sleeping TN panel shows white) |
| Buttons | LEFT 35, MIDDLE 34, RIGHT 39, active-low, input-only |
| LED | GPIO22 (LEDC ch2), the only "notification" light |
| Speaker | **removed by the user** → no sound anywhere; GPIO25 kept INPUT_PULLDOWN |
| IMU | MPU9250 0x68 on SDA 19 / SCL 18; accel + die temperature (console `temp`), gyro off, AK8963 powered down |
| SD | HSPI CS13 MOSI15 SCK14 MISO2 (unused) |
| Flash | 4 MB, DIO mode (TFT RST is on GPIO9). Partitions `huge_app.csv` (3 MB app, no OTA); NVS at 0x9000 |
| Pins map | `firmware/include/board_pins.h` is the single source of truth |

## 3. Code map (firmware/)
| Path | What |
|---|---|
| `lib/pet_core/src/pet.h, pet_{time,sim,care,life,forms,calendar,save,restore}.cpp` | **All game rules & save codec**, pure C++17, no Arduino: stats/decay, burrs, naps, bedtime/quiet hours, need calls (seen/answered/unanswered), Sniffles, Dormant/revive, bond, stages (incl. Teen "Shingle") + six adult forms (Brightstone/Skimmer/Driftle/Glint/Puddingstone/Cobble) with perks, Send-off, routine histogram, glow motif, time zone + EU summer time, clock rebase (`onClockStepped`), `pet_save.*` binary codec (schema 14) + hex codec (`toHex`/`fromHex`), `sanitize()` + `Pet::restoreState()` (phone-portal restore) |
| `lib/pet_games/src/*` | **Mini-game logic**, pure C++17, no Arduino: `game_leaves`, `game_echo`, `game_lift`, `game_dance`, `game_drip`, `game_skip`, `game_lamb` + `pet_games.h`; `points.h`, `result_text.*` (points and closing words of a game); `round_bot.*`, `round_player.*`, `crowd_player.*` (the virtual friends really play the games) |
| `lib/pet_core/src/party*` | **Friends (Feature 7)**, pure + tested. Session: `party.h` with `party_host.cpp` / `party_guest.cpp`, `party_wire` (the bytes on the air), `party_lists` (senders, leaves near), `party_round` (a shared game). A whole visit from the menu item until the way home: `friend_visit.h` (it opens the radio, starts my games, pays the supper, says what is read and what the keys do), with `friend_visit_words.cpp`; the board and its radio are two interfaces there. Screen without drawing: `party_page` (words and keys), `party_text` (every text), `party_life` (when a press counts, going home by itself), `party_news`, `party_moves`, `party_layout`, `glow_motif.h` (which colour of its glow pattern a pet shows at a given time). Virtual friends and tests: `party_air` (simulated radio), `party_friend`, `party_crowd`, `party_command` (the console words) |
| `lib/pet_core/src/supper*`, `round_show.*`, `pals.*`, `spsc_ring.h`, `name_rules.h` | The leaf supper: `supper` (rules), `supper_pay` (once per day of the pet: stamp first, then the pet), `supper_show` (words, keys, movements); the same for a shared game in `round_show`; the stamp of the last paid supper; the ring between the radio callback and the loop; what a name may hold |
| `lib/pet_core/src/wifi_list.*`, `portal_auth.*` | Saved WiFi list (≤ 5, most recent first, strongest-pick, NVS blob codec, resync back-off) and phone-portal Host/Origin checks, pure + tested |
| `lib/pet_core/src/sha256.*`, `seal.*`, `pair_key.*`, `web_text.*` | Feature 5b: SHA-256/HMAC, the sealed portal protocol (protocol spec at the top of `seal.h`), pairing-key base32 + QR payloads, form decoding / HTML escaping / base64; pure + tested (FIPS/RFC vectors + golden vectors shared with the page script and `tools/seal_ref.py`) |
| `lib/pet_core/src/gestures.*` | Button gestures (short/long/repeat/nuzzle) from debounced levels |
| `lib/pet_core/src/home_keys.h` | What each button does on Home, also while the pet is Dormant or exploring; pure + tested (`test_gestures`) |
| `lib/pet_core/src/visitors.*`, `http_head.*` | Riverbank visitors by local time; HTTP request-head parser for the portal gate |
| `lib/pet_core/src/save_timer.h` | When to write the pet to flash (`SaveTimer`: routine / soon / now, game hold, retry wait), pure + tested |
| `lib/pet_core/src/imu_power.h` | IMU sleep/wake commands (`ImuPower`: a wake counts only once the settings are in; repeat until acknowledged: every 250 ms, sleep slowing to 30 s; 35 ms settle; 250 ms pause after 3 failed reads in a row), pure + tested |
| `lib/pet_core/src/time_math.h`, `motion_math.h`, `pet_interfaces.h`, `pet_internal.h` | Wrap-safe ms deadlines, vector maths, IRng/clock interfaces, shared core internals |
| `lib/pet_core/src/motion.*`, `motion_tap.cpp` | Accelerometer gestures: tilt (lean), shake, face-down (4 s), `RockDetector` (gentle 0.4–1.5 Hz rock-to-sleep + desk button fallback), `DoubleTap` (pat-pat) and `TossCatch` |
| `lib/pet_core/src/pcg32.*` | Deterministic RNG |
| `test/test_*` | Unity tests: contracts, core (save codec, save timer, restore, time math, seal, WiFi list/auth, HTTP head, web text), games, gestures, motion, rules, party (sessions of 2-4 boards over the simulated radio, supper, rounds, texts, console) |
| `src/main.cpp` | Boot: pins, display, load save, clock, `app::begin`, serial console |
| `src/ui/*` | Modularized UI & scenes (`app.cpp`/`app.h`, `ui_internal.h`, `chrome`, `weather_fx`, `moments_view`, `stage_view`, `motion_net`, `scenes_{care,bed,games,games_river,setup,shop,status}`, `scene_lamb`, `visitors_view`, `scene_portal`, `portal` (session + security gate) + `portal_http` + `portal_internal.h` + `portal_seal` (sealed responses) + `portal_routes` + `portal_page` + `portal_script` (page JS, twin of `seal.*`), `console`, `console_world` (console `weather`/`season`/`moment`), `frame_stats` (console `perf`); Friends: `scene_party` (keys and picture), `party_board` (what a visit asks of the pet, the save, the scenes and the games), `party_radio` (real radio or virtual friends), the drawing in `party_view` + `party_supper_view` + `party_round_view` with `party_view_parts.h` (shared parts and colours), `console_party`): Home, Carousel, Pantry, Brush, Read, Bed (Rock-to-sleep), Mend, Status, Settings, Shop, Clock set, Name, Hatch, Play picker + 7 games, Send-off, Motion setup, WiFi & phone portal, Friends; animations; mood dot; LED policy; save policy; console commands |
| `src/ui/gfx.*` | 8bpp framebuffer drawing: 4bpp sprite blitter (2x), clip, ellipse, LUT night/sick tints |
| `src/hal/display_lgfx.cpp` | LovyanGFX panel, own framebuffer → LUT → DMA strips, direct fb text via original 5×7 font (`src/hal/font5x7.h`) |
| `src/hal/save.*` | NVS A/B pet record, CRC32, **schema 14** (schemas 1-13 migrate; 9 = rotateMode 0/1/2, 10 = `skipBest`, 11 = `bedStyle`/`ownedBeds`/`weatherSeenMask`/`seasonSeenMask`, 12 = `lambBest`, 13 = `ledger.lowSamples` + Stage values 9 Glint / 10 Puddingstone, 14 = `formsRaised` + `settings.momentYear`/`momentMask`; older firmware rejects a newer record, so a downgrade needs a backup restore), `past` send-off lines; `pals` = the pet's day of the last paid supper, a key of its own (no schema change); boot load runs `pet::sanitize()` |
| `src/hal/net*.cpp` | `net.cpp`: state (every start is a CAS from Idle), time sync task (scan → strongest saved network → NTP, radio off), `WiFi.persistent(false)`; `net_creds.cpp`: saved networks as one NVS blob `wifiL` (migrates old `wifiS`/`wifiP`, erases the driver's copy); `net_portal.cpp`: portal link — home mode (async scan + join, mDNS `pebblit.local`) or direct mode (WPA2 AP `Pebblit-portal` + captive DNS), routes installed by the UI; `net_party.cpp`: ESP-NOW broadcasts on channel 1 while Friends is open (`State::Party`), never joined to a network; a running time sync gives way and is owed (`syncOwed()`). `startSync()` returns false when the radio is taken or no network is saved |
| `src/hal/imu.*` | MPU9250 driver (accel, die temperature) + `imucal` (axis mapping) in NVS |
| `src/hal/display.h`, `led.cpp` + `mood_light.h`, `buttons.*`, `backlight.*` | Display interface, LED patterns behind the `MoodLight` interface, debounced buttons, backlight (no-op on this board) |
| `src/gen/art.*` | **Generated** sprites + palette (do not edit by hand; edit `tools/gen_art.py`) |
| `art/preview.png` | Picture of every sprite/scene; `art/PROVENANCE.txt` (all art made from scratch by Claude) |

## 4. What works today (v0.9 "desk pet on USB")
- Dewstone hatch: waits for Nudge/Listen/Wait (user likes that), then ~4 min with a countdown; hold Wait (R) = Settings → name picker (or `[phone]`: the name typed on the portal page; `Pet::needsName()` brings the picker back until a name is given, `giveName()` works once per pet, no renaming) → Pebbling (24 h lived) → Pebblit child (48 h) → **Shingle** teen (48 h) → adult
  **Brightstone** (attentive) or **Cobble** (uneven) with an evolution flash; the child dreams of the teen, the teen dreams of its leaning adult form.
- Home: need bubble (priority sick > hungry > tired > burrs > bored, "+" when more), mood dot +
  glow-seam colour/pulse, posture by mood, burrs in the fluff, night palette in quiet hours.
- Buttons on Home: L click = Look (quick peek at meters, click again or 4 s hides), hold L = nuzzle, M = act on the bubble or "Hi!",
  R = menu, hold R = screen off (also while Dormant or exploring). **While asleep R opens a quiet menu (Status and Settings only)** and never asks to
  wake it (user, 2026-12-13); waking is M ("Wake"). Friends is not in it either (user, 2026-12-25): a visit needs it awake.
- Care & Menu: Pantry (cracker / rain drop / River Berry), Brush (alternate L/R), Play, Read, Bed, Mend (tea),
  Status (7 pages: Needs, Life, Personality, Journal, Souvenirs, Memories, Forms), Settings (clock, time zone, summer time, quiet hours,
  pause, **WiFi & phone**, sync time, motion setup, Rotate 180, **Reset pet** (own warning screen, hold OK to erase),
  about), Shop, Friends.
- **Friends (Feature 7, 2026-12-24):** Menu → Friends opens the radio, finds or sets a leaf, and seats 2-4 pets around it; one board keeps the
  table, and another one takes over when it goes. The **leaf supper**: everyone brings a dish, a friend fills your plate, thanks, lights, card. The
  first one per day of the pet's own life (1440 lived minutes) pays Joy +8, Bond +2, Dew +3 (inside the daily 16), Shy -1; a sick pet gets
  tea. **Games together:** the seven games with one shared round and one shared goal, paid by the same `payGame()` as alone. Nothing a friend
  sends can open the radio, start a game or pay twice. `Pet::keepCompany()` holds bedtime, naps and calls off during the visit. Texts and
  keys for the player: MANUAL.md section 10.
- Games (R → Play): Three Leaves (track the pebble under swapping leaves), Echo Glow (repeat light sequences,
  from the child stage), and **exercise**: **Pebble Lift** (30 s: stop the swinging marker in the green zone as many times as you can;
  the twig barbell carries an acorn, then a pebble from 5 lifts and a river stone from 12, each faster with a smaller zone; 12 lifts win) and **River Dance** (12 notes L/M/R
  glide into a ring, press the matching button; the pet dances on the beat). A workout also costs Fullness 4,
  Clean 6 (Lift) / 10 (Dance), Energy 5 extra, and gives Health +3 for the first 2 workouts a day; personal bests saved (schema 6).
- Motion: tilt → it rolls; shake → dizzy (Joy -5, floor 30); face-down 4 s → bed; **Rock-to-sleep (M5b):** Menu → Bed (or Tired bubble) opens the cozy Rock-to-sleep scene — gently rock the board side-to-side (or tap RIGHT "Rock" rhythmically on a desk) to fill the drowsiness meter for a once-per-day cozy bonus (Calm +1, Bond +2, Dew +1), or tap MIDDLE "Tuck" to put it straight to bed immediately. Needs Settings → Motion setup once for tilt, face-down and rocking (pat-pat and toss & catch work without it).
- **Visitors, shelf, shop (2026-12-18):** pet_core `visitors.h` (sheep/river dino by local time, 30-min slots, first 12 min, 08-20 h), `Pet::greetVisitor` (Joy +2, Curious +1, first gift: wool tuft / fossil track = souvenirs 9/8), UI `visitors_view.cpp` (Hi! greets once per visit; console `visit sheep|dino|none|auto`). Souvenirs are 10 with sv_* art (Status page 5 shelf, phone card as inline SVG). Dew Shop is a short top list + Themes/Beds lists; Wool Bed (40 dew). Console `set souvenirs|beds <mask>`.
- **IMU toys (Batch 2):** **double-tap** the case ("pat pat", any side or angle, no Motion setup) = a nuzzle with a hop (also counts as a gentle action for Dormant; console `do pat`; detector in `motion_tap.cpp`: a knock = the jolt from rest rising >= 400 mg in one sample, the case still for 150 ms before the first knock, echoes within 110 ms ignored, the second knock within 300 ms and at least a third as firm, no third for 450 ms; tuned from traces on the board; console `taplog on` prints every decision); **toss & catch** (short free fall, then a firm catch) = a playful splash (Joy +2, Playful +1, 5/day, never harmful); rolling into a bank makes a small water ripple.
- **Beds & Memories (Batch 2, schema 11):** the Shop sells **Driftwood** (20 Dew) and **Flat Fern** (30 Dew) beds besides the Moss Bed (Wool Bed, 40 Dew, came with the visitors); Status page 6 **Memories** shows game bests, seasons seen (x/4) and weather seen (x/5); beds carry across graduation.
- **WiFi & phone portal (Batch 2 + Feature 5):** Settings → WiFi & phone joins the strongest saved network (≤ 5 saved) and shows `http://<IP>` / `pebblit.local`, or falls back to (or with L switches to) a WPA2 access point `Pebblit-portal` (PIN on screen). Feature 5b: the screen shows a QR code `http://<IP>/#<80-bit key>` (the fragment never leaves the phone) and the key as text; `GET /` is a data-free shell (CSP pins its script/style by hash) and every data request is `POST /x`, encrypted + MACed with the key (HMAC-SHA256 only; replay counter with 409 resync; wrong key → 401 + device toast, no lockout). Host checked on all routes, Origin on POSTs; all non-GET bodies go through one gate that drops bad clients before reading. The page manages saved networks (add / forget). Pages: an offline Field Journal at 192.168.4.1 (stats, Warmth, traits, riverbank, Memories, Journal) and a backup card: download `pebblit.pblt` or copy the hex text; restore by upload/paste, then **hold OK on the device** to confirm (two-step). The board keeps its own Settings and Journal; the backup's age is not simulated. Closes after 5 idle minutes (15 min hard cap) or with M.
- Kindness: never dies; Dormant (leaf blanket) revived by 3 gentle actions; Sniffles cured by tea + rest.
- **Elder + graduation (M8a):** after 10 adult days any adult becomes an **Elder** (own art, needs food a bit less). After 5 Elder days it may ask to graduate downriver ("not yet" asks again after 3 days). The next Dewstone inherits 2 glow-motif steps **and its strongest trait**. Journal line keeps the adult form.
- **Six adult forms (M8b, tuned + Glint/Puddingstone 2026-12-19):** `Pet::leaningAdult()`: not attentive (< 3/4 calls answered, meter mean < 45, or > 1 in 10 hourly samples sick/low = `ledger.lowSamples`) → **Cobble**; else the leading trait of Playful / Calm / Curious / Foodie at ≥ 70 and ≥ 6 ahead of the next → **Skimmer** / **Driftle** / **Glint** / **Puddingstone**; else **Brightstone**. Foodie grows from treats and crackers eaten at Fullness ≥ 60 (a needed meal no longer counts); the first bedtime of the day (tuck or rock) gives Calm +4, later ones +1. Tuned 2026-12-19 with throwaway player-profile runs (7 owner types x 24 seeds, built on the contracts harness, not committed); the contract `contract_all_six_adults` pins one owner per trait-led form. **Perks** (`Pet::perkForm()`, an Elder keeps its adult's): Brightstone +1 Dew per answered wish, Skimmer +1 Dew per game and favourite game Stone Skip, Driftle +25 % energy in Bed, Glint +1 Dew from Read, Puddingstone +4 Joy per cracker, Cobble burr events -18 instead of -20. Child dreams of the Teen, the Teen of its exact leaning adult; all evolve to Elder after 10 days keeping `adultForm`. Art: `kForms[8]` Glint, `kForms[9]` Puddingstone.
- **Forms collection & calendar moments (schema 14, 2026-12-20):** `PetState::formsRaised` (bit i = `pet::kAdultForms[i]`: Brightstone, Skimmer, Driftle, Glint, Puddingstone, Cobble; append-only) is set by `Pet::raiseForm` when a Teen grows up; bit 7 = the 6/6 gift paid: `Pet::giveAllFormsGift` pays `kAllFormsDew` (+30, outside the daily cap) once ever, also when the collection is completed by seeding (called after the boot load and a phone restore). `sanitize` always adds the current adult (seeds old saves, never pays); `save::mergeJournalForms` adds forms named in the Journal at boot and after a phone restore; `restoreState` ORs the board's collection in (a restore only adds, like the board-owned moment record). Send-off keeps it via pure `pet::graduatedState` (the whole keep-list, tested). Status page 7 Forms (`go forms`), Personality "likes <game> best" (`pet::gameName`), portal Forms card. **Calendar moments** (`pet_calendar.cpp`, UI `moments_view.cpp`): six fixed local dates (21.12., 24.12., 31.12., 20.3., 21.6., 23.9.), moment day 06:00-05:59, Known clock only; `Pet::celebrateMoment()` gives each gift once a year via `settings.momentYear`/`momentMask` (per board: survives send-off and restore; a clock set back a year gives nothing, but `onClockStepped` back below `momentYear` clears the record so a clock set a year ahead by mistake and corrected does not block this year). Stars, moon and fireflies are skipped in rain and storm; the moon sits left of the dream bubble. A found souvenir's toast now waits on Home until the toast on screen ("grew into X!") has run out, instead of replacing it within a second or being dropped off Home. The UI checks every 2 s on Home with the screen on and no toast/reaction: toast, Happy, glow motif, one LED blink outside quiet hours. Scene touches are drawn from primitives and existing sparkles (no new art).
- **Drip Catch (M5b) & Stone Skip:** Drip Catch is a 30-second tilt/button mini-game (`dripBest`); **Stone Skip** is a 3-throw timing game across the river with shifting breeze and parabolic water-ring skips (6+ total skips wins, nudges Calm +1, personal best saved in `skipBest`, schema 10). **Lamb Crossing** (`game_lamb.*`, `scene_lamb.cpp`): 5 bobbing stepping stones, 45 s, 2 crossings win, Calm +1, `lambBest` (schema 12); console `go lamb`.
- **Dew & Shop (M8d) + extra souvenir sources (M8c):** Dew earned from answering calls, routine check-ins, games, Read, Rock-to-sleep, Rain/Storm raindrops, Snow puffs, and tilting/rolling (cap 16/day, `kDewDailyCap = 16`); spent in Menu → Shop on **River Berries** (special treat in Pantry), 3 unlockable **riverbank palettes** (Dawn Mist, Autumn Gold, Moonlit Cove), and **Mystery Pebbles** (souvenirs). Souvenirs also drop on Adult and Elder milestones, and Dew/themes/souvenirs/berries carry across graduation.
- **Seasons & Weather:** calendar-driven seasons (`Spring`, `Summer`, `Autumn`, `Winter`) and deterministic 4-hour weather blocks (`Clear`, `Mist`, `Rain`, `Storm`, `Snow`) via throwaway `Pcg32` (never mutates `s.rngState`, zero save-schema bump). Layered `gfx::envPalette()` tints compose with all 4 shop themes and night mode, plus two-layer 80×48 stage particles, subtle lightning sky-lift + soft `led::Pattern::StormPulse`, and kindness-first gameplay hooks (fresh raindrops & cozy reading in Rain/Storm, storm comfort nuzzle, snow-dust puff on tilt/brush/shake). Shown on Status → Life.
- **Wandering off (M8c):** Dormant for 16 h (`kWanderAfterMin = 16 * 60`) while powered → it goes exploring and leaves a note on the stone. The same 3 gentle actions call it home; it brings one of 8 souvenirs (river glass, snail shell, heron feather, ...). Journal shows the souvenir collection.
- **Personality (M6):** 5 traits (curious, playful, shy, foodie = hungry-hearted, calm); every pet hatches with a leaning, care nudges them (meals → foodie, games → playful, nuzzles → less shy, bed → calm, long neglect → shy). The dominant trait (≥ 60) shifts one decay rate by 10 %, sets a favourite food (+5 Joy, "its favourite!") and favourite game (+5 Joy), and plays its own idle moment every 8 s. Chronotype (early bird / night owl) from the check-in hours. Status has 6 pages: Needs, Life, Personality, Journal (past send-offs), Souvenirs, Memories.
- Saves to flash (A/B), survives unplugging/reflashing; time while unplugged is NOT simulated. When (`pet::SaveTimer`): care reactions (feeding, tea, bed, ...), game results, purchases, souvenirs, settings and life events at once; small gestures (pat, brush, toss, shake, snow puff), tilt Dew, check-ins, a visitor's hello, missed calls, a nap ended by a button and first-seen seasons/weather after 10 s; ordinary minute ticks every 10 min (a power cut loses at most ~10 min of them, 12 in a game; the boot clock guess is never simulated); a failed write is retried after 30 s. The screen turning off and console `save` always write at once (`save` prints `save FAILED` if it did not work). A flash write can freeze a frame, so during a game only the "at once" kind is written; the others wait for the round to end, at most 2 min.
- Clock: **never asked after a reset** (user): kept in RTC memory + NVS `clk/e` every 10 min, restored at boot
  as approximate "~". The Reset button counts as a power-on and clears RTC memory (verified 2026-12-22), so like a replug it uses the
  flash mark: within ~10 min. Only a software restart keeps the exact time. Asked only on a brand-new board. Settings → Clock
  or **WiFi NTP** (at boot and daily; verified working on the user's network) make it exact.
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
- Timing games (user, 2026-12-13/17): presses count on button-DOWN (not release). Lift (timed since 2026-12-19): 30 s, swing
  1.7/1.45/1.2 s and green zone ±14/11/8 % around 65 % for acorn / pebble (5+ lifts) / river stone (12+), a lift poses 0.6 s,
  a miss wobbles 1 s, 12 lifts win; MIDDLE long quits only before the first lift; `liftBest` now counts lifts in 30 s (older bests of 0-3 are simply beaten). Dance: 12 notes, beat 780 ms (900 Pebbling), ±300 ms
  window, win at half.
- Bedtime (19:00-07:00 quiet hours) decays at 3/8 rate so a 12 h night costs what a 9.5 h night did.
- Bed rest lasts at least 30 min; Energy 0 forces a nap in the same minute.
- First `advanceTo()` on an unanchored pet just anchors (no 72 h catch-up).

## 6. Serial console (115200, `help`)
`stat`, `set full|joy|clean|energy|health|bond|dew|sick|dormant|wander|stage|adultdays|bed|beds|souvenirs|forms <v>` (forms = 6-bit mask, 63 = all; stage 5 = Elder, 8 = Teen, 9 = Glint, 10 = Puddingstone), `warp <min>` (alias `ff`),
`heap`, `perf` (frame timing since the last `perf`: fps, draw/push, late frames, busy share), `time <epoch>`, `led on|need|sick|off`, `save`, `save dump`, `hatch`, `name <letters>` (only a hatched pet without a name; an unnamed one shows the picker instead of Home), `reset` (erases the pet!),
`imu`, `temp` (MPU9250 die temperature: °C and raw; inside the case, no offset; screen must be on), `wifi` (list) / `wifi <ssid> [pass]` / `wifi forget <ssid|all>`, `ntp` (prints "busy" while the portal is open), `portal [open]` (opens WiFi & phone / prints the page URL with the pairing key: USB = physical access), `weather [clear|mist|rain|storm|snow|auto]`, `season [spring|summer|autumn|winter|auto]`, `moment [solstice|feast|yearsend|spring|midsummer|autumn|none|auto|reset]` (scene only, no gift; `reset` clears this year's gifts; the real gift: `time <epoch>` on the date), `go forms`,
**test driving:** `btn l|m|r [long|hold|repeat|release]` (virtual buttons), `go home|bed|lift|dance|drip|skip|lamb|echo|leaves|status|settings|shop`, `rng <seed>`,
`do nuzzle|pat|brush|tea|cracker|rain|read|bed`, `visit sheep|dino|none|auto`, `taplog on|off`, `shot` (framebuffer dump).
**Friends:** `party` or `party stat` (session, signal and loss per friend, supper, round, heap), `party open|set|join|supper|skip|leave|hostgone`, `party sim off|<1-3> [loss %] [air]`
(virtual friends MOSS, FERN, WWWWWWWW, no second board needed; before Friends is opened; `air` = with the real radio on), `party table full|two|four`, `party offer <game>|yes|no`,
`party skill <n> <0-100>`, `party radio busy|fail|ok`, `party stamp clear` (the next supper pays again), `party pay on|off`,
`party friend <n> back|leave|mute <s>|sick|grow|stage <1-10>|name <letters or ->|old|rules|offer <game>|play|watch`; games: `leaves echo lift dance drip skip lamb`.
There is no real `help`: any unknown word prints the (shortened) usage line.

**On-board test driver:** `python firmware/tools/drive.py [--reset] "cmd" wait:500 shot:name ...` sends console
commands over COM4 and saves 3x PNG screenshots to `firmware/tools/shots/`. Example screenshots from the
2026-12-12 on-board test run are in `docs/shots/`. The three `party_render_*.png` there are **not** screenshots: they were rendered on
a PC from the drawing code of Friends, before it ran on a board.

## 7. Known gaps / next steps (in suggested order)
1. **On-board test run 2026-12-12 (via drive.py, all OK):** wake, feeding + chew, Pebble Lift (stats), River Dance
   (stats), wandering + souvenir, Elder, Status pages, Echo, Leaves, bedtime tuck. Fixed: overflowing status
   texts, z's while away, cut-off toast. The pet was then **reset to a fresh Dewstone** (user request).
   WiFi setup + NTP is verified working on the user's network; Motion setup + gestures verified on the board by the user (2026-12-19).
1b. **Phone portal (Feature 5/5b):** scanning the on-screen QRs with a real phone works (user, 2026-12-19). At an angle
   the phone did not recognise the QR (2027-01-01, accepted by the user). Still untried: Direct mode's captive sign-in sheet on
   iOS/Android (smoke 48), and adding a network with a phone. The rest is
   automated (portal_client.py, portal_page_test.mjs, qr_check.py).
1c. **Friends:** tested on the Pebblit on 2026-12-31 and 2027-01-01, also with four boards and for an hour
   (docs/superpowers/PEBBLIT_TEST_RUN.md, figures in docs/hw_findings.md). **Still open:** range and walls (the walk), and at 11 dBm a
   game and an hour with the Pebblit. Open findings: FEATURE7_PROGRESS.md.
1d. **On the Pebblit, with real fingers and a phone:** graduation, hatch and naming (smoke 3, 21, 27).
2. **Battery (M4/M7):** light/deep sleep and VBAT reading. Blocked by the always-on backlight
   (it drains the battery); needs a hardware mod (transistor on the backlight from GPIO27) or acceptance.
3. Originality: the friend silhouette test + reverse image search (user task, now including the Elder).
4. Code health: `src/ui/` is modularized (target ≤ 380 lines/file, all ≤ 450), `lib/pet_core` is split into focused modules, and `lib/pet_games` holds pure mini-game engines.
5. Save format: any new field → bump `pet::kSaveSchema` in `lib/pet_core/src/pet_save.h/.cpp` (and update `th::sameState()` + `test_save_codec.cpp`, plus `sanitize()` in `pet_restore.cpp` if the field indexes anything), gating migrations like schemas 1-11 -> 12.

**Older findings from the review of df9dc1c (2027-01-01), from reading the code, none fixed:**
- `finishRestore()` (scene_portal.cpp) does not clear `grewUp`: a "grew into ..." that still waits would be told for the
  restored pet. The only one of these that can show in normal use.
- Growing up through the console `warp` is not announced: `stepSimulation()` reads the old stage after the command.
- Console `led need` and `led sick` are overwritten by `updateLed()` before they show; `led on` needs the screen on.
- `setScene()` ignores its `nowMs`.
- One line in app.cpp (204) has 121 characters.

## 8. Gotchas
- Never call `Wire.begin()`/`SPI.begin()` without explicit pins (core defaults collide with our pins).
- Don't use `ledcWriteTone`; don't put the panel to sleep (white screen).
- The board sometimes drops off USB (loose cable?) — check `pio device list` before flashing.
- Opening the serial port with DTR/RTS low does not reset the board; the helper resets via RTS.
- `pet.tick()` doesn't move `lastSimEpoch`; use `advanceTo()` (console `warp` uses `tick()` on purpose).
