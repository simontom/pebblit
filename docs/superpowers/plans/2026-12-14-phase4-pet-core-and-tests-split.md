# Phase 4: `pet_core` & `test_rules` Domain Decomposition Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Decompose `firmware/lib/pet_core/src/pet.cpp` (~915 lines) into 4 cohesive domain translation units (`pet_time`, `pet_sim`, `pet_care`, `pet_life` ≤ 295 lines each), decouple daily counter rollover via `Pet::rollDay()`, prune unused virtual interfaces from `pet_interfaces.h`, and split `firmware/test/test_rules/test_main.cpp` (~1,510 lines) into 4 domain test files inside one fast SCons binary.

**Architecture:** Preserve `firmware/lib/pet_core/src/pet.h` public API 100% unchanged (adding only private `void rollDay();`) and share internal `pet::detail` helpers via a 30-line private `pet_internal.h`. Keep `test/test_rules/` as a single PlatformIO Unity test suite compiled from 4 domain `.cpp` files calling `UnitySetTestFile(__FILE__)`, avoiding multi-suite SCons link overhead on Windows while keeping every file ≤ 460 lines.

**Tech Stack:** Pure C++17 (`-Wall -Wextra -Werror -Wshadow -Wnon-virtual-dtor -Wdouble-promotion`), PlatformIO (`native` WinLibs MinGW GCC + `ttgo` ESP32), Unity 2.6.1, `cppcheck`.

**Spec:** `docs/superpowers/specs/2026-12-14-phase4-pet-core-and-tests-split-design.md`

## Global Constraints

- **Shell & Tooling (Windows PowerShell 5.1):** Never use bash `&&` or `||`. Chain commands with `; if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }`. Invoke PlatformIO as `& "$env:USERPROFILE\.platformio\penv\Scripts\pio.exe"`.
- **Parallel Worker Build Isolation:** Phase 4 is designed to run concurrently in a separate worker worktree alongside Track A (Phases 2 -> 3). If running in an isolated worktree, set `$env:PLATFORMIO_WORKSPACE_DIR = "$env:USERPROFILE\.pio-ws\pebblit-<worker-id>"` before invoking `pio`.
- **Parallelism File-Disjointness Rule:** Touch **ONLY** `firmware/lib/pet_core/src/{pet.h, pet_interfaces.h, pet_internal.h, pet_time.cpp, pet_sim.cpp, pet_care.cpp, pet_life.cpp, pet.cpp}` and `firmware/test/test_rules/*`. Do **NOT** modify `firmware/platformio.ini`, `firmware/src/*`, `firmware/lib/pet_games/*`, `firmware/test/test_core/*`, or `firmware/test/test_games/*`.
- **Public ABI & Interface Preservation:** All public methods, types, and default member initializers in `pet.h` MUST remain identical, and `pet::IRng`, `pet::Button`, `pet::Press`, and `pet::InputEvent` MUST remain in `pet_interfaces.h`.

---

## File Structure

- **Modify:** `firmware/lib/pet_core/src/pet.h` — Add private `void rollDay();` declaration (zero public API change).
- **Modify:** `firmware/lib/pet_core/src/pet_interfaces.h` — Remove unused `IClock`, `IStore`, `Cue`, `ISound`, `Rgb`, `MoodLight`; keep `IRng`, `Button`, `Press`, `InputEvent`.
- **Create:** `firmware/lib/pet_core/src/pet_internal.h` (~30 lines) — `namespace pet::detail` internal constants (`kUnit = 32`, `kBedtimeUnit = 12`) and inline helpers (`clampAdd`, `blocked`).
- **Create:** `firmware/lib/pet_core/src/pet_time.cpp` (~155 lines) — Wall-clock catch-up, quiet hours, EU DST, calendar seasons & deterministic weather.
- **Create:** `firmware/lib/pet_core/src/pet_sim.cpp` (~275 lines) — 1-minute `tick`, sleep transitions, stat decay, Sniffles/Dormant health states, need calls, ledger sampling, UI queries.
- **Create:** `firmware/lib/pet_core/src/pet_care.cpp` (~290 lines) — `rollDay`, bond, Dew & shop, revival `gentle`, and all player/game/weather care actions.
- **Create:** `firmware/lib/pet_core/src/pet_life.cpp` (~205 lines) — RNG `seed`/`rand`, `hatch`, stage evolution & 4-way branching, send-off, personality traits, routine histogram, souvenirs & glow motif.
- **Delete:** `firmware/lib/pet_core/src/pet.cpp` (replaced by the 4 cohesive TUs above).
- **Create:** `firmware/test/test_rules/rules_suites.h` (~45 lines) — Shared inline test fixtures (`run`, `goDormant`, `careAtStart`, `makeHungry`) and declarations for the 4 domain test runners.
- **Create:** `firmware/test/test_rules/rules_sim.cpp` (~445 lines) — 33 simulation, sleep, Sniffles & Dormant tests.
- **Create:** `firmware/test/test_rules/rules_time_calls.cpp` (~395 lines) — 29 catch-up, clock, call-aging, quiet-hour, EU DST & season/weather tests.
- **Create:** `firmware/test/test_rules/rules_care_shop.cpp` (~295 lines) — 13 care refusal, bond/nuzzle cap, `rollDay`, Dew/shop, book, workout, personal-best & weather-bonus tests.
- **Create:** `firmware/test/test_rules/rules_life_traits.cpp` (~380 lines) — 16 lifecycle, 4-way branching, Elder/send-off, wandering/souvenirs, routine, motif & personality tests.
- **Modify:** `firmware/test/test_rules/test_main.cpp` (~30 lines) — Slim Unity runner calling the 4 domain suites (91 total `RUN_TEST`s).

---

### Task 1: Extract `Pet::rollDay()` & Prune Dead Virtual Interfaces in `pet_interfaces.h`

**Files:**
- Modify: `firmware/lib/pet_core/src/pet.h:225-229`
- Modify: `firmware/lib/pet_core/src/pet.cpp:454-477, 633-647, 690-704`
- Modify: `firmware/lib/pet_core/src/pet_interfaces.h`
- Modify: `firmware/test/test_rules/test_main.cpp`

**Interfaces:**
- Consumes: `PetState::{tick, bondDay, bondToday, nuzzleToday, exerciseToday, dewToday}`.
- Produces: Private `void Pet::rollDay();` decoupling daily counter resets from `addBond(0)`, and lean `pet_interfaces.h` retaining `IRng`, `Button`, `Press`, `InputEvent`.

- [ ] **Step 1: Add unit test `test_roll_day_resets_daily_caps_independently_of_bond` in `firmware/test/test_rules/test_main.cpp`**

Add before `int main(int, char**)` and register `RUN_TEST(test_roll_day_resets_daily_caps_independently_of_bond);`:
```cpp
static void test_roll_day_resets_daily_caps_independently_of_bond() {
  freshPet(P);
  P.s.bondDay = 0;
  P.s.bondToday = 15;
  P.s.nuzzleToday = 5;
  P.s.exerciseToday = 2;
  P.s.dewToday = rules::kDewDailyCap;

  // Advance across day boundary (tick >= 1440) and trigger motionDew() without calling addBond(>0)
  P.s.tick = 1440;
  uint16_t dewBefore = P.s.dew;
  P.motionDew();
  TEST_ASSERT_EQUAL_UINT32(1u, P.s.bondDay);
  TEST_ASSERT_EQUAL_UINT8(0, P.s.bondToday);
  TEST_ASSERT_EQUAL_UINT8(0, P.s.nuzzleToday);
  TEST_ASSERT_EQUAL_UINT8(0, P.s.exerciseToday);
  TEST_ASSERT_EQUAL_UINT8(1, P.s.dewToday);
  TEST_ASSERT_EQUAL_UINT16(dewBefore + 1, P.s.dew);
}
```

- [ ] **Step 2: Add private `void rollDay();` to `pet.h` / `pet.cpp` and prune unused interfaces from `pet_interfaces.h`**

In `firmware/lib/pet_core/src/pet.h`, add `void rollDay();` next to `void addBond(uint8_t n);`.

In `firmware/lib/pet_core/src/pet.cpp`, implement `Pet::rollDay()` and replace `addBond(0)` side-effect calls:
```cpp
void Pet::rollDay() {
  uint32_t day = s.tick / 1440;
  if (day != s.bondDay) {
    s.bondDay = day;
    s.bondToday = 0;
    s.nuzzleToday = 0;
    s.exerciseToday = 0;
    s.dewToday = 0;
  }
}

void Pet::addBond(uint8_t n) {
  rollDay();
  if (s.bondToday >= 15) return;
  if (s.bondToday + n > 15) n = 15 - s.bondToday;
  s.bondToday += n;
  s.bond = uint8_t(s.bond + n > 255 ? 255 : s.bond + n);
}

void Pet::addDew(uint8_t n) {
  rollDay();
  if (s.dewToday >= rules::kDewDailyCap) return;
  if (s.dewToday + n > rules::kDewDailyCap) n = rules::kDewDailyCap - s.dewToday;
  s.dewToday += n;
  uint32_t next = uint32_t(s.dew) + n;
  s.dew = uint16_t(next > 9999 ? 9999 : next);
}
```
Also replace `addBond(0);` in `Pet::nuzzle()` with `rollDay();` and call `rollDay();` at the start of the `if (g == Game::Lift || g == Game::Dance)` block in `Pet::gameResult(bool, Game, uint16_t)`.

Replace `firmware/lib/pet_core/src/pet_interfaces.h` with only the active interfaces:
```cpp
// Pebblit core <-> hardware/game boundary. Pure C++17: no Arduino headers.
#pragma once
#include <cstdint>

namespace pet {

class IRng {
 public:
  virtual ~IRng() = default;
  virtual uint32_t next() = 0;
  // Uniform in [0, bound) without modulo bias. bound 0 returns 0.
  uint32_t below(uint32_t bound);
};

enum class Button : uint8_t { Left, Mid, Right };
// Down/Up: debounced edges. Short: released before any Long/Repeat. Long: MIDDLE held 600 ms (once).
// Repeat: LEFT/RIGHT held 400 ms, then every 125 ms. NuzzleStart/NuzzleEnd: LEFT held > 300 ms / release.
// DevMenu: MIDDLE+RIGHT already held at the first sample after boot (button = Mid). See gestures.h.
enum class Press : uint8_t { Down, Up, Short, Long, Repeat, NuzzleStart, NuzzleEnd, DevMenu };

struct InputEvent {
  Button button;
  Press press;
  uint32_t atMs;
};

}  // namespace pet
```

- [ ] **Step 3: Run `native` tests, `ttgo` build, and `pio check`, then commit**

Run:
```powershell
& "$env:USERPROFILE\.platformio\penv\Scripts\pio.exe" test -d firmware -e native; if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }; & "$env:USERPROFILE\.platformio\penv\Scripts\pio.exe" run -d firmware -e ttgo; if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }; & "$env:USERPROFILE\.platformio\penv\Scripts\pio.exe" check -d firmware -e ttgo --fail-on-defect=medium --fail-on-defect=high
```
Expected: All native tests PASS (including `91` tests in `test_rules`), `ttgo` build SUCCEEDS, `cppcheck` SUCCEEDS.

Commit:
```powershell
git add firmware/lib/pet_core/src/pet.h firmware/lib/pet_core/src/pet.cpp firmware/lib/pet_core/src/pet_interfaces.h firmware/test/test_rules/test_main.cpp; if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }; git commit -m "Extract explicit Pet::rollDay and prune unused virtual HAL interfaces"
```

---

### Task 2: Split `pet.cpp` (~915 Lines) into 4 Cohesive Domain Translation Units

**Files:**
- Create: `firmware/lib/pet_core/src/pet_internal.h`
- Create: `firmware/lib/pet_core/src/pet_time.cpp`
- Create: `firmware/lib/pet_core/src/pet_sim.cpp`
- Create: `firmware/lib/pet_core/src/pet_care.cpp`
- Create: `firmware/lib/pet_core/src/pet_life.cpp`
- Delete: `firmware/lib/pet_core/src/pet.cpp`

**Interfaces:**
- Consumes: `pet.h`, `time_math.h`, `pcg32.h`.
- Produces: Complete definitions for every method and free function declared in `pet.h`, partitioned across 4 focused `.cpp` files (≤ 295 lines each).

- [ ] **Step 1: Create `firmware/lib/pet_core/src/pet_internal.h`**

```cpp
// Internal helpers shared across pet_core domain translation units.
#pragma once
#include <cstdint>

#include "pet.h"

namespace pet::detail {

// Decay accumulators count in 1/32 minute: awake = 32/min, half rate = 16, bedtime = 12 (3/8), Sniffles x1.25.
constexpr uint16_t kUnit = 32;
constexpr uint16_t kBedtimeUnit = kUnit * 3 / 8;

inline uint8_t clampAdd(uint8_t v, int d, int hi = 100) {
  int r = int(v) + d;
  if (r < 0) r = 0;
  if (r > hi) r = hi;
  return uint8_t(r);
}

inline Reaction blocked(const PetState& s) {
  if (s.dormant) return Reaction::Dormant;
  if (s.sleep != Sleep::Awake) return Reaction::Asleep;
  return Reaction::Ok;
}

}  // namespace pet::detail
```

- [ ] **Step 2: Partition all `pet.cpp` definitions across `pet_time.cpp`, `pet_sim.cpp`, `pet_care.cpp`, and `pet_life.cpp`, then remove `pet.cpp`**

Move every function from `firmware/lib/pet_core/src/pet.cpp` verbatim (importing `using detail::clampAdd; using detail::blocked; using detail::kUnit; using detail::kBedtimeUnit;` where needed) into these exact 4 files:

1. **`firmware/lib/pet_core/src/pet_time.cpp`:**
   - `#include "pet.h"`, `#include "pcg32.h"`, `#include "time_math.h"`
   - Anonymous helper: `lastSunday(int y, unsigned m, unsigned lastDay)`
   - Methods & free functions: `Pet::advanceTo`, `Pet::inQuietHours`, `Pet::euSummerTime`, `Pet::updateTz`, `Pet::season`, `Pet::weatherBlock`, `Pet::weather`, `Pet::setSeasonOverride`, `Pet::setWeatherOverride`, `seasonName`, `weatherName`.

2. **`firmware/lib/pet_core/src/pet_sim.cpp`:**
   - `#include "pet_internal.h"`
   - Anonymous helper: `fullnessPeriod(Stage st)`
   - Methods & free functions: `Pet::halfRate`, `Pet::tick`, `Pet::updateSleep`, `Pet::decay`, `Pet::updateHealthStates`, `Pet::needActive`, `Pet::updateCalls`, `Pet::resolveCall`, `Pet::sampleLedger`, `Pet::setScreenOn`, `Pet::input`, `Pet::markShown`, `Pet::topNeed`, `Pet::needCount`, `Pet::burrs`, `needName`.

3. **`firmware/lib/pet_core/src/pet_care.cpp`:**
   - `#include "pet_internal.h"`
   - Methods & free functions: `themeName`, `themeCost`, `Pet::rollDay`, `Pet::addBond`, `Pet::addDew`, `Pet::motionDew`, `Pet::buyBerry`, `Pet::buyOrSelectTheme`, `Pet::buyMysteryPebble`, `Pet::gentle`, `Pet::feedCracker`, `Pet::feedRaindrop`, `Pet::feedBerry`, `Pet::brushSweep`, `Pet::tuckIntoBed`, `Pet::wake`, `Pet::mend`, `Pet::nuzzle`, `Pet::readBook`, `Pet::canPlay`, `Pet::shaken`, `Pet::shakeOffSnow`, `Pet::gameResult(bool)`, `Pet::gameResult(bool, Game, uint16_t)`.

4. **`firmware/lib/pet_core/src/pet_life.cpp`:**
   - `#include "pet_internal.h"`, `#include "pcg32.h"`
   - Methods & free functions: `souvenirName`, `stageName`, `Pet::takeSouvenir`, `Pet::souvenirCount`, `Pet::awardSouvenir`, `Pet::attentive`, `Pet::leaningAdult`, `Pet::updateStage`, `Pet::hatch`, `Pet::rand`, `Pet::seed`, `Pet::nudge`, `Pet::dominant`, `Pet::favouriteFood`, `Pet::favouriteGame`, `Pet::earlyBird`, `Pet::sendOffOffered`, `Pet::sendOffLater`, `Pet::noteCheckIn`, `Pet::usualHourScore`, `Pet::packMotifHead`, `Pet::motif`.

Remove `firmware/lib/pet_core/src/pet.cpp`:
```powershell
git rm firmware/lib/pet_core/src/pet.cpp
```

- [ ] **Step 3: Verify file line counts (≤ 300 lines), `native` tests, `ttgo` build, and `pio check`, then commit**

Run:
```powershell
Get-ChildItem -Path firmware\lib\pet_core\src -Filter *.cpp | ForEach-Object {
  $lines = (Get-Content $_.FullName | Measure-Object -Line).Lines
  [PSCustomObject]@{ File = $_.Name; Lines = $lines }
} | Format-Table -AutoSize
& "$env:USERPROFILE\.platformio\penv\Scripts\pio.exe" test -d firmware -e native; if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
& "$env:USERPROFILE\.platformio\penv\Scripts\pio.exe" run -d firmware -e ttgo; if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
& "$env:USERPROFILE\.platformio\penv\Scripts\pio.exe" check -d firmware -e ttgo --fail-on-defect=medium --fail-on-defect=high
```
Expected: Every `.cpp` in `firmware/lib/pet_core/src/` is ≤ 300 lines; all native tests, `ttgo` build, and `cppcheck` PASS with zero warnings (`-Werror`).

Commit:
```powershell
git add firmware/lib/pet_core/src/pet_internal.h firmware/lib/pet_core/src/pet_time.cpp firmware/lib/pet_core/src/pet_sim.cpp firmware/lib/pet_core/src/pet_care.cpp firmware/lib/pet_core/src/pet_life.cpp; if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }; git commit -m "Split pet.cpp into pet_time, pet_sim, pet_care, and pet_life domain modules"
```

---

### Task 3: Split `test/test_rules/test_main.cpp` (~1,510 Lines) into 4 Domain Test Files

**Files:**
- Create: `firmware/test/test_rules/rules_suites.h`
- Create: `firmware/test/test_rules/rules_sim.cpp`
- Create: `firmware/test/test_rules/rules_time_calls.cpp`
- Create: `firmware/test/test_rules/rules_care_shop.cpp`
- Create: `firmware/test/test_rules/rules_life_traits.cpp`
- Modify: `firmware/test/test_rules/test_main.cpp`

**Interfaces:**
- Consumes: `../pet_test_helpers.h`, `<unity.h>`.
- Produces: 4 focused domain test files inside `firmware/test/test_rules/` (≤ 460 lines each) executing all **91** `test_rules` test cases in a single fast Unity binary with exact per-file `UnitySetTestFile(__FILE__)` reporting.

- [ ] **Step 1: Create `firmware/test/test_rules/rules_suites.h` with shared test fixtures**

Create `firmware/test/test_rules/rules_suites.h`:
```cpp
#pragma once
#include <unity.h>

#include "../pet_test_helpers.h"

namespace rules_th {

inline void run(pet::Pet& p, uint32_t minutes, bool attend = false) {
  if (attend) p.setScreenOn(true);
  for (uint32_t i = 0; i < minutes; ++i) {
    if (attend) p.input();
    p.advanceTo(p.s.lastSimEpoch + 60);
  }
}

inline void goDormant(pet::Pet& p) {
  p.s.health = 1;
  p.s.full = 0;
  p.s.accHealth = 14 * 32;
  run(p, 1);
  TEST_ASSERT_TRUE(p.s.dormant);
}

}  // namespace rules_th

void run_rules_sim_tests();
void run_rules_time_calls_tests();
void run_rules_care_shop_tests();
void run_rules_life_traits_tests();
```

- [ ] **Step 2: Partition all 91 `test_*` functions into the 4 `rules_*.cpp` files and slim `test_main.cpp`**

Each `rules_*.cpp` file defines a file-local `static pet::Pet P;`, `using namespace pet; using namespace th; using rules_th::run; using rules_th::goDormant;`, and starts its runner with `UnitySetTestFile(__FILE__);`:

1. **`firmware/test/test_rules/rules_sim.cpp` (33 `RUN_TEST`s):**
   - Decay, clamping & burrs (14): `test_fullness_decay_by_stage`, `test_joy_decay_rates`, `test_daydreaming_halves_joy`, `test_screen_on_is_not_daydreaming`, `test_energy_rates`, `test_half_rate_asleep`, `test_bedtime_in_quiet_hours_runs_at_3_8_rate`, `test_clamping`, `test_health_decays_when_a_stat_is_low_and_recovers_when_all_good`, `test_no_decay_before_hatch`, `test_meal_schedules_burr_event_2_to_3h_later`, `test_burr_events_capped_at_two_pending`, `test_snacks_do_not_schedule_burrs`, `test_burrs_visible_from_clean`.
   - Sleep & auto-nap (6): `test_auto_nap_starts_after_20_idle_min_below_30`, `test_no_auto_nap_while_attended_or_energy_30`, `test_auto_nap_ends_at_70_or_on_input`, `test_energy_zero_forces_nap_immediately`, `test_energy_clamped_at_zero`, `test_bed_lasts_until_energy_90`.
   - Sniffles & Dormant/revive (13): `test_sniffles_from_4h_low_clean`, `test_sniffles_low_clean_needs_unbroken_4h`, `test_sniffles_from_low_health`, `test_sniffles_not_while_disarmed_or_immune`, `test_sniffles_hysteresis_rearms_above_45`, `test_sniffles_decay_25_percent_faster`, `test_sniffles_cure_needs_tea_and_30_min_rest`, `test_sniffles_cure_rest_with_high_energy`, `test_immunity_runs_on_lived_time`, `test_dormant_at_health_zero_freezes_everything`, `test_revive_with_3_gentle_actions`, `test_revive_window_is_60_min`, `test_revive_ignores_nuzzle_daily_cap`. *(Total in `rules_sim.cpp`: 33 tests.)*

2. **`firmware/test/test_rules/rules_time_calls.cpp` (29 `RUN_TEST`s + local helpers `careAtStart`, `makeHungry`):**
   - Catch-up, clock & pause (9): `test_catch_up_10h_equals_600_steps`, `test_catch_up_carries_the_seconds_remainder`, `test_catch_up_capped_at_72h`, `test_unanchored_new_pet_does_not_catch_up`, `test_negative_elapsed_never_runs`, `test_cold_boot_then_clock_set_5_days_later`, `test_clock_stepped_back_1h_changes_nothing`, `test_clock_plus_90s_correction_adds_no_ticks`, `test_pause_freezes_everything`.
   - Needs & calls (11): `test_need_thresholds`, `test_need_priority`, `test_asleep_only_shows_sick`, `test_led_only_or_screen_off_never_counts_as_seen`, `test_unanswered_after_90_min_shown`, `test_shown_and_answered_counts_and_bonds`, `test_screen_on_occasions_counted_once_each`, `test_unanswered_clock_paused_while_asleep`, `test_unanswered_clock_paused_in_quiet_hours`, `test_unanswered_clock_paused_while_paused`, `test_tired_never_becomes_unanswered`.
   - Quiet hours, EU DST, seasons & weather (9): `test_quiet_hours_across_midnight_known_and_approx`, `test_quiet_hours_never_without_clock`, `test_quiet_hours_respect_tz_and_non_wrapping_window`, `test_bedtime_follows_clock_state`, `test_woken_in_quiet_hours_goes_back_after_20_idle_min`, `test_eu_summer_time_boundaries`, `test_season_from_calendar_months_and_clockless`, `test_weather_deterministic_and_season_weights`, `test_weather_and_season_overrides`.

3. **`firmware/test/test_rules/rules_care_shop.cpp` (13 `RUN_TEST`s):**
   - Care refusals & blocks (4): `test_snack_refusal_after_3_in_4h`, `test_full_refusal`, `test_actions_blocked_while_asleep`, `test_games_refused_below_15`.
   - Bond, `rollDay`, Dew/shop, book, workouts, personal bests & weather bonuses (9): `test_bond_nuzzle_cap_5_per_day`, `test_bond_daily_cap_15`, `test_bond_saturates_at_255`, `test_roll_day_resets_daily_caps_independently_of_bond`, `test_dew_earning_daily_cap_and_shop`, `test_read_book`, `test_exercise_costs_and_health_cap`, `test_game_result_updates_personal_bests_and_clamps`, `test_weather_gameplay_bonuses`.

4. **`firmware/test/test_rules/rules_life_traits.cpp` (16 `RUN_TEST`s + local helper `adultWith`):**
   - Lifecycle, branching, Elder, send-off & souvenirs (11): `test_stage_clock`, `test_stage_clock_frozen_while_dormant`, `test_branching`, `test_second_axis_skimmer_and_driftle`, `test_milestone_souvenirs_on_adult_and_elder`, `test_hatch_resets_ledger_and_samples_hourly`, `test_sendoff_offered_after_10_adult_days_and_retries_after_3`, `test_adult_becomes_elder_after_10_days`, `test_graduate_inherits_trait`, `test_wanders_off_after_48h_dormant_and_returns_with_souvenir`, `test_pause_never_counts_toward_wandering`.
   - Routine, motif & personality traits (5): `test_routine_histogram_marks_usual_hours`, `test_glow_motif_deterministic_and_seed_dependent`, `test_traits_leaning_favourites_and_decay`, `test_two_pets_can_differ_in_personality`, `test_chronotype_from_routine`.

Replace `firmware/test/test_rules/test_main.cpp` with:
```cpp
// Native unit test runner for pet_core game rules (PLAN.md 7.1).
#include <unity.h>

#include "rules_suites.h"

void setUp() {}
void tearDown() {}

int main(int, char**) {
  UNITY_BEGIN();
  run_rules_sim_tests();
  run_rules_time_calls_tests();
  run_rules_care_shop_tests();
  run_rules_life_traits_tests();
  return UNITY_END();
}
```
*(33 + 29 + 13 + 16 = **91 `RUN_TEST`s** — exact 1-to-1 parity with all 89 baseline tests + Phase 1 `test_game_result_updates_personal_bests_and_clamps` + Phase 4 `test_roll_day_resets_daily_caps_independently_of_bond`!)*

- [ ] **Step 3: Verify exact 91-test parity, ≤ 460-line file budgets, and full build gate, then commit**

Run:
```powershell
$counts = Get-ChildItem -Path firmware\test\test_rules -Filter *.cpp | ForEach-Object {
  $c = Get-Content $_.FullName
  [PSCustomObject]@{
    File = $_.Name
    Lines = $c.Count
    RunTests = ($c | Select-String 'RUN_TEST\(').Count
  }
}; $counts | Format-Table -AutoSize
$totalRunTests = ($counts | Measure-Object -Property RunTests -Sum).Sum
Write-Host "Total RUN_TEST in test_rules: $totalRunTests"
if ($totalRunTests -ne 91) { Write-Error "Expected 91 RUN_TEST calls, found $totalRunTests!"; exit 1 }
if ($counts | Where-Object { $_.Lines -gt 480 }) { Write-Error "Test file exceeds line budget!"; exit 1 }
& "$env:USERPROFILE\.platformio\penv\Scripts\pio.exe" test -d firmware -e native; if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
& "$env:USERPROFILE\.platformio\penv\Scripts\pio.exe" run -d firmware -e ttgo
```
Expected: `Total RUN_TEST in test_rules: 91`, every file ≤ 460 lines, all native tests PASS, and `ttgo` build SUCCEEDS.

Commit:
```powershell
git add firmware/test/test_rules/rules_suites.h firmware/test/test_rules/rules_sim.cpp firmware/test/test_rules/rules_time_calls.cpp firmware/test/test_rules/rules_care_shop.cpp firmware/test/test_rules/rules_life_traits.cpp firmware/test/test_rules/test_main.cpp; if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }; git commit -m "Split test_rules into 4 domain test modules with UnitySetTestFile"
```
