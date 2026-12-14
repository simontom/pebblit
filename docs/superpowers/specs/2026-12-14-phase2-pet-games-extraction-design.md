# Phase 2 Design Spec: Pure C++17 Mini-Games Extraction (`lib/pet_games`) & Native Tests

**Date:** 2026-12-14  
**Prerequisite:** Phase 1 complete (`time_math.h`, `Pet::gameResult(..., uint16_t score = 0)`, strict build flags, 25 fps game loop)  
**Parallelism Contract:** File-disjoint from Phase 4 — Phase 2 MUST NOT modify `firmware/lib/pet_core/*`, `firmware/test/test_rules/*`, or `firmware/test/pet_test_helpers.h`.

---

## 1. Purpose & Scope

Phase 2 extracts all 5 mini-games (`Three Leaves`, `Echo Glow`, `Pebble Lift`, `River Dance`, `Drip Catch`) out of Arduino-coupled `firmware/src/ui/app.cpp` into a hardware-free, zero-heap C++17 library `firmware/lib/pet_games/`, backed by deterministic native unit tests in `firmware/test/test_games/`.

This phase also eliminates:
- Frame-counter physics coupling in `Leaves` (`++swapT`) and `Drip` (`drop.y += drop.vy` per render call).
- Non-portable `esp_random()` calls in `Echo`/`Dance` and `PetState::rngState` mutations (`P->rand()`) in `Leaves`/`Drip`.
- The `Press::Down` bypass backdoor where `pollGestures()` and `consoleLine("btn")` reached directly into `dancePress()` and `liftPress()`.

---

## 2. Library & Interface Design (`firmware/lib/pet_games/`)

### 2.1 PlatformIO Library Configuration (`firmware/lib/pet_games/library.json`)
- Omits `"frameworks"` and `"platforms"` so `[env:native]` (`lib_compat_mode = strict`, `lib_ldf_mode = chain`) discovers and compiles it alongside `[env:ttgo]`.
- Declares `"dependencies": [{ "name": "pet_core" }]`.
- Carries the exact strict `"build.flags"` set from `pet_core` (including `-Werror` and `-Wdouble-promotion` so float math on ESP32 never promotes to software-emulated `double`).
- `firmware/platformio.ini` adds `+<lib/pet_games/>` to `check_src_filters`.

### 2.2 Shared Types (`firmware/lib/pet_games/src/pet_games.h`)
Uses `pet::Button` (`Left`, `Mid`, `Right`) and `pet::IRng` from `pet_interfaces.h` and `pet::Game` from `pet.h`:
```cpp
namespace pet::games {

enum class PressKind : uint8_t { Down, Short, Long };

struct ContinuousInput {
  bool leftHeld = false;
  bool rightHeld = false;
  bool hasTilt = false;
  float tiltNorm = 0.0f;  // [-1.0f .. +1.0f], calibrated & flip-adjusted by caller
};

struct GameOutcome {
  pet::Game game = pet::Game::Leaves;
  bool finished = false;  // round completed -> apply Pet::gameResult(won, game, score)
  bool aborted = false;   // M+Long user exit -> return to Home with no reward/cost
  bool won = false;
  uint16_t score = 0;     // wins, bestLen, lifted, hits, caught
  bool workout = false;   // true for Lift & Dance -> UI sets sweatyUntil = now + 60000
};

}  // namespace pet::games
```

### 2.3 Per-Game Controllers (Zero Heap, Deterministic)

1. **`LeavesGame` (`game_leaves.h` / `game_leaves.cpp`):**
   - 3 rounds; `start(uint32_t nowMs, pet::IRng& rng)` picks `hidden = rng.below(3)`, `swapsLeft = 3 + round * 2`, `swapDurationMs = uint32_t(14 - round * 3) * 40u`.
   - Phase `0` (show, `> 1900 ms`) -> Phase `1` (swapping, elapsed `nowMs - swapStartMs >= swapDurationMs`, exposing `swapProgressPermille(nowMs)` `0..1000` so 40 ms UI frames render the exact same horizontal & parabolic arc positions while native tests work at any poll rate) -> Phase `2` (pick via `PressKind::Short` on `Left`/`Mid`/`Right`) -> Phase `3` (reveal, `> 1500 ms`) -> next round or `GameOutcome{Game::Leaves, true, false, wins >= 2, wins, false}`.

2. **`EchoGame` (`game_echo.h` / `game_echo.cpp`):**
   - `start(uint32_t nowMs, const std::array<uint8_t, 5>& motifColours, pet::IRng& rng)`: `seq[0..4] = motifColours[i] % 3`, `seq[5..8] = rng.below(3)`, initial delay `800 ms`, `len = 3`.
   - Step timings match existing gameplay verbatim: lit duration `520 - len * 30 ms`, gap `180 ms`, player tap lit feedback `250 ms`, round clear pause `900 ms` (+`600 ms` pre-next-round), miss pause `1200 ms`.
   - Exposes `litStone()` (`-1..2`) so UI suppresses `animateSeam` only while `litStone() >= 0`. Finishes on miss or completing length 9 with `won = (best >= 5)`, `score = best`.

3. **`LiftGame` (`game_lift.h` / `game_lift.cpp`):**
   - 3 rounds (`acorn`, `pebble`, `river stone`), zero RNG.
   - `periodMs() = 2200u - uint32_t(round) * 300u`, `zoneHalf() = 20 - round * 3`, triangle-wave `meter` (`0..100` peaking at `periodMs / 2`), hit when `abs(meter - 65) <= zoneHalf()` on `Button::Mid` + `PressKind::Down`.
   - Result hold `1300 ms` per round; finishes after round 3 with `won = (lifted >= 2)`, `score = lifted`, `workout = true`.

4. **`DanceGame` (`game_dance.h` / `game_dance.cpp`):**
   - `kNotes = 12`; `start(uint32_t nowMs, bool slowTempo, pet::IRng& rng)` sets `beatMs = slowTempo ? 900u : 780u`, `startMs = nowMs + 1500u`, and fills `lane[0..11]` via `rng.below(3)` rejecting 3 identical lanes in a row.
   - `noteTime(i) = startMs + uint32_t(i + 2) * beatMs`. Reacts to `PressKind::Down` (once `timeReached(nowMs, startMs)`): earliest pending note within `[-300, +300] ms` hits if `lane == button` (`hits++`, `combo++`) or resets `combo = 0` on wrong lane, setting `200 ms` ring flash. Notes past `+300 ms` auto-miss (`state = 2`, `combo = 0`).
   - Finishes past `noteTime(11) + 900 ms` with `won = (hits >= 6)`, `score = hits`, `workout = true`.

5. **`DripGame` (`game_drip.h` / `game_drip.cpp`):**
   - `kDurationMs = 30000u`, `kStepMs = 40u`, `kMaxDrops = 6`.
   - Fixed-timestep simulation accumulator (`kStepMs = 40u`, capped at 5 catch-up steps = `200 ms` per `step()` call) advances both horizontal button/tilt physics (`float` with `f` literals only) and vertical drop motion (`drop.y += drop.vy`) deterministically!
   - Spawns drops via `rng.below(65)`, `rng.below(4) == 0` (25% grit), `1 + (rng.below(3) == 0 ? 1 : 0)` speed, `650 ms` (`<= 18 s`) / `480 ms` (`> 18 s`) spawn interval.
   - `Button::Mid` + `PressKind::Long` returns `GameOutcome{Game::Drip, false, true, false, caught, false}` (abort). Reaching `30000 ms` returns `GameOutcome{Game::Drip, true, false, caught >= 10, caught, false}`.

### 2.4 UI Integration & `Kind::Down` Event Unification (`firmware/src/ui/app.cpp`)
- Add `Down` to `app::Kind` (`app.h`: `enum class Kind : uint8_t { Down, Short, Long, Repeat, HoldStart, HoldEnd };`).
- In `pollGestures()`, `pet::Press::Down` updates `lastInputMs`/`midDown`/`rightDown` and pushes `Ev{b, Kind::Down}` **only when `screenOn` is already true** (so waking a sleeping screen still happens once on release/hold as before, with zero phantom game tap on wake!).
- In `consoleLine("btn")`, `k == Kind::Short` during `Scene::Dance` or `Scene::Lift` pushes `Ev{b, Kind::Down}` (preserving `tools/drive.py` compatibility without calling game internals).
- `app.cpp` owns `pet::Pcg32 gameRng` seeded in `app::begin()` via `esp_random()`, leaving `PetState::rngState` untouched by mini-games.

---

## 3. Native Test Suite (`firmware/test/test_games/`)
Single PlatformIO Unity binary (`test_main.cpp` + `test_leaves.cpp`, `test_echo.cpp`, `test_lift.cpp`, `test_dance.cpp`, `test_drip.cpp`, each calling `UnitySetTestFile(__FILE__)`) verifying every game's win/loss thresholds, timing windows, RNG invariants, `uint32_t` ms wraparound safety, and abort handling.
