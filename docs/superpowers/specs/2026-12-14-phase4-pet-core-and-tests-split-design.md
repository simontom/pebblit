# Phase 4 Design Spec: `pet_core` & `test_rules` Domain Decomposition

**Date:** 2026-12-14  
**Prerequisite:** Phase 1 complete (`pet_save`, `time_math.h`, `Pet::gameResult(..., score)`, strict `library.json` `-Werror` flags)  
**Parallelism Contract:** 100% file-disjoint from Phases 2 & 3 — Phase 4 ONLY modifies files inside `firmware/lib/pet_core/src/` and `firmware/test/{pet_test_helpers.h, test_rules/*}`, keeping all public signatures in `pet.h` and `pet::IRng` / `Button` / `Press` / `InputEvent` in `pet_interfaces.h` unchanged.

---

## 1. Purpose & Scope

Phase 4 decomposes the two remaining oversized domain/test files:
1. `firmware/lib/pet_core/src/pet.cpp` (~915 lines) -> **4 cohesive domain `.cpp` files** (160–290 lines each) + a 30-line private `pet_internal.h`, while untangling the covert daily-rollover side effect inside `Pet::addBond(0)` into an explicit private `Pet::rollDay()` method and pruning unused virtual interfaces from `pet_interfaces.h`.
2. `firmware/test/test_rules/test_main.cpp` (~1,510 lines, 90+ tests) -> **4 domain test `.cpp` files** inside the single `test/test_rules/` suite using `UnitySetTestFile(__FILE__)` so failure diagnostics report exact file:line numbers with **zero extra Windows SCons binary link passes**.

---

## 2. `lib/pet_core` Decomposition Design

### 2.1 Public Header Hygiene (`pet.h` & `pet_interfaces.h`)
- **`pet.h` (~240 lines):** Public API, `PetState`, and enums remain 100% unchanged (preserving binary save schema 9 and zero `#include` churn across `src/`, `lib/pet_games/`, and `test/`). Adds one private member declaration: `void rollDay();`.
- **`pet_interfaces.h` (~35 lines):** Prunes dead, unused virtual interfaces (`IClock`, `IStore`, `Cue`, `ISound`, `Rgb`, `MoodLight`), retaining `class IRng`, `enum class Button`, `enum class Press`, and `struct InputEvent` (actively consumed by `pcg32`, `gestures`, and `lib/pet_games`).

### 2.2 Explicit `Pet::rollDay()` Cleanup
- Currently `Pet::addBond(uint8_t n)` compares `s.tick / 1440 != s.bondDay` and resets `bondToday`, `nuzzleToday`, `exerciseToday`, and `dewToday`, forcing `addDew()` and `nuzzle()` to call `addBond(0)` solely for its side effect.
- Extract `void Pet::rollDay()` and invoke it at the top of `addBond()`, `addDew()`, `nuzzle()`, and the workout branch of `gameResult(bool, Game, uint16_t)` so daily caps never depend on call ordering.

### 2.3 Four Cohesive Domain Translation Units (`firmware/lib/pet_core/src/`)

| File | Approx Lines | Methods & Helpers Owned |
|---|---|---|
| `pet_internal.h` | ~30 lines | `namespace pet::detail`: `kUnit = 32`, `kBedtimeUnit = 12`, `inline uint8_t clampAdd(uint8_t v, int d, int hi = 100)`, `inline Reaction blocked(const PetState& s)`. |
| `pet_time.cpp` | ~155 lines | `Pet::advanceTo`, `Pet::inQuietHours`, `lastSunday` (using `pet::daysFromCivil` / `pet::civilFromDays` from `time_math.h`), `Pet::euSummerTime`, `Pet::updateTz`, `Pet::season`, `Pet::weatherBlock`, `Pet::weather`, `Pet::setSeasonOverride`, `Pet::setWeatherOverride`, `seasonName`, `weatherName`. |
| `pet_sim.cpp` | ~275 lines | `fullnessPeriod`, `Pet::halfRate`, `Pet::tick`, `Pet::updateSleep`, `Pet::decay`, `Pet::updateHealthStates`, `Pet::needActive`, `Pet::updateCalls`, `Pet::resolveCall`, `Pet::sampleLedger`, `Pet::setScreenOn`, `Pet::input`, `Pet::markShown`, `Pet::topNeed`, `Pet::needCount`, `Pet::burrs`, `needName`. |
| `pet_care.cpp` | ~285 lines | `Pet::rollDay`, `Pet::addBond`, `Pet::addDew`, `Pet::motionDew`, `Pet::buyBerry`, `Pet::buyOrSelectTheme`, `Pet::buyMysteryPebble`, `themeName`, `themeCost`, `Pet::gentle`, `Pet::feedCracker`, `Pet::feedRaindrop`, `Pet::feedBerry`, `Pet::brushSweep`, `Pet::tuckIntoBed`, `Pet::wake`, `Pet::mend`, `Pet::nuzzle`, `Pet::readBook`, `Pet::canPlay`, `Pet::gameResult(bool)`, `Pet::gameResult(bool, Game, uint16_t)`, `Pet::shaken`, `Pet::shakeOffSnow`. |
| `pet_life.cpp` | ~205 lines | `Pet::seed`, `Pet::rand`, `Pet::hatch`, `Pet::attentive`, `Pet::leaningAdult`, `Pet::updateStage`, `stageName`, `Pet::sendOffOffered`, `Pet::sendOffLater`, `Pet::nudge`, `Pet::dominant`, `Pet::favouriteFood`, `Pet::favouriteGame`, `Pet::earlyBird`, `Pet::noteCheckIn`, `Pet::usualHourScore`, `Pet::takeSouvenir`, `Pet::souvenirCount`, `Pet::awardSouvenir`, `souvenirName`, `Pet::motif`, `Pet::packMotifHead`. |

*(Original `firmware/lib/pet_core/src/pet.cpp` is removed via `git rm` once the 4 files compile and link cleanly.)*

---

## 3. `test/test_rules/` Multi-TU Single-Binary Design

To keep `pio test -e native` fast on Windows (avoiding ~2 s of SCons + MinGW link overhead per extra `test_*` directory), `firmware/test/test_rules/` remains **one** PlatformIO test suite split across 5 focused files:
- `rules_suites.h` (~25 lines): inline `run(Pet& p, uint32_t minutes, bool attend = false)` helper + declarations for the 4 domain runner functions.
- `rules_sim.cpp` (~445 lines): decay rates, clamping, burrs, auto-nap/bed/bedtime, Sniffles, Dormant & revival (33 tests). Calls `UnitySetTestFile(__FILE__);` before `RUN_TEST(...)`.
- `rules_time_calls.cpp` (~395 lines): catch-up, clock rebase, pause, need thresholds/priority, call aging/seen/answered/unanswered, quiet hours, EU DST, seasons & weather (29 tests). Calls `UnitySetTestFile(__FILE__);`.
- `rules_care_shop.cpp` (~285 lines): meal/snack refusals, asleep blocks, bond & nuzzle daily caps, `rollDay` independence, Dew & shop, `readBook`, exercise, `gameResult(..., score)` personal bests, weather gameplay bonuses (13 tests). Calls `UnitySetTestFile(__FILE__);`.
- `rules_life_traits.cpp` (~380 lines): stage clock, 4-way adult branching, Elder & send-off, inheritance, wandering & souvenirs, routine histogram, glow motif, personality traits & chronotype (16 tests). Calls `UnitySetTestFile(__FILE__);`.
- `test_main.cpp` (~30 lines): `setUp()`, `tearDown()`, `main()` invoking all 4 domain runners inside `UNITY_BEGIN()` / `UNITY_END()`.

---

## 4. Verification Criteria
- Exact test count parity: total native test cases executed in `test_rules` equals baseline (`89` + Phase 1 personal-best tests + Phase 4 `rollDay` tests) with zero dropped `RUN_TEST` calls.
- Every `.cpp` file in `lib/pet_core/src/` is ≤ 300 lines; every `.cpp` file in `test/test_rules/` is ≤ 460 lines.
- `pio test -d firmware -e native`, `pio run -d firmware -e ttgo`, and `pio check -d firmware -e ttgo` all succeed with zero warnings (`-Werror`).
