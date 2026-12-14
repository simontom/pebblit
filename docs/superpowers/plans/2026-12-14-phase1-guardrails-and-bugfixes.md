# Phase 1: Clean-Code Guardrails, Testable Core Utilities & Pre-Refactor Bug Fixes Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Establish native binary save-codec & wrap-safe time tests, `Pet::gameResult` personal-best tracking, strict compiler/`cppcheck`/`.clang-format` gates, standalone fixes for all remaining live firmware defects, and the repo's clean-code & adversarial review protocol before structural file splitting begins.

**Architecture:** Extract pure C++17 binary save serialization (`pet_save.h/.cpp`) and wrap-safe time/calendar helpers (`time_math.h`) into `firmware/lib/pet_core` so `[env:native]` tests them directly; enforce strict GCC warnings via `library.json` and `build_src_flags` (shielding 3rd-party `LovyanGFX` and Arduino headers); and land small, isolated bug-fix commits (`Lift`/`Dance` 25 fps, 49.7-day `millis()` rollover, cosmetic `Read` RNG purity, `net.cpp` cross-core `std::atomic` sync, and hardware/schema doc sync).

**Tech Stack:** C++17, PlatformIO Core (`espressif32@9.0.0` / Arduino-ESP32 4.0.0 + `native` WinLibs MinGW GCC), Unity 2.6.1 test framework, `cppcheck`, `.clang-format`.

**Spec:** `docs/superpowers/specs/2026-12-14-phase1-guardrails-and-bugfixes-design.md`

## Global Constraints

- **Shell & Tooling (Windows PowerShell 5.1):** Never use bash `&&` or `||`. Chain commands with `; if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }`. Invoke PlatformIO as `& "$env:USERPROFILE\.platformio\penv\Scripts\pio.exe"`.
- **Parallel Worker Build Isolation:** `firmware/platformio.ini` sets `workspace_dir = ${sysenv.USERPROFILE}/.pio-ws/pebblit`. Any worker running inside an isolated worktree/branch concurrently with another worker MUST set `$env:PLATFORMIO_WORKSPACE_DIR = "$env:USERPROFILE\.pio-ws\pebblit-<worker-id>"` before invoking `pio`.
- **Layer Purity:** Zero `<Arduino.h>`, `<Preferences.h>`, or `esp_random()` inside `firmware/lib/pet_core/*`. `<LovyanGFX.hpp>` is permitted ONLY in `firmware/src/hal/display_lgfx.cpp`.
- **Header Collision Rule:** Name the extracted save codec `firmware/lib/pet_core/src/pet_save.h` (NEVER `save.h`, which would shadow `firmware/src/hal/save.h`).
- **Save Compatibility Invariant:** Schema 9 wire format (`'PBLT'` magic `0x544C4250`, 12-byte header, little-endian field sequence, 4-byte IEEE CRC32) and schema `1..8 -> 9` default-field migrations MUST remain byte-for-byte identical.
- **Hardware Safety:** Never put the ST7735 TN panel into controller sleep (`SLPIN` turns the always-on backlight bright white); never call `Wire.begin()` / `SPI.begin()` without explicit pins from `board_pins.h`.
- **Commit Discipline:** Every task ends with its own focused commit after both `pio test -d firmware -e native` and `pio run -d firmware -e ttgo` pass.

---

## File Structure

- **Create:** `firmware/lib/pet_core/src/pet_save.h` — Pure C++17 save record encoder/decoder API (`pet::encodeSave`, `pet::decodeSave`, `kSaveSchema = 9`, `kSaveMaxBytes = 512`).
- **Create:** `firmware/lib/pet_core/src/pet_save.cpp` — Little-endian field serializer for Schemas `1..9` and IEEE CRC32.
- **Create:** `firmware/lib/pet_core/src/time_math.h` — Header-only wrap-safe `pet::timeReached`, `pet::inTimeWindow`, `pet::daysFromCivil`, `pet::civilFromDays`.
- **Create:** `firmware/test/test_core/core_suites.h` — Declarations for multi-TU `test_core` domain runners.
- **Create:** `firmware/test/test_core/test_save_codec.cpp` — Native Unity tests for Schema 9 round-trip, sequence numbers, CRC/header corruption rejection, and legacy schema migration.
- **Create:** `firmware/test/test_core/test_time_math.cpp` — Native Unity tests for `UINT32_MAX` `millis()` rollover and Hinnant civil calendar dates.
- **Create:** `.clang-format` & `.clang-format-ignore` — Zero-churn 2-space compact Google C++17 formatting rules excluding `firmware/src/gen/*`.
- **Create:** `AGENTS.md`, `CLAUDE.md`, `docs/clean_code.md` — Clean-code budgets, layer rules, parallel worker `PLATFORMIO_WORKSPACE_DIR` instructions, and 10-point adversarial code-review checklist.
- **Modify:** `firmware/test/pet_test_helpers.h` — Extend `th::sameState()` to compare `name`, `Settings`, and all Schema 2–9 fields.
- **Modify:** `firmware/test/test_core/test_main.cpp` — Invoke `run_save_codec_tests()` and `run_time_math_tests()`.
- **Modify:** `firmware/src/hal/save.cpp` — Delegate binary `encode`/`decode` to `pet::encodeSave` / `pet::decodeSave` while keeping `src/hal/save.h` unchanged.
- **Modify:** `firmware/lib/pet_core/src/pet.h` & `firmware/lib/pet_core/src/pet.cpp` — Deduplicate calendar helpers via `time_math.h`, update `gameResult(bool won, Game g, uint16_t score = 0)` to update personal bests, and fix stale comments.
- **Modify:** `firmware/test/test_rules/test_main.cpp` — Add native unit tests for `Pet::gameResult` personal-best tracking on wins, losses, clamping, and unscored games.
- **Modify:** `firmware/lib/pet_core/library.json`, `firmware/platformio.ini`, `firmware/src/hal/display_lgfx.cpp` — Enable strict compiler warnings (`-Werror` on `pet_core` and `native`, `build_src_flags` + `cppcheck` on `ttgo`) and wrap `<LovyanGFX.hpp>`.
- **Modify:** `firmware/src/ui/app.cpp` — Clean up 3 warnings / dead globals / uninit arrays, use `pet::daysFromCivil`, replace cosmetic `Read` book `P->rand(4)` with `esp_random() % 4`, convert `millis()` deadlines to `pet::timeReached`/`pet::inTimeWindow`, and run `Lift` & `Dance` at 25 fps (`inGame || rolling`).
- **Modify:** `firmware/src/hal/net.cpp` — Replace cross-core `volatile` sync with `std::atomic` acquire/release, guard `storeCreds()` during `State::Syncing`, and escape `&`, `<`, `>`, `"` in scanned SSID HTML options.
- **Modify:** `firmware/include/board_pins.h` & `HANDOFF.md` — Fix TN panel sleep warning comment, schema 9 reference, and Pebble Lift timing docs.

---

### Task 1: Complete `th::sameState()` & Extract Pure `pet_save` Codec with Native Schema Tests

**Files:**
- Modify: `firmware/test/pet_test_helpers.h:34-60`
- Create: `firmware/lib/pet_core/src/pet_save.h`
- Create: `firmware/lib/pet_core/src/pet_save.cpp`
- Modify: `firmware/src/hal/save.cpp:1-156`
- Create: `firmware/test/test_core/core_suites.h`
- Create: `firmware/test/test_core/test_save_codec.cpp`
- Modify: `firmware/test/test_core/test_main.cpp:1-35`

**Interfaces:**
- Consumes: `pet::PetState`, `pet::Settings`, `pet::Call`, `pet::Ledger` from `firmware/lib/pet_core/src/pet.h`.
- Produces:
  - `pet::kSaveSchema` (`uint16_t = 9`), `pet::kSaveMaxBytes` (`size_t = 512`)
  - `size_t pet::encodeSave(const pet::PetState& st, uint32_t seq, uint8_t* buf, size_t cap)`
  - `bool pet::decodeSave(const uint8_t* buf, size_t len, pet::PetState& out, uint32_t* outSeq = nullptr)`
  - Complete `th::sameState(const pet::PetState& a, const pet::PetState& b)` covering Schemas 1–9.

- [ ] **Step 1: Update `th::sameState()` in `firmware/test/pet_test_helpers.h` to cover all Schema 1–9 fields**

In `firmware/test/pet_test_helpers.h`, add `#include <cstring>` after `#include <cstdint>` and replace `sameState` (`lines 39-59`) with:

```cpp
inline bool sameSettings(const Settings& a, const Settings& b) {
  return a.clock == b.clock && a.tzOffsetSec == b.tzOffsetSec && a.quietStartMin == b.quietStartMin &&
         a.quietEndMin == b.quietEndMin && a.paused == b.paused && a.zoneHours == b.zoneHours &&
         a.euSummer == b.euSummer && a.rotateMode == b.rotateMode;
}

// Field-by-field comparison across all Schema 1..9 fields (struct padding makes memcmp unreliable).
inline bool sameState(const PetState& a, const PetState& b) {
  bool ok = a.stage == b.stage && std::strncmp(a.name, b.name, sizeof(a.name)) == 0 && a.full == b.full &&
            a.joy == b.joy && a.clean == b.clean && a.energy == b.energy && a.health == b.health &&
            a.bond == b.bond && a.sleep == b.sleep && a.sick == b.sick && a.dormant == b.dormant &&
            a.armed == b.armed && a.teaGiven == b.teaGiven && a.groggy == b.groggy &&
            a.immunityMin == b.immunityMin && a.lowCleanMin == b.lowCleanMin && a.restMin == b.restMin &&
            a.idleMin == b.idleMin && a.mossTimer[0] == b.mossTimer[0] && a.mossTimer[1] == b.mossTimer[1] &&
            a.snackAt[0] == b.snackAt[0] && a.snackAt[1] == b.snackAt[1] && a.snackAt[2] == b.snackAt[2] &&
            a.reviveActions == b.reviveActions && a.reviveStartTick == b.reviveStartTick &&
            a.nuzzleToday == b.nuzzleToday && a.bondToday == b.bondToday && a.bondDay == b.bondDay &&
            a.accFull == b.accFull && a.accJoy == b.accJoy && a.accEnergy == b.accEnergy &&
            a.accHealth == b.accHealth && a.ledger.answered == b.ledger.answered &&
            a.ledger.unanswered == b.ledger.unanswered && a.ledger.sampleSum == b.ledger.sampleSum &&
            a.ledger.samples == b.ledger.samples && a.lastSimEpoch == b.lastSimEpoch && a.tick == b.tick &&
            a.stageLivedMin == b.stageLivedMin && a.totalLivedMin == b.totalLivedMin &&
            a.rngState == b.rngState && a.rngInc == b.rngInc && a.motifSeed == b.motifSeed &&
            a.sendOffAskAtMin == b.sendOffAskAtMin && a.inheritedMotif == b.inheritedMotif &&
            a.adultForm == b.adultForm && a.inheritedTrait == b.inheritedTrait &&
            a.dormantMin == b.dormantMin && a.wanderedOff == b.wanderedOff && a.souvenirs == b.souvenirs &&
            a.exerciseToday == b.exerciseToday && a.liftBest == b.liftBest && a.danceBest == b.danceBest &&
            a.dripBest == b.dripBest && a.hatchEpoch == b.hatchEpoch && a.dew == b.dew &&
            a.dewToday == b.dewToday && a.riverBerry == b.riverBerry && a.roomTheme == b.roomTheme &&
            a.ownedThemes == b.ownedThemes && sameSettings(a.settings, b.settings);
  for (int i = 0; i < 24; ++i) ok = ok && a.routine[i] == b.routine[i];
  for (int i = 0; i < 6; ++i) ok = ok && sameCall(a.calls[i], b.calls[i]);
  for (int i = 0; i < 5; ++i) ok = ok && a.traits[i] == b.traits[i];
  return ok;
}
```

- [ ] **Step 2: Write failing native save-codec tests in `firmware/test/test_core/`**

Create `firmware/test/test_core/core_suites.h`:
```cpp
#pragma once

void run_save_codec_tests();
```

Create `firmware/test/test_core/test_save_codec.cpp`:
```cpp
#include <unity.h>

#include <cstdio>
#include <cstring>

#include "../pet_test_helpers.h"
#include "core_suites.h"
#include "pet_save.h"

namespace {

uint32_t testCrc32(const uint8_t* p, size_t n) {
  uint32_t c = 0xFFFFFFFFu;
  for (size_t i = 0; i < n; ++i) {
    c ^= p[i];
    for (int k = 0; k < 8; ++k) c = (c >> 1) ^ (0xEDB88320u & (0u - (c & 1u)));
  }
  return ~c;
}

void test_save_roundtrip_all_schema9_fields() {
  pet::PetState src;
  src.stage = pet::Stage::Skimmer;
  std::snprintf(src.name, sizeof(src.name), "MOSSY");
  src.full = 61;
  src.joy = 72;
  src.clean = 83;
  src.energy = 44;
  src.health = 91;
  src.bond = 140;
  src.sleep = pet::Sleep::Bed;
  src.sick = true;
  src.teaGiven = true;
  src.groggy = true;
  src.immunityMin = 321;
  src.lowCleanMin = 12;
  src.restMin = 19;
  src.idleMin = 7;
  src.mossTimer[0] = 45;
  src.mossTimer[1] = 110;
  src.snackAt[0] = 10;
  src.snackAt[1] = 50;
  src.snackAt[2] = 90;
  src.reviveActions = 2;
  src.reviveStartTick = 888;
  src.nuzzleToday = 3;
  src.bondToday = 9;
  src.bondDay = 14;
  for (int i = 0; i < 24; ++i) src.routine[i] = uint8_t(i * 3);
  src.accFull = 11;
  src.accJoy = 13;
  src.accEnergy = 17;
  src.accHealth = 19;
  src.calls[2] = {true, true, false, 3, 42};
  src.ledger = {25, 3, 1920, 30};
  src.lastSimEpoch = 1797100000u;
  src.tick = 20480u;
  src.stageLivedMin = 4321u;
  src.totalLivedMin = 19999u;
  src.rngState = 0x123456789ABCDEF0ULL;
  src.rngInc = 0x0FEDCBA987654321ULL;
  src.motifSeed = 0xCAFEBABEu;
  src.sendOffAskAtMin = 7200u;
  src.inheritedMotif = 0x01A7u;
  for (int i = 0; i < 5; ++i) src.traits[i] = uint8_t(35 + i * 12);
  src.adultForm = pet::Stage::Skimmer;
  src.inheritedTrait = 2;
  src.dormantMin = 55;
  src.wanderedOff = true;
  src.souvenirs = 0x00B5u;
  src.exerciseToday = 2;
  src.liftBest = 3;
  src.danceBest = 11;
  src.dripBest = 27;
  src.hatchEpoch = 1797000000u;
  src.dew = 432;
  src.dewToday = 18;
  src.riverBerry = 6;
  src.roomTheme = 2;
  src.ownedThemes = 0x07;
  src.settings.clock = pet::ClockState::Known;
  src.settings.tzOffsetSec = 7200;
  src.settings.quietStartMin = 21 * 60;
  src.settings.quietEndMin = 6 * 60 + 30;
  src.settings.paused = true;
  src.settings.zoneHours = 2;
  src.settings.euSummer = false;
  src.settings.rotateMode = 2;

  uint8_t buf[pet::kSaveMaxBytes] = {};
  size_t len = pet::encodeSave(src, 77u, buf, sizeof(buf));
  TEST_ASSERT_GREATER_THAN_UINT32(16u, uint32_t(len));

  pet::PetState dst;
  uint32_t seqOut = 0;
  TEST_ASSERT_TRUE(pet::decodeSave(buf, len, dst, &seqOut));
  TEST_ASSERT_EQUAL_UINT32(77u, seqOut);
  TEST_ASSERT_TRUE(th::sameState(src, dst));
}

void test_save_rejects_corrupt_crc_magic_schema_and_small_cap() {
  pet::PetState src;
  uint8_t tiny[10] = {};
  TEST_ASSERT_EQUAL_UINT32(0u, uint32_t(pet::encodeSave(src, 1u, tiny, sizeof(tiny))));

  uint8_t buf[pet::kSaveMaxBytes] = {};
  size_t len = pet::encodeSave(src, 5u, buf, sizeof(buf));
  TEST_ASSERT_GREATER_THAN_UINT32(16u, uint32_t(len));

  pet::PetState out;
  // Bit flip in payload must fail CRC32
  buf[20] ^= 0x01;
  TEST_ASSERT_FALSE(pet::decodeSave(buf, len, out));
  buf[20] ^= 0x01;
  TEST_ASSERT_TRUE(pet::decodeSave(buf, len, out));

  // Future schema (> kSaveSchema) must fail cleanly
  uint8_t badSchema[pet::kSaveMaxBytes] = {};
  std::memcpy(badSchema, buf, len);
  badSchema[4] = 99;
  badSchema[5] = 0;
  uint32_t crc = testCrc32(badSchema, len - 4);
  badSchema[len - 4] = uint8_t(crc);
  badSchema[len - 3] = uint8_t(crc >> 8);
  badSchema[len - 2] = uint8_t(crc >> 16);
  badSchema[len - 1] = uint8_t(crc >> 24);
  TEST_ASSERT_FALSE(pet::decodeSave(badSchema, len, out));
}

void test_save_migrates_schema1_record_preserving_newer_defaults() {
  pet::PetState src;
  src.full = 55;
  src.joy = 66;
  uint8_t fullBuf[pet::kSaveMaxBytes] = {};
  size_t fullLen = pet::encodeSave(src, 9u, fullBuf, sizeof(fullBuf));
  // Schema 2..9 added: 2B (s2) + 5B (s3) + 2B (s4) + 5B (s5) + 3B (s6) + 4B (s7) + 7B (s8) + 1B (s9) = 29 bytes
  const size_t s1Len = fullLen - 29;
  uint8_t s1Buf[pet::kSaveMaxBytes] = {};
  std::memcpy(s1Buf, fullBuf, s1Len - 4);
  s1Buf[4] = 1;  // schema = 1
  s1Buf[5] = 0;
  s1Buf[10] = uint8_t(s1Len);
  s1Buf[11] = uint8_t(s1Len >> 8);
  uint32_t crc = testCrc32(s1Buf, s1Len - 4);
  s1Buf[s1Len - 4] = uint8_t(crc);
  s1Buf[s1Len - 3] = uint8_t(crc >> 8);
  s1Buf[s1Len - 2] = uint8_t(crc >> 16);
  s1Buf[s1Len - 1] = uint8_t(crc >> 24);

  pet::PetState migrated;
  migrated.dew = 999;  // ensure decode resets to PetState defaults for schema >= 2 fields
  uint32_t seq = 0;
  TEST_ASSERT_TRUE(pet::decodeSave(s1Buf, s1Len, migrated, &seq));
  TEST_ASSERT_EQUAL_UINT32(9u, seq);
  TEST_ASSERT_EQUAL_UINT8(55, migrated.full);
  TEST_ASSERT_EQUAL_UINT8(66, migrated.joy);
  TEST_ASSERT_EQUAL_UINT16(0, migrated.dew);
  TEST_ASSERT_EQUAL_UINT8(1, migrated.ownedThemes);
  TEST_ASSERT_EQUAL_UINT8(0, migrated.settings.rotateMode);
  TEST_ASSERT_EQUAL_UINT8(50, migrated.traits[0]);
}

}  // namespace

void run_save_codec_tests() {
  UnitySetTestFile(__FILE__);
  RUN_TEST(test_save_roundtrip_all_schema9_fields);
  RUN_TEST(test_save_rejects_corrupt_crc_magic_schema_and_small_cap);
  RUN_TEST(test_save_migrates_schema1_record_preserving_newer_defaults);
}
```

Update `firmware/test/test_core/test_main.cpp` to include `"core_suites.h"` and call `run_save_codec_tests();` right before `return UNITY_END();`.

- [ ] **Step 3: Run `test_core` to verify compilation fails on missing `pet_save.h`**

Run:
```powershell
& "$env:USERPROFILE\.platformio\penv\Scripts\pio.exe" test -d firmware -e native -f test_core
```
Expected: FAIL with `fatal error: pet_save.h: No such file or directory`.

- [ ] **Step 4: Implement `pet_save.h`, `pet_save.cpp`, and refactor `src/hal/save.cpp` wrapper**

Create `firmware/lib/pet_core/src/pet_save.h`:
```cpp
// Pure C++17 binary save record codec (PLAN.md 4.8). No Arduino or NVS headers.
// Record = 12B header ('PBLT' LE, schema, seq, totalLen) | explicit LE fields | 4B IEEE CRC32.
#pragma once
#include <cstddef>
#include <cstdint>

#include "pet.h"

namespace pet {

constexpr uint16_t kSaveSchema = 9;
constexpr size_t kSaveMaxBytes = 512;

size_t encodeSave(const PetState& st, uint32_t seq, uint8_t* buf, size_t cap);
bool decodeSave(const uint8_t* buf, size_t len, PetState& out, uint32_t* outSeq = nullptr);

}  // namespace pet
```

Create `firmware/lib/pet_core/src/pet_save.cpp`:
```cpp
#include "pet_save.h"

namespace pet {
namespace {

constexpr uint32_t kMagic = 0x544C4250u;  // 'PBLT' little-endian

uint32_t crc32(const uint8_t* p, size_t n) {
  uint32_t c = 0xFFFFFFFFu;
  for (size_t i = 0; i < n; ++i) {
    c ^= p[i];
    for (int k = 0; k < 8; ++k) c = (c >> 1) ^ (0xEDB88320u & (0u - (c & 1u)));
  }
  return ~c;
}

struct Writer {
  uint8_t* b = nullptr;
  size_t cap = 0;
  size_t n = 0;
  bool ok = true;
  void u8(uint8_t v) {
    if (n < cap) b[n++] = v;
    else ok = false;
  }
  void u16(uint16_t v) {
    u8(uint8_t(v));
    u8(uint8_t(v >> 8));
  }
  void u32(uint32_t v) {
    u16(uint16_t(v));
    u16(uint16_t(v >> 16));
  }
  void u64(uint64_t v) {
    u32(uint32_t(v));
    u32(uint32_t(v >> 32));
  }
};

struct Reader {
  const uint8_t* b = nullptr;
  size_t len = 0;
  size_t n = 0;
  bool ok = true;
  uint8_t u8() {
    if (n < len) return b[n++];
    ok = false;
    return 0;
  }
  uint16_t u16() {
    uint16_t lo = u8();
    uint16_t hi = u8();
    return uint16_t(lo | (hi << 8));
  }
  uint32_t u32() {
    uint32_t lo = u16();
    uint32_t hi = u16();
    return lo | (hi << 16);
  }
  uint64_t u64() {
    uint64_t lo = u32();
    uint64_t hi = u32();
    return lo | (hi << 32);
  }
};

struct IOW {
  Writer* w = nullptr;
  Reader* r = nullptr;
  template <class T>
  void b(T& x) {
    if (w) w->u8(uint8_t(x));
    else x = static_cast<T>(r->u8());
  }
  template <class T>
  void h(T& x) {
    if (w) w->u16(uint16_t(x));
    else x = static_cast<T>(r->u16());
  }
  template <class T>
  void l(T& x) {
    if (w) w->u32(uint32_t(x));
    else x = static_cast<T>(r->u32());
  }
  template <class T>
  void q(T& x) {
    if (w) w->u64(uint64_t(x));
    else x = static_cast<T>(r->u64());
  }
};

// Field list: append only. Changing the order or meaning requires a schema bump + migration.
void fields(IOW& io, PetState& s, uint16_t schema) {
  io.b(s.stage);
  for (char& c : s.name) io.b(c);
  io.b(s.full); io.b(s.joy); io.b(s.clean); io.b(s.energy); io.b(s.health); io.b(s.bond);
  io.b(s.sleep);
  io.b(s.sick); io.b(s.dormant); io.b(s.armed); io.b(s.teaGiven); io.b(s.groggy);
  io.h(s.immunityMin); io.h(s.lowCleanMin); io.h(s.restMin); io.h(s.idleMin);
  io.h(s.mossTimer[0]); io.h(s.mossTimer[1]);
  io.l(s.snackAt[0]); io.l(s.snackAt[1]); io.l(s.snackAt[2]);
  io.b(s.reviveActions); io.l(s.reviveStartTick);
  io.b(s.nuzzleToday); io.b(s.bondToday); io.l(s.bondDay);
  for (uint8_t& r : s.routine) io.b(r);
  io.h(s.accFull); io.h(s.accJoy); io.h(s.accEnergy); io.h(s.accHealth);
  for (auto& c : s.calls) {
    io.b(c.active); io.b(c.shown); io.b(c.counted); io.b(c.occasions); io.h(c.ageMin);
  }
  io.h(s.ledger.answered); io.h(s.ledger.unanswered); io.l(s.ledger.sampleSum); io.h(s.ledger.samples);
  io.l(s.lastSimEpoch); io.l(s.tick); io.l(s.stageLivedMin); io.l(s.totalLivedMin);
  io.q(s.rngState); io.q(s.rngInc); io.l(s.motifSeed);
  io.b(s.settings.clock); io.l(s.settings.tzOffsetSec);
  io.h(s.settings.quietStartMin); io.h(s.settings.quietEndMin); io.b(s.settings.paused);
  io.l(s.sendOffAskAtMin);
  io.h(s.inheritedMotif);
  if (schema >= 2) {
    io.b(s.settings.zoneHours); io.b(s.settings.euSummer);
  }
  if (schema >= 3) {
    for (uint8_t& t : s.traits) io.b(t);
  }
  if (schema >= 4) {
    io.b(s.adultForm); io.b(s.inheritedTrait);
  }
  if (schema >= 5) {
    io.h(s.dormantMin); io.b(s.wanderedOff); io.h(s.souvenirs);
  }
  if (schema >= 6) {
    io.b(s.exerciseToday); io.b(s.liftBest); io.b(s.danceBest);
  }
  if (schema >= 7) io.l(s.hatchEpoch);
  if (schema >= 8) {
    io.b(s.dripBest);
    io.h(s.dew);
    io.b(s.dewToday);
    io.b(s.riverBerry);
    io.b(s.roomTheme);
    io.b(s.ownedThemes);
  }
  if (schema >= 9) io.b(s.settings.rotateMode);
}

}  // namespace

size_t encodeSave(const PetState& st, uint32_t seq, uint8_t* buf, size_t cap) {
  if (!buf || cap < 16) return 0;
  Writer w{buf, cap, 0, true};
  w.u32(kMagic);
  w.u16(kSaveSchema);
  w.u32(seq);
  w.u16(0);  // total length placeholder
  IOW io{&w, nullptr};
  PetState copy = st;
  fields(io, copy, kSaveSchema);
  if (!w.ok || w.n + 4 > cap) return 0;
  uint16_t len = uint16_t(w.n + 4);
  buf[10] = uint8_t(len);
  buf[11] = uint8_t(len >> 8);
  w.u32(crc32(buf, w.n));
  return w.ok ? w.n : 0;
}

bool decodeSave(const uint8_t* buf, size_t len, PetState& out, uint32_t* outSeq) {
  if (!buf || len < 16) return false;
  Reader r{buf, len, 0, true};
  if (r.u32() != kMagic) return false;
  uint16_t schema = r.u16();
  uint32_t seq = r.u32();
  uint16_t total = r.u16();
  if (schema < 1 || schema > kSaveSchema || total != len) return false;
  uint32_t crc = uint32_t(buf[len - 4]) | (uint32_t(buf[len - 3]) << 8) |
                 (uint32_t(buf[len - 2]) << 16) | (uint32_t(buf[len - 1]) << 24);
  if (crc != crc32(buf, len - 4)) return false;
  PetState tmp;
  Reader body{buf, len - 4, r.n, true};
  IOW io{nullptr, &body};
  fields(io, tmp, schema);
  if (!body.ok) return false;
  out = tmp;
  if (outSeq) *outSeq = seq;
  return true;
}

}  // namespace pet
```

Replace `firmware/src/hal/save.cpp` with the thin NVS wrapper delegating to `pet_save.h`:
```cpp
#include "save.h"

#include <Preferences.h>

#include <cstdio>
#include <cstring>

#include "pet_save.h"

namespace save {
namespace {

constexpr size_t kMax = pet::kSaveMaxBytes;

Preferences prefs;
uint32_t g_seq = 0;
bool g_nextIsA = true;

bool readSlot(const char* key, pet::PetState& st, uint32_t& seq, uint8_t* raw, size_t& rawLen) {
  rawLen = prefs.getBytesLength(key);
  if (rawLen == 0 || rawLen > kMax) return false;
  prefs.getBytes(key, raw, rawLen);
  return pet::decodeSave(raw, rawLen, st, &seq);
}

}  // namespace

size_t encode(const pet::PetState& st, uint8_t* buf, size_t cap) {
  return pet::encodeSave(st, g_seq, buf, cap);
}

bool decode(const uint8_t* buf, size_t len, pet::PetState& out) {
  return pet::decodeSave(buf, len, out, nullptr);
}

void begin() { prefs.begin("pebblit", false); }

uint32_t lastSeq() { return g_seq; }

LoadResult load(pet::PetState& out) {
  static uint8_t ra[kMax], rb[kMax];
  size_t la = 0, lb = 0;
  pet::PetState a, b;
  uint32_t sa = 0, sb = 0;
  bool okA = readSlot("petA", a, sa, ra, la);
  bool okB = readSlot("petB", b, sb, rb, lb);
  if (!okA && !okB) {
    if (la || lb) {
      if (la) prefs.putBytes("corrupt", ra, la);
      else prefs.putBytes("corrupt", rb, lb);
      return LoadResult::Corrupt;
    }
    return LoadResult::Empty;
  }
  bool useA = okA && (!okB || sa >= sb);
  out = useA ? a : b;
  g_seq = useA ? sa : sb;
  g_nextIsA = !useA;
  return LoadResult::Ok;
}

bool store(const pet::PetState& st) {
  static uint8_t buf[kMax];
  ++g_seq;
  size_t n = encode(st, buf, sizeof(buf));
  if (!n) return false;
  bool ok = prefs.putBytes(g_nextIsA ? "petA" : "petB", buf, n) == n;
  if (ok) g_nextIsA = !g_nextIsA;
  return ok;
}

void appendPast(const char* line) {
  char buf[400];
  size_t n = readPast(buf, sizeof(buf));
  size_t add = std::strlen(line) + 1;
  while (n + add >= sizeof(buf)) {
    char* nl = std::strchr(buf, '\n');
    if (!nl) {
      n = 0;
      break;
    }
    size_t cut = size_t(nl - buf) + 1;
    std::memmove(buf, buf + cut, n - cut + 1);
    n -= cut;
  }
  std::snprintf(buf + n, sizeof(buf) - n, "%s\n", line);
  prefs.putString("past", buf);
}

size_t readPast(char* out, size_t cap) {
  size_t n = prefs.getString("past", out, cap);
  if (!n) out[0] = 0;
  return std::strlen(out);
}

void erase() {
  prefs.remove("petA");
  prefs.remove("petB");
  g_seq = 0;
  g_nextIsA = true;
}

}  // namespace save
```

- [ ] **Step 5: Run full native test suite and ESP32 build, then commit**

Run:
```powershell
& "$env:USERPROFILE\.platformio\penv\Scripts\pio.exe" test -d firmware -e native; if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }; & "$env:USERPROFILE\.platformio\penv\Scripts\pio.exe" run -d firmware -e ttgo
```
Expected: `135/135` native tests PASS (including 3 new `test_save_codec` tests) and `ttgo` build SUCCEEDS.

Commit:
```powershell
git add firmware/lib/pet_core/src/pet_save.h firmware/lib/pet_core/src/pet_save.cpp firmware/src/hal/save.cpp firmware/test/pet_test_helpers.h firmware/test/test_core/core_suites.h firmware/test/test_core/test_save_codec.cpp firmware/test/test_core/test_main.cpp; if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }; git commit -m "Extract pure pet_save codec with native schema 1-9 tests and full sameState"
```

---

### Task 2: Add Wrap-Safe `time_math.h` & Deduplicate Civil Calendar Math

**Files:**
- Create: `firmware/lib/pet_core/src/time_math.h`
- Create: `firmware/test/test_core/test_time_math.cpp`
- Modify: `firmware/test/test_core/core_suites.h`
- Modify: `firmware/test/test_core/test_main.cpp`
- Modify: `firmware/lib/pet_core/src/pet.cpp:751-780`
- Modify: `firmware/src/ui/app.cpp:1298-1305` and `firmware/src/ui/app.cpp:1958`

**Interfaces:**
- Consumes: `<cstdint>` only.
- Produces:
  - `constexpr bool pet::timeReached(uint32_t now, uint32_t deadline)`
  - `constexpr bool pet::inTimeWindow(uint32_t now, uint32_t start, uint32_t end)`
  - `constexpr int32_t pet::daysFromCivil(int y, unsigned m, unsigned d)`
  - `constexpr void pet::civilFromDays(int64_t z, int& y, unsigned& m, unsigned& d)`

- [ ] **Step 1: Write failing `test_time_math.cpp` unit tests**

Add `void run_time_math_tests();` to `firmware/test/test_core/core_suites.h` and call `run_time_math_tests();` in `firmware/test/test_core/test_main.cpp`.

Create `firmware/test/test_core/test_time_math.cpp`:
```cpp
#include <unity.h>

#include "core_suites.h"
#include "time_math.h"

namespace {

void test_time_reached_handles_uint32_wraparound() {
  constexpr uint32_t deadline = 0xFFFFFFF0u;
  TEST_ASSERT_FALSE(pet::timeReached(0xFFFFFFE0u, deadline));
  TEST_ASSERT_TRUE(pet::timeReached(0xFFFFFFF0u, deadline));
  TEST_ASSERT_TRUE(pet::timeReached(0x00000010u, deadline));  // wrapped past UINT32_MAX

  constexpr uint32_t postWrapDeadline = 0x00000020u;
  TEST_ASSERT_FALSE(pet::timeReached(0xFFFFFFF0u, postWrapDeadline));
  TEST_ASSERT_TRUE(pet::timeReached(0x00000020u, postWrapDeadline));
  TEST_ASSERT_TRUE(pet::timeReached(0x00000025u, postWrapDeadline));
}

void test_in_time_window_handles_uint32_wraparound() {
  constexpr uint32_t start = 0xFFFFFFE0u;
  constexpr uint32_t end = 0x00000020u;
  TEST_ASSERT_FALSE(pet::inTimeWindow(0xFFFFFFDFu, start, end));
  TEST_ASSERT_TRUE(pet::inTimeWindow(0xFFFFFFE0u, start, end));
  TEST_ASSERT_TRUE(pet::inTimeWindow(0xFFFFFFFFu, start, end));
  TEST_ASSERT_TRUE(pet::inTimeWindow(0x00000000u, start, end));
  TEST_ASSERT_TRUE(pet::inTimeWindow(0x0000001Fu, start, end));
  TEST_ASSERT_FALSE(pet::inTimeWindow(0x00000020u, start, end));
}

void test_civil_calendar_roundtrip_and_leap_years() {
  TEST_ASSERT_EQUAL_INT32(0, pet::daysFromCivil(1970, 1, 1));
  TEST_ASSERT_EQUAL_INT32(19782, pet::daysFromCivil(2024, 2, 29));  // leap day

  int y = 0;
  unsigned m = 0, d = 0;
  pet::civilFromDays(0, y, m, d);
  TEST_ASSERT_EQUAL_INT(1970, y);
  TEST_ASSERT_EQUAL_UINT32(1u, m);
  TEST_ASSERT_EQUAL_UINT32(1u, d);

  const int32_t z = pet::daysFromCivil(2026, 12, 14);
  pet::civilFromDays(z, y, m, d);
  TEST_ASSERT_EQUAL_INT(2026, y);
  TEST_ASSERT_EQUAL_UINT32(12u, m);
  TEST_ASSERT_EQUAL_UINT32(14u, d);
}

}  // namespace

void run_time_math_tests() {
  UnitySetTestFile(__FILE__);
  RUN_TEST(test_time_reached_handles_uint32_wraparound);
  RUN_TEST(test_in_time_window_handles_uint32_wraparound);
  RUN_TEST(test_civil_calendar_roundtrip_and_leap_years);
}
```

- [ ] **Step 2: Run `test_core` to verify failure on missing `time_math.h`**

Run:
```powershell
& "$env:USERPROFILE\.platformio\penv\Scripts\pio.exe" test -d firmware -e native -f test_core
```
Expected: FAIL with `fatal error: time_math.h: No such file or directory`.

- [ ] **Step 3: Create `firmware/lib/pet_core/src/time_math.h` and deduplicate `pet.cpp` & `app.cpp`**

Create `firmware/lib/pet_core/src/time_math.h`:
```cpp
// Pure C++17 wrap-safe monotonic millisecond helpers and Howard Hinnant civil-calendar math.
#pragma once
#include <cstdint>

namespace pet {

// True when `now` has reached or passed `deadline` modulo 2^32 (valid for deltas < 24.8 days).
constexpr bool timeReached(uint32_t now, uint32_t deadline) {
  return static_cast<int32_t>(now - deadline) >= 0;
}

// True when `now` lies in the half-open interval `[start, end)` modulo 2^32.
constexpr bool inTimeWindow(uint32_t now, uint32_t start, uint32_t end) {
  return static_cast<int32_t>(now - start) >= 0 && static_cast<int32_t>(now - end) < 0;
}

// Days since 1970-01-01 for civil date (year, month 1..12, day 1..31) — Howard Hinnant's algorithm.
constexpr int32_t daysFromCivil(int y, unsigned m, unsigned d) {
  y -= m <= 2;
  const int era = (y >= 0 ? y : y - 399) / 400;
  const unsigned yoe = unsigned(y - era * 400);
  const unsigned doy = (153 * (m > 2 ? m - 3u : m + 9u) + 2) / 5 + d - 1;
  const unsigned doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
  return era * 146097 + int32_t(doe) - 719468;
}

// Civil (year, month 1..12, day 1..31) from days since 1970-01-01 — Howard Hinnant's algorithm.
constexpr void civilFromDays(int64_t z, int& y, unsigned& m, unsigned& d) {
  z += 719468;
  const int64_t era = (z >= 0 ? z : z - 146096) / 146097;
  const unsigned doe = unsigned(z - era * 146097);
  const unsigned yoe = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365;
  y = int(yoe) + int(era) * 400;
  const unsigned doy = doe - (365 * yoe + yoe / 4 - yoe / 100);
  const unsigned mp = (5 * doy + 2) / 153;
  d = doy - (153 * mp + 2) / 5 + 1;
  m = mp < 10 ? mp + 3 : mp - 9;
  y += (m <= 2);
}

}  // namespace pet
```

In `firmware/lib/pet_core/src/pet.cpp`:
- Add `#include "time_math.h"` after `#include "pet.h"`.
- Remove the local `daysFromCivil` and `civilFromDays` definitions in the anonymous namespace at lines `752-780`, keeping only `lastSunday`:
  ```cpp
  namespace {
  int32_t lastSunday(int y, unsigned m, unsigned lastDay) {
    int32_t d = daysFromCivil(y, m, lastDay);
    int32_t wd = (d + 4) % 7;  // 1970-01-01 was a Thursday; 0 = Sunday
    if (wd < 0) wd += 7;
    return d - wd;
  }
  }  // namespace
  ```

In `firmware/src/ui/app.cpp`:
- Add `#include "time_math.h"` next to `#include "motion.h"`.
- Delete local `civilDays(int y, int m, int d)` (`lines 1298-1305`) and replace `civilDays(csYear, csMon, csDay)` in `applyClock` (`line 1958`) with `pet::daysFromCivil(csYear, unsigned(csMon), unsigned(csDay))`.

- [ ] **Step 4: Run native tests and ESP32 build, then commit**

Run:
```powershell
& "$env:USERPROFILE\.platformio\penv\Scripts\pio.exe" test -d firmware -e native; if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }; & "$env:USERPROFILE\.platformio\penv\Scripts\pio.exe" run -d firmware -e ttgo
```
Expected: `138/138` native tests PASS and `ttgo` build SUCCEEDS.

Commit:
```powershell
git add firmware/lib/pet_core/src/time_math.h firmware/lib/pet_core/src/pet.cpp firmware/src/ui/app.cpp firmware/test/test_core/core_suites.h firmware/test/test_core/test_time_math.cpp firmware/test/test_core/test_main.cpp; if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }; git commit -m "Add wrap-safe time_math.h and deduplicate Hinnant civil calendar math"
```

---

### Task 3: Consolidate Personal Bests in `Pet::gameResult(bool won, Game g, uint16_t score = 0)`

**Files:**
- Modify: `firmware/lib/pet_core/src/pet.h:150-152`
- Modify: `firmware/lib/pet_core/src/pet.cpp:690-704`
- Modify: `firmware/test/test_rules/test_main.cpp:1392-1486`

**Interfaces:**
- Consumes: `PetState::{liftBest, danceBest, dripBest}`, `pet::Game`.
- Produces: `bool Pet::gameResult(bool won, Game g, uint16_t score = 0)` (clamps `score` to `255`, updates `liftBest`/`danceBest`/`dripBest` even on a loss, returns `true` iff new personal best).

- [ ] **Step 1: Add failing unit test `test_game_result_updates_personal_bests_and_clamps` in `firmware/test/test_rules/test_main.cpp`**

Add before `int main(int, char**)` in `firmware/test/test_rules/test_main.cpp` and register `RUN_TEST(test_game_result_updates_personal_bests_and_clamps);`:
```cpp
static void test_game_result_updates_personal_bests_and_clamps() {
  freshPet(P);
  // Default 2-arg call keeps best at 0 and returns false
  TEST_ASSERT_FALSE(P.gameResult(true, Game::Lift));
  TEST_ASSERT_EQUAL_UINT8(0, P.s.liftBest);

  // Even on a loss (won = false), beating 0 records a new personal best
  TEST_ASSERT_TRUE(P.gameResult(false, Game::Lift, 1));
  TEST_ASSERT_EQUAL_UINT8(1, P.s.liftBest);
  TEST_ASSERT_FALSE(P.gameResult(false, Game::Lift, 1));  // tie is not a new best

  // Dance & Drip bests + >255 saturation clamp
  TEST_ASSERT_TRUE(P.gameResult(true, Game::Dance, 9));
  TEST_ASSERT_EQUAL_UINT8(9, P.s.danceBest);
  TEST_ASSERT_TRUE(P.gameResult(true, Game::Drip, 300));
  TEST_ASSERT_EQUAL_UINT8(255, P.s.dripBest);

  // Unscored games always return false
  TEST_ASSERT_FALSE(P.gameResult(true, Game::Leaves, 3));
  TEST_ASSERT_FALSE(P.gameResult(true, Game::Echo, 7));
}
```

- [ ] **Step 2: Run `test_rules` to verify failure**

Run:
```powershell
& "$env:USERPROFILE\.platformio\penv\Scripts\pio.exe" test -d firmware -e native -f test_rules
```
Expected: FAIL (`void value not ignored as it ought to be` / `too many arguments to function 'void pet::Pet::gameResult(bool, pet::Game)'`).

- [ ] **Step 3: Update `pet.h` and `pet.cpp`**

In `firmware/lib/pet_core/src/pet.h`, replace line `151`:
```cpp
  bool gameResult(bool won, Game g, uint16_t score = 0);  // favourite game: +5 Joy; updates personal bests
```

In `firmware/lib/pet_core/src/pet.cpp`, replace `Pet::gameResult(bool won, Game g)` (`lines 690-703`) with:
```cpp
bool Pet::gameResult(bool won, Game g, uint16_t score) {
  gameResult(won);
  if (g == favouriteGame()) s.joy = clampAdd(s.joy, 5);
  nudge(Trait::Playful, 2);
  if (g == Game::Lift || g == Game::Dance) {  // a workout: hungrier, a bit sweaty, fitter
    s.full = clampAdd(s.full, -4);
    s.clean = clampAdd(s.clean, g == Game::Dance ? -10 : -6);  // dancing splashes mud about
    s.energy = clampAdd(s.energy, -5);
    if (s.exerciseToday < 2 && !s.sick) s.health = clampAdd(s.health, 3);
    if (s.exerciseToday < 255) ++s.exerciseToday;
    nudge(g == Game::Lift ? Trait::HungryHearted : Trait::Playful, 1);
  }
  if (g == Game::Echo || g == Game::Drip) nudge(Trait::Curious, 1);

  const uint8_t clamped = score > 255 ? 255 : uint8_t(score);
  uint8_t* best = nullptr;
  if (g == Game::Lift) best = &s.liftBest;
  else if (g == Game::Dance) best = &s.danceBest;
  else if (g == Game::Drip) best = &s.dripBest;
  if (best && clamped > *best) {
    *best = clamped;
    return true;
  }
  return false;
}
```

- [ ] **Step 4: Run native tests and ESP32 build, then commit**

Run:
```powershell
& "$env:USERPROFILE\.platformio\penv\Scripts\pio.exe" test -d firmware -e native; if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }; & "$env:USERPROFILE\.platformio\penv\Scripts\pio.exe" run -d firmware -e ttgo
```
Expected: `139/139` native tests PASS and `ttgo` build SUCCEEDS.

Commit:
```powershell
git add firmware/lib/pet_core/src/pet.h firmware/lib/pet_core/src/pet.cpp firmware/test/test_rules/test_main.cpp; if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }; git commit -m "Consolidate personal-best tracking in Pet::gameResult"
```

---

### Task 4: Enable Strict Compiler Warnings, `pio check` (`cppcheck`), `.clang-format` & Zero-Warning Cleanup

**Files:**
- Modify: `firmware/lib/pet_core/library.json`
- Modify: `firmware/platformio.ini`
- Modify: `firmware/src/hal/display_lgfx.cpp:1-8`
- Modify: `firmware/src/ui/app.cpp` (shadowed locals `by`/`d`, unused `now` on `statusStrip`, dead `confirmNew`/`csDays`, uninitialized struct arrays)
- Create: `.clang-format`
- Create: `.clang-format-ignore`

**Interfaces:**
- Consumes: Existing `src/`, `lib/pet_core/`, `test/`.
- Produces: Strict `-std=gnu++17` + warning/error enforcement across `lib/pet_core`, `[env:native]`, and `[env:ttgo]`, plus `pio check -d firmware -e ttgo` and `.clang-format`.

- [ ] **Step 1: Update `firmware/lib/pet_core/library.json`, `firmware/platformio.ini`, and `firmware/src/hal/display_lgfx.cpp`**

Replace `firmware/lib/pet_core/library.json` with:
```json
{
  "name": "pet_core",
  "version": "0.1.0",
  "description": "Pebblit game core: pure C++17, no Arduino headers",
  "build": {
    "flags": [
      "-std=gnu++17",
      "-Wall",
      "-Wextra",
      "-Werror",
      "-Wshadow",
      "-Wnon-virtual-dtor",
      "-Wunused-parameter",
      "-Wsign-compare",
      "-Wformat=2",
      "-Wduplicated-cond",
      "-Wlogical-op",
      "-Wnull-dereference",
      "-Wdouble-promotion"
    ]
  }
}
```

Replace `firmware/platformio.ini` with:
```ini
; Pebblit firmware - LilyGO TTGO TS v1.4 (ESP32-D0WDQ5, ST7735 160x128)
[platformio]
; Short build folder: avoids Windows' 260-char path limit (override via PLATFORMIO_WORKSPACE_DIR for parallel workers)
workspace_dir = ${sysenv.USERPROFILE}/.pio-ws/pebblit
default_envs = ttgo

[common]
strict_cxx_flags =
  -std=gnu++17
  -Wall
  -Wextra
  -Wunused-parameter
  -Wsign-compare
  -Wformat=2
  -Wwrite-strings
  -Wduplicated-cond
  -Wlogical-op
  -Wnull-dereference

[env:ttgo]
platform = espressif32@9.0.0          ; = Arduino-ESP32 4.0.0 on ESP-IDF 6.1.1. Same pin in board_test.
board = esp32dev
framework = arduino
board_build.flash_mode = dio          ; TFT RST is on GPIO9 (a flash pin)
board_build.partitions = huge_app.csv   ; 3 MB app, no OTA. NVS stays at 0x9000 (saves kept)
board_build.f_cpu = 240000000L        ; USB desk pet (user, 2026-12-12): full speed. Battery builds may drop to 80
monitor_speed = 115200
monitor_dtr = 0
monitor_rts = 0
build_flags = -DPET_DEBUG=1
build_src_flags =
  ${common.strict_cxx_flags}
  -Wshadow=local
  -Werror=return-type
  -Werror=format
  -Werror=shadow=local
  -Werror=uninitialized
lib_deps = lovyan03/LovyanGFX@1.3.1
check_tool = cppcheck
check_src_filters =
  +<src/>
  +<lib/pet_core/>
  -<src/gen/>
check_flags =
  cppcheck: --std=c++17 --enable=warning,performance,portability --suppress=unknownMacro
check_skip_packages = yes

[env:native]
platform = native
test_framework = unity
build_flags = -DPET_NATIVE -std=gnu++17
build_src_flags =
  ${common.strict_cxx_flags}
  -Wshadow
  -Wnon-virtual-dtor
  -Werror
lib_compat_mode = strict
lib_ldf_mode = chain
```

In `firmware/src/hal/display_lgfx.cpp`, wrap `#include <LovyanGFX.hpp>` (`lines 3-5`) with:
```cpp
#define LGFX_USE_V1
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wunused-parameter"
#pragma GCC diagnostic ignored "-Wnon-virtual-dtor"
#include <LovyanGFX.hpp>
#pragma GCC diagnostic pop
```

- [ ] **Step 2: Run `pio run -e ttgo` to observe the exact `app.cpp` shadow/unused diagnostics caught by the new flags**

Run:
```powershell
& "$env:USERPROFILE\.platformio\penv\Scripts\pio.exe" run -d firmware -e ttgo
```
Expected: FAIL on `-Werror=shadow=local` (`by` in `drawStage`, `d` in `drawStatus`) and warning on unused parameter `now` in `statusStrip(uint32_t now)`.

- [ ] **Step 3: Clean up warnings, dead globals, and uninitialized struct arrays in `firmware/src/ui/app.cpp`, and add `.clang-format`**

In `firmware/src/ui/app.cpp`:
1. Initialize arrays in `Echo`, `DanceGame`, and `DripGame` (`lines 108-142`):
   - `uint8_t seq[9] = {};`
   - `uint8_t lane[kNotes] = {};` and `uint8_t state[kNotes] = {};`
   - `struct Drop { int16_t x = 0, y = 0; int8_t vy = 0; bool grit = false, active = false; };` and `Drop d[kMax] = {};`
2. Remove dead `csDays = 0` from `line 160` (`int csField = 0, csHour = 12, csMin = 0, csDay = 1, csMon = 1, csYear = 2026;`) and remove `csDays = 0;` from `showClockSet()` (`line 2635`).
3. Change `void statusStrip(uint32_t now)` (`line 367`) to `void statusStrip()` and remove the `now` argument from all 15 call sites (`drawHome`, `drawCarousel`, `drawPantry`, `drawShop`, `drawBrush`, `drawStatus`, `drawSettings`, `drawResetAsk`, `drawWifiSetup`, `drawHatch`, `drawLeaves`, `drawEcho`, `drawLift`, `drawDance`, `drawDrip`, `drawPlayPick`, `drawMotionSetup` — 17 call sites total in `app.cpp`).
4. In `drawStage` (`lines 822-829`), rename `int by = STAGE_PY(PET_LY + (up ? -5 : 9));` to `int barY = STAGE_PY(PET_LY + (up ? -5 : 9));` and update the 5 uses on `lines 824-829` (`barY - 1`, `barY`, `barY + 1`, `barY + 1`, `barY - 1`).
5. In `drawStatus` (`lines 1196-1198`), rename inner `char d[24];` to `char dateStr[24];` (`formatDate(s.hatchEpoch, dateStr, sizeof(dateStr)); snprintf(line, sizeof(line), "hatched %s", dateStr);`).
6. Remove write-only `confirmNew` (`line 1212`: `bool editing = false;`, `line 1914`: `case kItSettings: scene = Scene::Settings; settingsIdx = 0; editing = false; break;`, and delete `confirmNew = false;` from `lines 2205` and `2208`).

Create `.clang-format` at repo root (`d:\Work\Coding\tamagotchi\.clang-format`):
```yaml
BasedOnStyle: Google
Language: Cpp
Standard: c++17
ColumnLimit: 120
IndentWidth: 2
TabWidth: 2
UseTab: Never
AccessModifierOffset: -1
NamespaceIndentation: None
FixNamespaceComments: true
PointerAlignment: Left
DerivePointerAlignment: false
BreakBeforeBraces: Attach
AllowShortFunctionsOnASingleLine: Inline
AllowShortIfStatementsOnASingleLine: WithoutElse
AllowShortCaseLabelsOnASingleLine: true
AllowShortBlocksOnASingleLine: Empty
AllowShortLoopsOnASingleLine: false
SortIncludes: CaseSensitive
IncludeBlocks: Preserve
ReflowComments: false
```

Create `.clang-format-ignore` at repo root:
```text
firmware/src/gen/*
```

- [ ] **Step 4: Verify zero warnings on `native`, `ttgo`, and `pio check`, then commit**

Run:
```powershell
& "$env:USERPROFILE\.platformio\penv\Scripts\pio.exe" test -d firmware -e native; if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }; & "$env:USERPROFILE\.platformio\penv\Scripts\pio.exe" run -d firmware -e ttgo; if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }; & "$env:USERPROFILE\.platformio\penv\Scripts\pio.exe" check -d firmware -e ttgo --fail-on-defect=medium --fail-on-defect=high
```
Expected: All 139 native tests PASS (`-Werror`), `ttgo` firmware builds with 0 warnings on `src/` and `lib/pet_core/`, and `cppcheck` reports 0 medium/high defects.

Commit:
```powershell
git add .clang-format .clang-format-ignore firmware/lib/pet_core/library.json firmware/platformio.ini firmware/src/hal/display_lgfx.cpp firmware/src/ui/app.cpp; if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }; git commit -m "Enable strict C++17 compiler warnings, cppcheck gate, and .clang-format"
```

---

### Task 5: Fix 49.7-Day `millis()` Rollover Timers, Cosmetic Book RNG & 25 fps `Lift`/`Dance` Bug

**Files:**
- Modify: `firmware/src/ui/app.cpp` (`animateSeam`, `drawToast`, `idleFrame`, `drawHome`, `drawHatch`, `openItem`, `handle`, `update`)

**Interfaces:**
- Consumes: `pet::timeReached`, `pet::inTimeWindow` from `time_math.h`.
- Produces: Wrap-safe UI deadlines across `uint32_t` rollover, pure cosmetic book-title RNG, and 25 fps (`40 ms`) frame pacing for all 5 mini-games (`inGame || rolling`).

- [ ] **Step 1: Replace raw `millis()` `<`/`>=` comparisons, `P->rand(4)` book toast, and 8 fps `Lift`/`Dance` check in `firmware/src/ui/app.cpp`**

Apply these targeted fixes in `firmware/src/ui/app.cpp`:
1. **`animateSeam` (`lines 290-294`):** Pass `now` consistently and use `pet::inTimeWindow`:
   ```cpp
   if (greetEndMs != greetStartMs && pet::inTimeWindow(now, greetStartMs, greetEndMs)) {  // glow motif plays on seam
     static const Mood kMotifColour[4] = {{255, 184, 92, 0}, {150, 222, 255, 0}, {255, 140, 132, 0}, {204, 164, 255, 0}};
     uint32_t t = now - greetStartMs;
   ```
2. **`softKeys` (`lines 358-364`):** Use `uint32_t nowMs = millis();` once for both hold-progress bars.
3. **`drawToast` (`line 400`):**
   ```cpp
   if (!toast[0] || pet::timeReached(now, toastUntilMs)) return;
   ```
4. **`idleFrame` (`lines 424-428`):**
   ```cpp
   if (pet::timeReached(now, nextBlinkMs)) {
     blinkUntilMs = now + 140;
     nextBlinkMs = now + 2500 + esp_random() % 4000;
   }
   bool blink = blinkUntilMs != 0 && !pet::timeReached(now, blinkUntilMs);
   ```
5. **`drawHome` (`lines 1006, 1016`) & `handle` (`line 1987`):** Add a small helper above `drawHome`:
   ```cpp
   bool peeking(uint32_t now) { return peekUntilMs != 0 && !pet::timeReached(now, peekUntilMs); }
   ```
   Use `if (peeking(now))` in `drawHome` (`line 1006`), `peeking(now) ? "Hide" : "Look"` (`line 1016`), and `peekUntilMs = peeking(now) ? 0 : (now + 4000 ? now + 4000 : 1);` in `handle` (`line 1987`).
6. **`drawHatch` (`lines 1351, 1358`):** Replace `now < hatchWobbleUntil` with `(hatchWobbleUntil != 0 && !pet::timeReached(now, hatchWobbleUntil))`.
7. **`openItem` `kItRead` (`line 1906`):** Replace `showToast(kBooks[P->rand(4)], now, 3500);` with `showToast(kBooks[esp_random() % 4], now, 3500);` so cosmetic toast text never mutates `PetState::rngState`.
8. **`update` frame-rate gate (`line 2930`):** Replace:
   ```cpp
   uint32_t frameMs = (scene == Scene::Leaves || scene == Scene::Echo || scene == Scene::Drip || rolling) ? kGameFrameMs : kIdleFrameMs;
   ```
   with:
   ```cpp
   uint32_t frameMs = (inGame || rolling) ? kGameFrameMs : kIdleFrameMs;
   ```

- [ ] **Step 2: Run `native` tests, `ttgo` build, and `pio check`, then commit**

Run:
```powershell
& "$env:USERPROFILE\.platformio\penv\Scripts\pio.exe" test -d firmware -e native; if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }; & "$env:USERPROFILE\.platformio\penv\Scripts\pio.exe" run -d firmware -e ttgo; if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }; & "$env:USERPROFILE\.platformio\penv\Scripts\pio.exe" check -d firmware -e ttgo --fail-on-defect=medium --fail-on-defect=high
```
Expected: All checks PASS with zero warnings/defects.

Commit:
```powershell
git add firmware/src/ui/app.cpp; if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }; git commit -m "Fix 49.7-day UI timer wraparound, cosmetic book RNG, and 25 fps Lift/Dance"
```

---

### Task 6: Fix Cross-Core SMP Data Race & Captive-Portal HTML Escaping in `src/hal/net.cpp`

**Files:**
- Modify: `firmware/src/hal/net.cpp`

**Interfaces:**
- Consumes: `<atomic>`, `firmware/src/hal/net.h` (public signatures unchanged).
- Produces: Thread-safe acquire/release synchronization between Core 0 `syncTask` and Core 1 UI/console, sync-guarded `storeCreds()`, and full HTML entity escaping for scanned WiFi SSIDs.

- [ ] **Step 1: Replace `volatile` globals with `std::atomic` and escape SSID HTML in `firmware/src/hal/net.cpp`**

In `firmware/src/hal/net.cpp`:
1. Add `#include <atomic>` and `#include <cstring>`.
2. Replace `lines 14-15`:
   ```cpp
   std::atomic<State> g_state{State::Idle};
   std::atomic<uint32_t> g_epoch{0}, g_rxMs{0}, g_lastOkMs{0};
   ```
3. Snapshot credentials before spawning `syncTask` (or inside `startSync` into immutable task buffers `g_syncSsid`/`g_syncPass` copied only when `g_state != State::Syncing`), and in `syncTask`:
   ```cpp
   char g_syncSsid[33] = "", g_syncPass[65] = "";
   ```
   In `syncTask`: call `WiFi.begin(g_syncSsid, g_syncPass);`, and publish results with release ordering:
   ```cpp
   const uint32_t rx = millis();
   g_rxMs.store(rx, std::memory_order_relaxed);
   radioOff();
   if (e) {
     g_epoch.store(e, std::memory_order_relaxed);
     g_lastOkMs.store(rx ? rx : 1u, std::memory_order_relaxed);
     g_state.store(State::Done, std::memory_order_release);
   } else {
     g_state.store(State::Failed, std::memory_order_release);
   }
   ```
4. In `handleRoot()` (`lines 98-102`), escape `&`, `<`, `>`, `"`:
   ```cpp
   for (int i = 0; i < n && i < 20; ++i) {
     String s = WiFi.SSID(i);
     s.replace("&", "&amp;");
     s.replace("<", "&lt;");
     s.replace(">", "&gt;");
     s.replace("\"", "&quot;");
     opts += "<option>" + s + "</option>";
   }
   ```
5. Update Core 1 readers/writers:
   - `startSync()`:
     ```cpp
     void startSync() {
       State cur = g_state.load(std::memory_order_acquire);
       if (!haveCreds() || cur == State::Syncing || cur == State::SetupAp) return;
       std::snprintf(g_syncSsid, sizeof(g_syncSsid), "%s", g_ssid);
       std::snprintf(g_syncPass, sizeof(g_syncPass), "%s", g_pass);
       g_state.store(State::Syncing, std::memory_order_release);
       if (xTaskCreatePinnedToCore(syncTask, "net", 8192, nullptr, 1, nullptr, 0) != pdPASS) {
         g_state.store(State::Failed, std::memory_order_release);
       }
     }
     ```
   - `state()`: `return g_state.load(std::memory_order_acquire);`
   - `syncedEpochNow()`: `return g_epoch.load(std::memory_order_relaxed) + (millis() - g_rxMs.load(std::memory_order_relaxed)) / 1000;`
   - `ack()`:
     ```cpp
     void ack() {
       State cur = g_state.load(std::memory_order_acquire);
       if (cur == State::Done || cur == State::Failed) g_state.store(State::Idle, std::memory_order_release);
     }
     ```
   - `lastSyncMs()`: `return g_lastOkMs.load(std::memory_order_acquire);`
   - `startSetupAp()`: check `if (g_state.load(std::memory_order_acquire) == State::Syncing) return;` and set `g_state.store(State::SetupAp, std::memory_order_release);`
   - `stopSetupAp()`: `g_state.store(State::Idle, std::memory_order_release);`

- [ ] **Step 2: Build `ttgo` and run `pio check`, then commit**

Run:
```powershell
& "$env:USERPROFILE\.platformio\penv\Scripts\pio.exe" run -d firmware -e ttgo; if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }; & "$env:USERPROFILE\.platformio\penv\Scripts\pio.exe" check -d firmware -e ttgo --fail-on-defect=medium --fail-on-defect=high
```
Expected: `ttgo` build and `cppcheck` SUCCEED with zero warnings/defects.

Commit:
```powershell
git add firmware/src/hal/net.cpp; if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }; git commit -m "Fix cross-core atomic sync and SSID HTML escaping in hal/net"
```

---

### Task 7: Fix Hardware/Schema Doc Drift & Author `AGENTS.md`, `CLAUDE.md`, and `docs/clean_code.md`

**Files:**
- Modify: `firmware/include/board_pins.h:13-15`
- Modify: `firmware/lib/pet_core/src/pet.h:91, 195-197`
- Modify: `HANDOFF.md:58-60, 107-109, 135-136`
- Create: `docs/clean_code.md`
- Create: `AGENTS.md`
- Create: `CLAUDE.md`

**Interfaces:**
- Consumes: Verified hardware facts (`docs/hw_findings.md`), warning/test commands from Tasks 1–6.
- Produces: Authoritative clean-code rules, parallel worker `PLATFORMIO_WORKSPACE_DIR` instructions, and the 10-point adversarial code-review gate for Phases 2–4 and future features.

- [ ] **Step 1: Fix stale/dangerous comments in `board_pins.h`, `pet.h`, and `HANDOFF.md`**

1. In `firmware/include/board_pins.h` (`line 14`), replace `"screen off" = panel sleep only` with:
   ```cpp
   // Brightness is fixed; "screen off" = paint black (NEVER put the TN panel to sleep: SLPIN shows bright white!).
   ```
2. In `firmware/lib/pet_core/src/pet.h`:
   - `line 91`: `// decay accumulators, in 1/32-minute units (see Pet::tick)`
   - `lines 195-197`: Move `// visible burrs (0-4), from Clean` back onto `uint8_t burrs() const;` and document `euSummerTime` accurately (`// EU DST active at UTC epoch`).
3. In `HANDOFF.md`:
   - `line 59`: update `**schema 8**` to `**schema 9** (schemas 1-8 migrate; 9 = rotateMode 0/1/2)`.
   - `lines 107-108`: update Pebble Lift swing/zone note to match commit `ef0aa7c` (`swing 2.2/1.9/1.6 s, green zone ±20/17/14 % around 65 %`).

- [ ] **Step 2: Create `docs/clean_code.md`, `AGENTS.md`, and `CLAUDE.md`**

Create `docs/clean_code.md`:
```markdown
# Pebblit Clean-Code Standards & Adversarial Code-Review Checklist

## 1. One-Way Layer Architecture
1. `firmware/lib/pet_core/` — Pure C++17 simulation, binary save codec, gestures, motion, time math. **Zero** `<Arduino.h>`, `<Preferences.h>`, or `esp_random()`. 100% tested via `pio test -e native`.
2. `firmware/lib/pet_games/` — Pure C++17 mini-game state machines depending only on `pet_core`. Deterministic via `pet::IRng&` and millisecond/fixed-timestep progression. 100% tested via `pio test -e native`.
3. `firmware/src/hal/` — Thin hardware adapters (`display_lgfx`, `save`, `net`, `imu`, `buttons`, `led`, `backlight`). `<LovyanGFX.hpp>` may be `#include`d **only** in `src/hal/display_lgfx.cpp`. Pins come **only** from `include/board_pins.h`.
4. `firmware/src/ui/` — Framebuffer blitting (`gfx`), `AppContext`, stage/weather rendering, thin scene controllers, serial debug console.
5. `firmware/src/main.cpp` — Boot wiring, RTC/NVS clock restore, and main loop only.

## 2. File & Function Size Budgets
- **Target module size:** 100–380 lines.
- **Soft review trigger:** > 450 lines (justify why it is not split).
- **Hard ceiling:** 600 lines (excluding generated `src/gen/*`).
- **Functions:** Keep ≤ 60 lines (except flat `switch` dispatchers); zero nested local shadowing (`-Wshadow` / `-Wshadow=local`).

## 3. Parallel Worker Build Isolation (`PLATFORMIO_WORKSPACE_DIR`)
`firmware/platformio.ini` sets `workspace_dir = ${sysenv.USERPROFILE}/.pio-ws/pebblit` to avoid Windows 260-char path limits. Whenever multiple agent workers run builds or tests concurrently in separate git worktrees/branches, **every worker MUST set a unique workspace directory**:
```powershell
$env:PLATFORMIO_WORKSPACE_DIR = "$env:USERPROFILE\.pio-ws\pebblit-<worker-name>"
```

## 4. Mandatory 10-Point Code-Review Checklist
Every task/PR must pass automated checks (`pio test -d firmware -e native`, `pio run -d firmware -e ttgo`, `pio check -d firmware -e ttgo --fail-on-defect=medium --fail-on-defect=high`) followed by an independent read-only adversarial review checking:
1. **Layer purity:** Zero Arduino/ESP headers in `lib/pet_*`; `<LovyanGFX.hpp>` only in `display_lgfx.cpp`; pins only from `board_pins.h`.
2. **Hardware gotchas:** Never `Wire.begin()`/`SPI.begin()` without explicit pins; never `SLPIN` sleep the ST7735 TN panel (paint black); never `ledcWriteTone`.
3. **Typed IDs:** Named `enum` / `enum class` + `static_assert` for menu items, settings rows, scenes, and palette slots — no parallel raw integer indices.
4. **`millis()` wraparound:** Every `uint32_t` millisecond deadline uses `pet::timeReached` / `pet::inTimeWindow` (with explicit `!= 0` sentinel checks where `0` means inactive).
5. **Save & `PetState` sync:** Persisted enums are append-only; new `PetState` fields bump `pet::kSaveSchema` in `pet_save.h/.cpp`, update `th::sameState()`, add a native schema migration test, and update `HANDOFF.md`.
6. **RNG separation:** Cosmetic UI/weather effects never mutate `PetState::rngState`; deterministic core/game rules use `Pet::rand()` or injected `pet::IRng&` (never `esp_random()`).
7. **Concurrency & memory:** Zero `volatile` for cross-core FreeRTOS sync (`std::atomic` acquire/release only); zero heap allocation on the per-frame render/update path; all struct arrays/fields value-initialized (`= {}`); `float` literals carry `f` suffix (`-Wdouble-promotion`).
8. **Size & warning budgets:** Touched files ≤ 450 lines (hard cap 600); zero compiler warnings; `cppcheck` clean.
9. **Contracts & originality:** All balancing contracts (`test_contracts`) pass; text/art respects `docs/originality.md` and `docs/world_bible.md`; `tools/drive.py` console commands remain intact.
10. **Commit hygiene:** Structural refactors are 100% behavior-preserving and never mixed in the same commit as runtime bug fixes or gameplay tuning.
```

Create `AGENTS.md`:
```markdown
# Agent Engineering Guide — Pebblit

Read [HANDOFF.md](HANDOFF.md) for current project status and hardware facts, and [docs/clean_code.md](docs/clean_code.md) for mandatory module boundaries and the 10-point code-review checklist.

## Shell & Build Commands (Windows PowerShell 5.1)
Do **not** use bash `&&` or `||`. Use `; if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }`.
If running in an isolated worker worktree alongside other workers, first isolate PlatformIO's shared build cache:
```powershell
$env:PLATFORMIO_WORKSPACE_DIR = "$env:USERPROFILE\.pio-ws\pebblit-<worker-id>"
```

Mandatory verification gate before every commit:
```powershell
& "$env:USERPROFILE\.platformio\penv\Scripts\pio.exe" test -d firmware -e native; if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
& "$env:USERPROFILE\.platformio\penv\Scripts\pio.exe" run -d firmware -e ttgo; if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
& "$env:USERPROFILE\.platformio\penv\Scripts\pio.exe" check -d firmware -e ttgo --fail-on-defect=medium --fail-on-defect=high
```

## Non-Negotiable Invariants
- **Hardware:** Never call `Wire.begin()` / `SPI.begin()` without explicit pins from `firmware/include/board_pins.h`. Never sleep the ST7735 TN display (turns white; paint black). Speaker is removed (no sound).
- **Pure Core/Games:** `firmware/lib/pet_core` and `firmware/lib/pet_games` are pure C++17 (no Arduino/ESP headers) and must have native Unity tests in `firmware/test/`.
- **Timers & RNG:** Use `pet::timeReached` / `pet::inTimeWindow` for `uint32_t` ms deadlines (49.7-day wrap). Never mutate `PetState::rngState` for cosmetic UI/weather effects.
- **Saves:** `PetState` serialization lives in `lib/pet_core/src/pet_save.*`. Keep `th::sameState()` and migration tests in lockstep with `kSaveSchema`.
- **Reviews:** Keep handwritten files ≤ 450 lines (600 hard cap), separate structural refactors from behavior changes, and run an independent adversarial review against `docs/clean_code.md` per task/PR.
```

Create `CLAUDE.md`:
```markdown
# Claude Code Instructions — Pebblit

Follow all rules, verification commands, hardware invariants, and review checklists in [AGENTS.md](AGENTS.md) and [docs/clean_code.md](docs/clean_code.md).
```

- [ ] **Step 3: Run full verification gate and commit**

Run:
```powershell
& "$env:USERPROFILE\.platformio\penv\Scripts\pio.exe" test -d firmware -e native; if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }; & "$env:USERPROFILE\.platformio\penv\Scripts\pio.exe" run -d firmware -e ttgo; if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }; & "$env:USERPROFILE\.platformio\penv\Scripts\pio.exe" check -d firmware -e ttgo --fail-on-defect=medium --fail-on-defect=high
```
Expected: All 139 native tests PASS, `ttgo` build SUCCEEDS, `cppcheck` SUCCEEDS.

Commit:
```powershell
git add AGENTS.md CLAUDE.md HANDOFF.md docs/clean_code.md firmware/include/board_pins.h firmware/lib/pet_core/src/pet.h; if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }; git commit -m "Sync hardware/schema docs and add clean-code & adversarial review guidelines"
```
