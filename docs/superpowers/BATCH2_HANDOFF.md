# Pebblit — Batch 2 Status & Feature 4 Handoff

**Last updated:** 2026-12-18  
**Status:** **Batch 2 complete** — Features 1–4 implemented, reviewed and committed on `main`.  
**Verified baseline (after Feature 4):**
- `pio test -d firmware -e native`: **199 / 199 PASSED** (6 suites: `test_contracts`, `test_core`, `test_games`, `test_gestures`, `test_motion`, `test_rules`)
- `pio run -d firmware -e ttgo`: **SUCCESS** (0 warnings; RAM 25.4% / 83,280 B static, Flash 39.6% / 1,246,743 B)
- `pio check -d firmware -e ttgo --fail-on-defect=medium --fail-on-defect=high`: **PASSED** (0 defects)

---

## 1. What Is Already Done & Committed

### Batch 1 (Docs, Refactoring & Hardware Sleep)
- `8519323` — Synced `HANDOFF.md`, `docs/smoke_test.md`, `MANUAL.md`, `README.md`, and archived `docs/superpowers/REFACTORING_HANDOFF.md`.
- `efe3259` — Modularized `firmware/tools/gen_art.py` (2,126 lines) into 14 focused modules under `firmware/tools/art/` (all ≤ 343 lines), verified 100% byte-identical SHA-256 on `art.h`, `art.cpp`, `palette.gpl`, and `preview.png`.
- `17d20a0` — Trimmed all 6 C++ functions > 60 lines (`gfx.cpp`, `app.cpp`, `scenes_care.cpp`, `console.cpp`, `motion.cpp`, `weather_fx.cpp`), split `test_contracts/test_main.cpp`, and extracted pure C++17 `hal::IMoodLight` (`firmware/src/hal/mood_light.h` + `led.cpp`).
- `85d08b1` — Added MPU9250 hardware sleep (`imu::setSleep(bool)`, `PWR_MGMT_1` `0x41` sleep / `0x01` wake + wrap-safe 35 ms non-blocking settle) wired into `sleepScreenNow` / `wakeScreenNow`.

### Batch 2 (Features 1–3 Complete)
- `2c138a2` — **Feature 1: Teen Stage (M8b — `"Shingle"`)**
  - Appended `Stage::Teen = 8` (`kStageCount = 9`), split `kChildMin = 48h` + `kTeenMin = 48h` (Day 5 Adult unchanged), `fullnessPeriod(Teen) = 11`.
  - Added 13 Teen sprites (`kForms[7]` / `kForms[8]` total), Child dreams of Teen, Teen dreams of `leaningAdult()`, updated `world_bible.md`, `originality.md`, `PROVENANCE.txt`, and native tests.
- `a03ae5e` — **Feature 2: IMU Physical Toys**
  - Pure `pet_core` `Motion::DoubleTap` (Tap-to-Nuzzle: calibrated, tilt-agnostic EMA baseline, lateral-dominance guard, 320–1400 mg, 100–500 ms gap, 2 s cooldown, 150 ms button lockout).
  - Pure `pet_core` `Motion::TossCatch` (uncalibrated magnitude `<350 mg` for 120–700 ms + catch `>=1350 mg` within 200 ms, suppresses shake peaks during fall + 400 ms post-catch, 10 s cooldown) → `Pet::tossCatch()` (Joy +2, Playful +1, ephemeral 5/day cap reset in `rollDay()`, never harmful) + `Anim::Splash`.
  - Added bank-bump water splash in `rollStep()` + full positive/negative motion tests.
- `ef44921` — **Feature 3: Shop & Riverbank Depth (Save Schema 10 → 11)**
  - Bumped `kSaveSchema` to `11`, adding `bedStyle`, `ownedBeds`, `weatherSeenMask`, `seasonSeenMask` (carried across graduation, with Schema 1/9/10 migration tests).
  - Added `driftwood_bed` (Bank 0, 20 dew) and `fern_bed` (Bank 1, 30 dew) `46x10` sprites, wired into `Sleep::Bed`, `Sleep::Bedtime`, `Anim::Tuck`, and `Scene::Bed`.
  - Extracted `Scene::Shop` into `firmware/src/ui/scenes_shop.cpp` with typed `ShopRow` enum + 2px scrollbar.
  - Expanded `scenes_status.cpp` to 5 pages: Page 5 `"Memories"` (2×2 mini-game bests + 4 Season pills + 5 Weather pills) + `Pet::recordObservation()` + console `set bed <0|1|2>`.

---

## 2. Feature 4 (done) — original spec, kept for history

### Feature 4: Phone Web Companion (On-Demand WiFi AP Portal) — Critic-Approved Spec

Follow `AGENTS.md` and `docs/clean_code.md` (files ≤ 450 lines, functions ≤ 60 lines, pure C++17 in `pet_core`, zero Arduino headers in `pet_core`, Windows PowerShell 5.1 syntax without `&&`).

#### A. Pure Core (`firmware/lib/pet_core/src/`)
1. **`pet_save.h` & `pet_save.cpp`:**
   - `size_t encodeSaveHex(const PetState& s, char* out, size_t cap);` (lowercase hex + NUL; returns hex char count or `0` on error).
   - `size_t decodeSaveHex(const char* hex, uint8_t* out, size_t cap);` (ignores ASCII whitespace `' '`, `\r`, `\n`, `\t`; rejects empty, odd nibbles, non-hex chars, or overflow).
2. **`pet.h` & `pet_time.cpp`:**
   - `bool Pet::restoreState(const PetState& loaded, uint32_t wallNow);`
   - Reject (`return false`) if `uint8_t(loaded.stage) >= kStageCount`.
   - Sanitize ALL fields across F1–F3:
     - `stage < kStageCount`; if `Elder && !isAdult(adultForm)` → `Stage::Brightstone`; else if `uint8_t(adultForm) >= kStageCount` → `Stage::Dewstone`.
     - `name[sizeof(s.name) - 1] = '\0'`; replace non-printable (`< 32 || > 126`) and HTML-special (`<`, `>`, `&`, `"`, `'`) chars with `' '`.
     - Clamp `full, joy, clean, energy, health, traits[0..4]` to `0..100`; `inheritedTrait <= 5`; `sleep <= Bedtime` (else `Awake`); `settings.clock <= Known`; `settings.rotateMode <= 2`; `quietStartMin/quietEndMin < 1440`; `zoneHours` in `-12..14`.
     - Preserve this board's `prevClock = s.settings.clock`; if `wallNow > 0`, set `s.lastSimEpoch = wallNow` and call `updateTz(wallNow)` (prevents instant 72 h decay shock when restoring an older backup).
     - Clamp `dew <= 9999`, `riverBerry <= 9`, `souvenirs &= (1u << kSouvenirCount) - 1`; `ownedThemes = (ownedThemes & 0x0Fu) | 1u`, `roomTheme` valid & owned else `0`; `ownedBeds = (ownedBeds & ((1u << kBedCount) - 1)) | 1u`, `bedStyle` valid & owned else `0`; `seasonSeenMask &= 0x0Fu`; `weatherSeenMask &= 0x1Fu`.
     - Reset ephemeral `Pet` state: `stayUp_ = false`, `shownThisOccasion_ = {}`, `newSouvenir = -1`, `lastSnowBlock_ = 0xFFFFFFFFu`, `lastRockDay_ = 0xFFFFFFFFu`, `tossToday_ = 0`.

#### B. Shared AP Lifecycle (`firmware/src/hal/net.h` & `net.cpp`)
- Add `PortalAp` to `enum class State : uint8_t { Idle, Syncing, Done, Failed, SetupAp, PortalAp };`.
- Factor shared AP lifecycle into `bool acquireAp(State mode, const char* ssid, bool withStaScan)`, `void releaseAp()`, `void pollAp()`, `WebServer* apServer()` (forward-declare `class WebServer;` in `net.h`).
- **Thread safety:** `acquireAp()` uses `g_state.compare_exchange_strong` (refusing `Syncing`, `SetupAp`, `PortalAp` and returning `bool`). `startSync()` also refuses `State::PortalAp`.
- Use `WIFI_AP` (not `WIFI_AP_STA`) when `withStaScan == false`. Keep random 8-digit PIN via `esp_random()`. `releaseAp()` frees `WebServer`/`DNSServer`, disconnects AP, turns radio completely off (`WIFI_OFF`), and sets `State::Idle`.

#### C. Phone Companion Portal (`firmware/src/hal/portal.h` & `portal.cpp` — NEW)
- Keep `portal.cpp` ≤ 380 lines and functions ≤ 60 lines.
- **Stack safety (CRITICAL):** `WebServer::handleClient()` runs on `loopTask` (8 KB stack). Allocate a `PortalSession` struct on the heap ONLY in `portal::start()` and `delete` it in `portal::stop()` (holding `uint8_t bin[pet::kSaveMaxBytes]`, `char hex[pet::kSaveMaxBytes * 2 + 1]`, `pet::PetState candidate`, `char past[400]`, `char chunk[256]`, `hooks`, `idleDeadlineMs`, `clientSeen`). Zero idle RAM when closed, tiny stack frame when open.
- **Originality rules (`docs/originality.md` — CRITICAL):**
  - **NEVER use hearts** (`♥`, `❤️`, "hearts"). Render Bond as 1–5 **Warmth** ember pips (`✦` amber diamond).
  - **NEVER use "care miss", "mistake", "missed", or "lights out".** Use **"Unanswered calls"** and active bed name.
- **Endpoints on `Pebblit-portal` (`http://192.168.4.1/`):**
  1. `GET /`: Chunked streaming (`CONTENT_LENGTH_UNKNOWN` + `sendContent_P` + `chunk[256]`) offline mobile-friendly HTML/CSS in `PROGMEM` (zero external CDNs). Displays identity (HTML-escaped name, stage, Elder adultForm, age, hatch date), stats, **Warmth** (`✦` 1–5), Answered / Unanswered calls, 5 trait bars + dominant + chronotype, current season/weather, Dew, Berries, 4 Themes, 3 Beds, Mini-game bests, Memories (Seasons X/4, Weather X/5), Souvenirs (X/8), Past Send-Offs (HTML-escaped), plus Backup/Restore card (`GET /backup`, `GET /backup.txt`, copyable hex `<textarea>`, `<input type="file">` with tiny inline JS converting raw `PBLT` or hex into `<textarea name="hex">`, mandatory `confirm=yes` checkbox, `POST /restore`).
  2. `GET /backup`: Raw binary `.pblt` (`application/octet-stream`).
  3. `GET /backup.txt`: Plaintext hex `.txt`.
  4. `POST /restore`: Reject bodies `> 1400` chars or missing `confirm=yes` with `400`. Decode via `pet::decodeSaveHex` + `save::decode`. Validate before mutating live state; back up `oldState`, call `pet->restoreState(candidate, wallNow)`, call `save::store(pet->s)` (roll back `oldState` on NVS failure), sync UI/weather/flip, show device toast `"backup restored!"`, redirect `303` → `/?restored=1`.
  5. `onNotFound`: `302 Found` → `http://192.168.4.1/`.
- **Idle timeout:** Wrap-safe 5-minute (`300000 ms`) deadline reset on start and on every HTTP request.

#### D. UI Wiring (`firmware/src/ui/`)
- `ui_internal.h`: Add `Scene::PhonePortal` with `alwaysKeepAwake = true`.
- `scenes_setup.cpp`: Add `S_PORTAL` (`"Phone portal"`) to `enum SetId` + `kSettings` (keep `static_assert` passing), `drawPhonePortal()`, and `Btn::M` close handler (returns to `Scene::Settings`, stops AP).
- `motion_net.cpp`: In `netStep()`, handle `Scene::PhonePortal` with early `return;` calling `portal::loop(now)` and auto-closing on `portal::timedOut(now)`.
- `app.cpp`: Dispatch `Scene::PhonePortal` in `handle` and `drawCurrentScene`.

#### E. Native Tests (`firmware/test/test_core/test_save_codec.cpp`)
- `encodeSaveHex` / `decodeSaveHex` round-trip, whitespace tolerance, invalid input rejection.
- `Pet::restoreState` rejecting `stage >= kStageCount`, rebasing `lastSimEpoch = wallNow`, preserving board `clock`, sanitizing out-of-range fields/HTML chars, resetting ephemeral state.

---

### Feature 4 — Review Amendments (2026-12-18, supersede the spec above where they conflict)

Three independent read-only reviewers (ESP32/net, pure core, security/originality) all returned *approve-with-amendments*. Binding changes:

**Core**
- Byte-level hex API: `size_t toHex(const uint8_t* in, size_t n, char* out, size_t cap)` (returns `2n`, needs `cap >= 2n+1`, never truncates) and `size_t fromHex(const char* hex, uint8_t* out, size_t cap)` (upper/lower case, ASCII whitespace anywhere incl. between nibbles; `0` on null/empty/odd/non-hex/overflow). Callers use `encodeSave`/`decodeSave` for framing.
- New pure `void sanitize(PetState&)` (`pet_restore.cpp`), split into ≤ 60-line helpers; called by `restoreState` **and** after the boot NVS load. Name: printable `[A-Za-z ]` only up to the first NUL, zero-fill after. Elder rule fixes **`adultForm`** (not `stage`). Themes masked with `kThemeCount`.
- `restoreState(loaded, wallNow)` is atomic: rejects `stage >= kStageCount` or `wallNow == 0`; sanitizes a local copy; keeps this board's **whole `Settings`** (clock, zone, quiet hours, pause, rotate); `lastSimEpoch = wallNow`; `updateTz(wallNow)`; resets ephemeral state but never `screenOn_` / weather & season overrides.

**Net / portal**
- `acquireAp` CASes from **`Idle` only** (never overwrites `Done`/`Failed`); generates the 8-digit PIN after `WiFi.mode()` and uses it as the WPA2 password. `releaseAp()` is a no-op unless state is `SetupAp`/`PortalAp`. Settings rows enter their scene only when `acquireAp` succeeded (else toast `"WiFi busy"`). `startSync` and console `ntp` refuse `PortalAp`.
- Portal logic lives in `src/ui/` (`portal.cpp` routes + restore, `portal_page.cpp` page, `scene_portal.cpp` screen) — `hal/net` only owns the AP.
- **Two-step restore:** `POST /restore` only validates + stages the candidate; the device shows `Restore <name> (<stage>)? hold M`; live state changes only on that hold. Any short press cancels.
- Idle deadline (5 min) resets only on `/`, `/backup`, `/restore` (not captive probes); hard 15-min cap. `Content-Length > 1400` or `hex` > `2*kSaveMaxBytes + 64` → `400`. File `<input>` has no `name` (form stays urlencoded). Drop `GET /backup.txt` (textarea covers it). `/backup` uses fixed `Content-Disposition: attachment; filename=pebblit.pblt`. Chunked responses end with `sendContent("")`; `text/html; charset=utf-8`.
- Device screen shows SSID `Pebblit-portal`, PIN, `192.168.4.1`, minutes left, `M = close`. Page says "open 192.168.4.1 in your browser to download" (captive sheets block downloads).
- After a restore: clear anim/roll, re-apply flip, `resetWeatherFx`, save immediately (roll back on NVS failure); on close route Dewstone → Hatch, else Home + greet.

**Post-implementation adversarial review (fixed before commit)**
- An AP belongs to its scene: `netStep` stops the portal / setup AP whenever its scene was left by any other path (console `go`/`do`), so the Idle-only CAS can never wedge.
- `POST /restore` uses a raw `RequestHandler` streaming into a fixed 1400-char session buffer (the default urlencoded path mallocs `Content-Length` bytes before any handler runs).
- NVS-failure rollback restores the whole `pet::Pet` (incl. ephemeral daily state); `WiFi.softAP()` failure releases; result notes show once; `sanitize` forces an odd `rngInc`; names are `[A-Za-z ]`.
- Accepted risk: HTTP/1.0 clients would get chunk framing without the header (all browsers use 1.1).
- On-device smoke test (`docs/smoke_test.md` items 32–39): gestures and the phone portal verified by the user (2026-12-19).

**Wording (originality)**: Warmth = ember pips (not a gem/heart); "River Berry"; "Journal" (past stones, not in the backup); game names "Three Leaves / Echo Glow / Pebble Lift / River Dance / Drip Catch / Stone Skip"; "early bird / night owl"; "woke on" (never "hatch"); "Unanswered calls". Also fixed existing strings `"missed"` (status page) and `"heart"` (send-off prompt).

---

### Final Step After Feature 4
1. Run the mandatory 3-gate verification:
   ```powershell
   & "$env:USERPROFILE\.platformio\penv\Scripts\pio.exe" test -d firmware -e native; if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
   & "$env:USERPROFILE\.platformio\penv\Scripts\pio.exe" run -d firmware -e ttgo; if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
   & "$env:USERPROFILE\.platformio\penv\Scripts\pio.exe" check -d firmware -e ttgo --fail-on-defect=medium --fail-on-defect=high
   ```
2. Update `HANDOFF.md`, `MANUAL.md`, `README.md`, and `docs/smoke_test.md` for Features 1–4 (Teen/Shingle, DoubleTap/TossCatch, Schema 11 beds & Memories page, Phone portal, updated test count).
3. Run an independent read-only adversarial code review against `docs/clean_code.md` across all Batch 2 commits (`85d08b1..HEAD`).

---

## 3. Ready-to-Paste Prompt for Another Agent (historical: Feature 4 shipped in e7a0c01)

```text
Read AGENTS.md, docs/clean_code.md, docs/originality.md, and docs/superpowers/BATCH2_HANDOFF.md.

Features 1, 2, and 3 of Batch 2 are already committed and verified on main (HEAD ef44921, 188/188 native tests passing).
Implement the remaining Feature 4 (Phone Web Companion) exactly per the Critic-approved spec in docs/superpowers/BATCH2_HANDOFF.md, commit it cleanly, sync HANDOFF.md / MANUAL.md / README.md / docs/smoke_test.md for all 4 Batch 2 features, run the full 3-gate PlatformIO verification (pio test -e native, pio run -e ttgo, pio check -e ttgo), and run an independent adversarial review against docs/clean_code.md.
```
