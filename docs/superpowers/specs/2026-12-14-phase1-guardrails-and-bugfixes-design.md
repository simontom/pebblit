# Phase 1 Design Spec: Clean-Code Guardrails, Testable Core Utilities & Pre-Refactor Bug Fixes

**Date:** 2026-12-14  
**Baseline Commit:** `acadea7` (`master`)  
**Downstream Consumers:** Phase 2 (`lib/pet_games`), Phase 3 (`src/ui/*`), Phase 4 (`lib/pet_core` & `test_rules`)

---

## 1. Purpose & Scope

Phase 1 prepares the Pebblit firmware repository (`firmware/`) for safe, multi-worker modularization by:
1. Closing native test blind spots (`th::sameState()` Schema 2–9 coverage, binary save-codec tests for Schemas 1–9, wrap-safe `uint32_t` millisecond & civil-calendar helpers, and `Pet::gameResult` personal-best consolidation).
2. Enforcing compiler warning gates (`build_src_flags` + `library.json`), `cppcheck` static analysis (`pio check -e ttgo`), and `.clang-format` without breaking 3rd-party `LovyanGFX` or Arduino-ESP32 headers.
3. Fixing all remaining live defects uncovered during architectural review as small, isolated, bisectable commits **before** structural file splits begin (note: the Home `bubbleAct()` menu-index bug was already fixed in `997791d` via `ItemId`).
4. Establishing `AGENTS.md`, `CLAUDE.md`, and `docs/clean_code.md` defining module boundaries, line-count budgets, parallel-worker build isolation (`PLATFORMIO_WORKSPACE_DIR`), and the two-pass automated + adversarial code-review gate.

Putting `bool Pet::gameResult(bool won, Game g, uint16_t score = 0)` in Phase 1 also guarantees that **Track A (Phases 2 -> 3)** and **Track B (Phase 4)** touch 100% disjoint file sets after Phase 1 lands.

---

## 2. Architecture & Component Specifications

### 2.1 Pure Binary Save Codec (`firmware/lib/pet_core/src/pet_save.h` & `pet_save.cpp`)
- **Problem:** `save::encode()` / `save::decode()` (explicit little-endian serialization for Schemas 1–9 + CRC32) currently resides in `firmware/src/hal/save.cpp` alongside `<Preferences.h>`, making it untestable in `[env:native]`.
- **Header Naming Invariant:** Must be named `pet_save.h` (never `save.h`, which would shadow `firmware/src/hal/save.h` via `-Ilib/pet_core/src`).
- **Interface (`namespace pet`):**
  ```cpp
  namespace pet {
  constexpr uint16_t kSaveSchema = 9;
  constexpr size_t kSaveMaxBytes = 512;
  size_t encodeSave(const PetState& st, uint32_t seq, uint8_t* buf, size_t cap);
  bool decodeSave(const uint8_t* buf, size_t len, PetState& out, uint32_t* outSeq = nullptr);
  }  // namespace pet
  ```
- **Wire Format Invariant:** Must remain byte-for-byte identical to existing `save.cpp`:
  - Header (12 bytes LE): `kMagic = 0x544C4250` (`'PBLT'`), `uint16_t schema = 9`, `uint32_t seq`, `uint16_t totalLen`.
  - Body: exact `fields(io, state, schema)` field order and width (`b`/`h`/`l`/`q`) across Schemas `1..9`.
  - Trailer (4 bytes LE): IEEE 802.3 `CRC32` over `buf[0 .. totalLen - 5]`.
- **HAL Wrapper (`firmware/src/hal/save.cpp`):** Retains unchanged `firmware/src/hal/save.h` signatures (`save::encode`, `save::decode`, `save::load`, `save::store`, `save::erase`, `save::lastSeq`, `save::appendPast`, `save::readPast`), forwarding encoding/decoding to `pet::encodeSave` / `pet::decodeSave` with `g_seq`.
- **`th::sameState()` Completion (`firmware/test/pet_test_helpers.h`):** Compare `strncmp(a.name, b.name, sizeof(a.name)) == 0` plus all 19 fields added in Schemas 2–9 (`sendOffAskAtMin`, `inheritedMotif`, `traits[5]`, `adultForm`, `inheritedTrait`, `dormantMin`, `wanderedOff`, `souvenirs`, `exerciseToday`, `liftBest`, `danceBest`, `dripBest`, `hatchEpoch`, `dew`, `dewToday`, `riverBerry`, `roomTheme`, `ownedThemes`, and all `Settings` fields).

### 2.2 Wrap-Safe Time & Civil Calendar Header (`firmware/lib/pet_core/src/time_math.h`)
- Header-only pure C++17 utilities in `namespace pet`:
  - `constexpr bool timeReached(uint32_t now, uint32_t deadline)` -> `static_cast<int32_t>(now - deadline) >= 0`
  - `constexpr bool inTimeWindow(uint32_t now, uint32_t start, uint32_t end)` -> `static_cast<int32_t>(now - start) >= 0 && static_cast<int32_t>(now - end) < 0`
  - `constexpr int32_t daysFromCivil(int y, unsigned m, unsigned d)` (Howard Hinnant algorithm)
  - `constexpr void civilFromDays(int64_t z, int& y, unsigned& m, unsigned& d)` (Howard Hinnant algorithm)
- Deduplicates `daysFromCivil`/`civilFromDays` in `firmware/lib/pet_core/src/pet.cpp` and `civilDays` in `firmware/src/ui/app.cpp`.

### 2.3 Personal-Best Consolidation in `Pet::gameResult` (`firmware/lib/pet_core/src/pet.h` & `pet.cpp`)
- Replace `void gameResult(bool won, Game g);` with backward-compatible:
  ```cpp
  bool gameResult(bool won, Game g, uint16_t score = 0);
  ```
- Semantics:
  1. Executes existing `gameResult(won)` (which rolls daily counters and applies base Joy/Energy/Bond/Dew), favourite-game `+5` Joy bonus, `Playful`/`Curious`/`HungryHearted` nudges, and `Lift`/`Dance` workout stat adjustments.
  2. Clamps `uint8_t clamped = score > 255 ? 255 : static_cast<uint8_t>(score);`.
  3. For `Game::Lift`, `Game::Dance`, and `Game::Drip`, updates `s.liftBest` / `s.danceBest` / `s.dripBest` if `clamped > currentBest` (even when `won == false`) and returns `true`; otherwise returns `false`. (`Game::Leaves` and `Game::Echo` have no persisted best and always return `false`.)

### 2.4 Compiler Warnings, `cppcheck` & `.clang-format`
- **`firmware/lib/pet_core/library.json`:** Enforces `-std=gnu++17 -Wall -Wextra -Werror -Wshadow -Wnon-virtual-dtor -Wunused-parameter -Wsign-compare -Wformat=2 -Wduplicated-cond -Wlogical-op -Wnull-dereference -Wdouble-promotion` across both `[env:ttgo]` and `[env:native]`.
- **`firmware/platformio.ini`:**
  - Uses `build_src_flags` (evaluated *after* Arduino-ESP32's `-Wno-*` flags and isolated from `LovyanGFX` / `Unity`) to enforce `-std=gnu++17 -Wall -Wextra -Wunused-parameter -Wsign-compare -Wformat=2 -Wwrite-strings -Wduplicated-cond -Wlogical-op -Wnull-dereference`, plus `-Wshadow=local -Werror=return-type -Werror=format -Werror=shadow=local -Werror=uninitialized` on `[env:ttgo]` and `-Wshadow -Wnon-virtual-dtor -Werror` on `[env:native]`.
  - Configures `check_tool = cppcheck` on `[env:ttgo]` filtering `+<src/> +<lib/pet_core/> -<src/gen/>`.
- **`LovyanGFX` Header Guard (`firmware/src/hal/display_lgfx.cpp`):** 4-line `#pragma GCC diagnostic push/ignored/pop` around `#include <LovyanGFX.hpp>` silencing `-Wunused-parameter` and `-Wnon-virtual-dtor` inside 3rd-party headers.
- **Zero-Warning Cleanup in `firmware/src/ui/app.cpp`:** Rename shadowed locals (`by` -> `barY` in `drawStage`, `d` -> `dateStr` in `drawStatus`), remove unused `now` parameter from `statusStrip()`, remove write-only globals (`confirmNew`, `csDays`), and value-initialize array members (`= {}`) in `Echo`, `DanceGame`, `DripGame`.
- **Formatting Config:** Root `.clang-format` (Google base, 2-space indent, 120-col limit, inline short functions/ifs/cases, `SortIncludes: CaseSensitive`, `IncludeBlocks: Preserve`) + `.clang-format-ignore` (`firmware/src/gen/*`).

### 2.5 Standalone Pre-Refactor Bug Fixes
1. **Cosmetic Book-Toast RNG Purity (`app.cpp`):** In `openItem(kItRead)`, replace `kBooks[P->rand(4)]` with `kBooks[esp_random() % 4]` so reading a book in clear/mist/snow weather does not mutate saved `PetState::rngState`.
2. **49.7-Day `millis()` Rollover & 25 fps `Lift`/`Dance` Fix (`app.cpp`):**
   - Convert raw `<` / `>=` `uint32_t` millisecond comparisons (`toastUntilMs`, `nextBlinkMs`, `blinkUntilMs`, `peekUntilMs`, `greetStartMs`/`greetEndMs`, `hatchWobbleUntil`) to wrap-safe `pet::timeReached` / `pet::inTimeWindow` with explicit non-zero sentinel checks where `0` means inactive.
   - Change the frame-rate gate from `(scene == Scene::Leaves || scene == Scene::Echo || scene == Scene::Drip || rolling)` to `(inGame || rolling)` so `Scene::Lift` and `Scene::Dance` run at `kGameFrameMs` (`40 ms` = 25 fps) as documented in `app.h`.
3. **Cross-Core SMP Synchronization & Captive-Portal HTML Escaping (`firmware/src/hal/net.cpp`):**
   - Replace `volatile State g_state` and `volatile uint32_t g_epoch, g_rxMs, g_lastOkMs` with `std::atomic` using acquire/release ordering between Core 0 `syncTask` and Core 1 `app::update()`.
   - Guard `storeCreds()` against in-place mutation while `g_state == State::Syncing`.
   - Escape `&`, `<`, `>`, and `"` when rendering scanned WiFi SSIDs into HTML `<option>` elements.
4. **Hardware/Schema Doc Sync & Clean-Code Governance:**
   - Fix `firmware/include/board_pins.h` (never put ST7735 TN panel to sleep — sleeping turns bright white; paint black instead), `firmware/lib/pet_core/src/pet.h` (`1/32-minute` decay units and misplaced `burrs()` comment), and `HANDOFF.md` (`schema 9`, Pebble Lift `2.2/1.9/1.6 s` & `±20/17/14 %`).
   - Add `AGENTS.md`, `CLAUDE.md`, and `docs/clean_code.md`.

---

## 3. Verification Criteria
- `pio test -d firmware -e native` passes all existing 132 tests + new `test_save_codec`, `test_time_math`, and `gameResult` personal-best tests with zero warnings (`-Werror`).
- `pio run -d firmware -e ttgo` succeeds with zero warnings on `src/` and `lib/pet_core/`, with RAM and Flash within ±1% of baseline (`83,304 B` RAM / `1,222,935 B` Flash).
- `pio check -d firmware -e ttgo --fail-on-defect=medium --fail-on-defect=high` exits `0`.
