# Phase 2: Pure C++17 Mini-Games Extraction (`lib/pet_games`) & Native Tests Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Extract all 5 mini-games (`Three Leaves`, `Echo Glow`, `Pebble Lift`, `River Dance`, `Drip Catch`) from `firmware/src/ui/app.cpp` into a pure C++17, zero-Arduino library (`firmware/lib/pet_games`) with deterministic native Unity unit tests (`firmware/test/test_games`) and clean `Kind::Down` event routing.

**Architecture:** Create `firmware/lib/pet_games` depending only on `pet_core`, replacing frame-counter physics with millisecond/fixed-timestep progression and replacing `esp_random()` / `Pet::rand()` with injected `pet::IRng&`. Wire `src/ui/app.cpp` to render read-only game views, route `Kind::Down` through `app::Ev`, and apply outcomes via `Pet::gameResult(won, game, score)`.

**Tech Stack:** C++17 (`-Wall -Wextra -Werror -Wshadow -Wdouble-promotion`), PlatformIO (`ttgo` ESP32 + `native` WinLibs MinGW GCC), Unity 2.6.1, `cppcheck`.

**Spec:** `docs/superpowers/specs/2026-12-14-phase2-pet-games-extraction-design.md`

## Global Constraints

- **Shell & Tooling (Windows PowerShell 5.1):** Never use bash `&&` or `||`. Chain commands with `; if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }`. Invoke PlatformIO as `& "$env:USERPROFILE\.platformio\penv\Scripts\pio.exe"`.
- **Parallel Worker Build Isolation:** If running concurrently with another worker (such as Track B / Phase 4), set `$env:PLATFORMIO_WORKSPACE_DIR = "$env:USERPROFILE\.pio-ws\pebblit-<worker-id>"` before running `pio`.
- **Parallelism File-Disjointness Rule:** Do **NOT** modify any file in `firmware/lib/pet_core/*`, `firmware/test/test_rules/*`, or `firmware/test/pet_test_helpers.h`. Phase 2 touches ONLY `firmware/lib/pet_games/*`, `firmware/test/test_games/*`, `firmware/platformio.ini`, `firmware/src/ui/app.h`, and `firmware/src/ui/app.cpp`.
- **Layer Purity & Float Precision:** Zero Arduino/ESP headers or `esp_random()` in `firmware/lib/pet_games/*`. Every floating-point literal MUST carry an `f` suffix (`-Wdouble-promotion -Werror` is enforced in `lib/pet_games/library.json`).
- **RNG Separation:** Mini-games never touch `PetState::rngState`; on hardware `app.cpp` passes a dedicated UI-owned `pet::Pcg32 gameRng` seeded from `esp_random()` in `app::begin()`.

---

## File Structure

- **Create:** `firmware/lib/pet_games/library.json` — PlatformIO library manifest depending on `pet_core` with strict C++17 `-Werror -Wdouble-promotion` flags.
- **Create:** `firmware/lib/pet_games/src/pet_games.h` — Shared `PressKind`, `ContinuousInput`, `GameOutcome`, and convenience umbrella includes.
- **Create:** `firmware/lib/pet_games/src/game_leaves.h` & `game_leaves.cpp` — `LeavesGame` controller (millisecond swap progression + `pet::IRng&`).
- **Create:** `firmware/lib/pet_games/src/game_echo.h` & `game_echo.cpp` — `EchoGame` controller (`motif[0..4]` + `pet::IRng&` sequence machine).
- **Create:** `firmware/lib/pet_games/src/game_lift.h` & `game_lift.cpp` — `LiftGame` controller (2200/1900/1600 ms triangle-wave meter & ±20/17/14 zone hit logic).
- **Create:** `firmware/lib/pet_games/src/game_dance.h` & `game_dance.cpp` — `DanceGame` controller (no-3-identical note generator + ±300 ms beat window).
- **Create:** `firmware/lib/pet_games/src/game_drip.h` & `game_drip.cpp` — `DripGame` controller (40 ms fixed-timestep tilt/button physics & drop collisions + `M+Long` abort).
- **Create:** `firmware/test/test_games/games_suites.h`, `test_main.cpp`, `test_leaves.cpp`, `test_echo.cpp`, `test_lift.cpp`, `test_dance.cpp`, `test_drip.cpp` — Single-binary native Unity suite testing all 5 games.
- **Modify:** `firmware/platformio.ini` — Add `+<lib/pet_games/>` to `check_src_filters`.
- **Modify:** `firmware/src/ui/app.h` & `firmware/src/ui/app.cpp` — Add `app::Kind::Down`, remove `pollGestures`/`consoleLine` game backdoors, and delegate all 5 games to `pet::games::*`.

---

### Task 1: Scaffold `lib/pet_games`, `test/test_games` Runner & `LeavesGame`

**Files:**
- Create: `firmware/lib/pet_games/library.json`
- Create: `firmware/lib/pet_games/src/pet_games.h`
- Create: `firmware/lib/pet_games/src/game_leaves.h`
- Create: `firmware/lib/pet_games/src/game_leaves.cpp`
- Create: `firmware/test/test_games/games_suites.h`
- Create: `firmware/test/test_games/test_leaves.cpp`
- Create: `firmware/test/test_games/test_main.cpp`
- Modify: `firmware/platformio.ini` (`check_src_filters`)

**Interfaces:**
- Consumes: `pet::Game` (`pet.h`), `pet::Button`, `pet::IRng` (`pet_interfaces.h`), `pet::Pcg32` (`pcg32.h`), `pet::timeReached` (`time_math.h`).
- Produces: `pet::games::{PressKind, ContinuousInput, GameOutcome, LeavesGame}`.

- [ ] **Step 1: Create `library.json`, `pet_games.h`, and failing `test_leaves.cpp` suite**

Create `firmware/lib/pet_games/library.json`:
```json
{
  "name": "pet_games",
  "version": "0.1.0",
  "description": "Pebblit pure C++17 mini-game controllers: no Arduino headers",
  "dependencies": [
    { "name": "pet_core" }
  ],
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

In `firmware/platformio.ini`, add `+<lib/pet_games/>` under `check_src_filters`:
```ini
check_src_filters =
  +<src/>
  +<lib/pet_core/>
  +<lib/pet_games/>
  -<src/gen/>
```

Create `firmware/lib/pet_games/src/pet_games.h`:
```cpp
// Pure C++17 mini-game types and controllers. Zero Arduino or HAL dependencies.
#pragma once
#include <cstdint>

#include "pet.h"
#include "pet_interfaces.h"

namespace pet::games {

enum class PressKind : uint8_t { Down, Short, Long };

struct ContinuousInput {
  bool leftHeld = false;
  bool rightHeld = false;
  bool hasTilt = false;
  float tiltNorm = 0.0f;  // [-1.0f .. +1.0f], calibrated and flip-adjusted
};

struct GameOutcome {
  pet::Game game = pet::Game::Leaves;
  bool finished = false;
  bool aborted = false;
  bool won = false;
  uint16_t score = 0;
  bool workout = false;
};

}  // namespace pet::games
```

Create `firmware/test/test_games/games_suites.h`:
```cpp
#pragma once

void run_leaves_tests();
```

Create `firmware/test/test_games/test_main.cpp`:
```cpp
#include <unity.h>

#include "games_suites.h"

void setUp() {}
void tearDown() {}

int main(int, char**) {
  UNITY_BEGIN();
  run_leaves_tests();
  return UNITY_END();
}
```

Create `firmware/test/test_games/test_leaves.cpp`:
```cpp
#include <unity.h>

#include "game_leaves.h"
#include "games_suites.h"
#include "pcg32.h"

namespace {

using pet::Button;
using pet::games::GameOutcome;
using pet::games::LeavesGame;
using pet::games::PressKind;

void advanceLeavesToPick(LeavesGame& g, uint32_t& now, pet::IRng& rng) {
  TEST_ASSERT_EQUAL_INT(0, g.phase());
  // Ignore button taps during show/swap phases
  g.onButton(Button::Left, PressKind::Short, now + 100u);
  TEST_ASSERT_EQUAL_INT(0, g.phase());

  now += 1950u;  // > 1900 ms show phase -> enters swapping (phase 1)
  g.step(now, rng);
  TEST_ASSERT_EQUAL_INT(1, g.phase());

  int guard = 0;
  while (g.phase() == 1 && guard++ < 50) {
    now += 100u;
    g.step(now, rng);
  }
  TEST_ASSERT_EQUAL_INT(2, g.phase());
}

void test_leaves_three_correct_picks_win_with_score_3() {
  pet::Pcg32 rng(42u, 54u);
  LeavesGame g;
  uint32_t now = 1000u;
  g.start(now, rng);

  GameOutcome out;
  for (int r = 0; r < 3; ++r) {
    advanceLeavesToPick(g, now, rng);
    // Find which slot currently holds the hidden leaf
    int correctSlot = g.slotOfLeaf(g.hiddenLeaf());
    g.onButton(Button(correctSlot), PressKind::Short, now);
    TEST_ASSERT_EQUAL_INT(3, g.phase());
    now += 1550u;
    out = g.step(now, rng);
    if (r < 2) TEST_ASSERT_FALSE(out.finished);
  }
  TEST_ASSERT_TRUE(out.finished);
  TEST_ASSERT_TRUE(out.won);
  TEST_ASSERT_EQUAL_UINT16(3u, out.score);
  TEST_ASSERT_FALSE(out.workout);
}

void test_leaves_one_win_of_three_loses() {
  pet::Pcg32 rng(99u, 7u);
  LeavesGame g;
  uint32_t now = 5000u;
  g.start(now, rng);

  GameOutcome out;
  for (int r = 0; r < 3; ++r) {
    advanceLeavesToPick(g, now, rng);
    int correctSlot = g.slotOfLeaf(g.hiddenLeaf());
    int pickSlot = (r == 0) ? correctSlot : ((correctSlot + 1) % 3);
    g.onButton(Button(pickSlot), PressKind::Short, now);
    now += 1550u;
    out = g.step(now, rng);
  }
  TEST_ASSERT_TRUE(out.finished);
  TEST_ASSERT_FALSE(out.won);
  TEST_ASSERT_EQUAL_UINT16(1u, out.score);
}

}  // namespace

void run_leaves_tests() {
  UnitySetTestFile(__FILE__);
  RUN_TEST(test_leaves_three_correct_picks_win_with_score_3);
  RUN_TEST(test_leaves_one_win_of_three_loses);
}
```

- [ ] **Step 2: Run `test_games` to confirm failure on missing `game_leaves.h`**

Run:
```powershell
& "$env:USERPROFILE\.platformio\penv\Scripts\pio.exe" test -d firmware -e native -f test_games
```
Expected: FAIL (`fatal error: game_leaves.h: No such file or directory`).

- [ ] **Step 3: Implement `game_leaves.h` and `game_leaves.cpp`**

Create `firmware/lib/pet_games/src/game_leaves.h`:
```cpp
#pragma once
#include <cstdint>

#include "pet_games.h"

namespace pet::games {

class LeavesGame {
 public:
  void start(uint32_t nowMs, pet::IRng& rng);
  GameOutcome step(uint32_t nowMs, pet::IRng& rng);
  void onButton(pet::Button btn, PressKind kind, uint32_t nowMs);

  int round() const { return round_; }
  int wins() const { return wins_; }
  int phase() const { return phase_; }  // 0 show, 1 swapping, 2 pick, 3 reveal, 4 done
  int slotOfLeaf(int leafIdx) const { return pos_[leafIdx < 0 ? 0 : (leafIdx > 2 ? 2 : leafIdx)]; }
  int hiddenLeaf() const { return hidden_; }
  int pickedLeaf() const { return picked_; }
  int swapA() const { return swapA_; }
  int swapB() const { return swapB_; }
  uint32_t phaseStartMs() const { return phaseMs_; }
  int swapProgressPermille(uint32_t nowMs) const;

 private:
  void startRound(uint32_t nowMs, pet::IRng& rng);
  void beginNextSwap(uint32_t nowMs, pet::IRng& rng);

  int round_ = 0;
  int wins_ = 0;
  int pos_[3] = {0, 1, 2};
  int hidden_ = 0;
  int swapsLeft_ = 0;
  int swapA_ = 0;
  int swapB_ = 1;
  uint32_t swapDurationMs_ = 560;
  uint32_t swapStartMs_ = 0;
  int phase_ = 0;
  uint32_t phaseMs_ = 0;
  int picked_ = -1;
};

}  // namespace pet::games
```

Create `firmware/lib/pet_games/src/game_leaves.cpp`:
```cpp
#include "game_leaves.h"

#include "time_math.h"

namespace pet::games {

void LeavesGame::start(uint32_t nowMs, pet::IRng& rng) {
  *this = LeavesGame();
  startRound(nowMs, rng);
}

void LeavesGame::startRound(uint32_t nowMs, pet::IRng& rng) {
  phase_ = 0;
  phaseMs_ = nowMs;
  hidden_ = int(rng.below(3));
  swapsLeft_ = 3 + round_ * 2;
  swapDurationMs_ = uint32_t(14 - round_ * 3) * 40u;
  picked_ = -1;
}

void LeavesGame::beginNextSwap(uint32_t nowMs, pet::IRng& rng) {
  swapStartMs_ = nowMs;
  swapA_ = int(rng.below(3));
  swapB_ = (swapA_ + 1 + int(rng.below(2))) % 3;
}

int LeavesGame::swapProgressPermille(uint32_t nowMs) const {
  if (phase_ != 1 || !swapDurationMs_ || !pet::timeReached(nowMs, swapStartMs_)) return 0;
  uint32_t elapsed = nowMs - swapStartMs_;
  if (elapsed >= swapDurationMs_) return 1000;
  return int(elapsed * 1000u / swapDurationMs_);
}

void LeavesGame::onButton(pet::Button btn, PressKind kind, uint32_t nowMs) {
  if (phase_ != 2 || kind != PressKind::Short) return;
  int slot = int(btn);
  for (int i = 0; i < 3; ++i) {
    if (pos_[i] == slot) picked_ = i;
  }
  if (picked_ == hidden_) ++wins_;
  phase_ = 3;
  phaseMs_ = nowMs;
}

GameOutcome LeavesGame::step(uint32_t nowMs, pet::IRng& rng) {
  GameOutcome out;
  out.game = pet::Game::Leaves;
  switch (phase_) {
    case 0:
      if (pet::timeReached(nowMs, phaseMs_ + 1901u)) {
        phase_ = 1;
        beginNextSwap(nowMs, rng);
      }
      break;
    case 1:
      if (pet::timeReached(nowMs, swapStartMs_ + swapDurationMs_)) {
        int tmp = pos_[swapA_];
        pos_[swapA_] = pos_[swapB_];
        pos_[swapB_] = tmp;
        if (--swapsLeft_ <= 0) {
          phase_ = 2;
        } else {
          beginNextSwap(nowMs, rng);
        }
      }
      break;
    case 3:
      if (pet::timeReached(nowMs, phaseMs_ + 1501u)) {
        if (++round_ >= 3) {
          phase_ = 4;
          out.finished = true;
          out.won = wins_ >= 2;
          out.score = uint16_t(wins_);
        } else {
          startRound(nowMs, rng);
        }
      }
      break;
    default:
      break;
  }
  return out;
}

}  // namespace pet::games
```

- [ ] **Step 4: Run `test_games` and commit**

Run:
```powershell
& "$env:USERPROFILE\.platformio\penv\Scripts\pio.exe" test -d firmware -e native -f test_games
```
Expected: `2/2` tests PASS (`-Werror`).

Commit:
```powershell
git add firmware/platformio.ini firmware/lib/pet_games/library.json firmware/lib/pet_games/src/pet_games.h firmware/lib/pet_games/src/game_leaves.h firmware/lib/pet_games/src/game_leaves.cpp firmware/test/test_games/games_suites.h firmware/test/test_games/test_leaves.cpp firmware/test/test_games/test_main.cpp; if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }; git commit -m "Scaffold pure C++17 pet_games library and extract LeavesGame with tests"
```

---

### Task 2: Extract `EchoGame` & `LiftGame` with Native Tests

**Files:**
- Create: `firmware/lib/pet_games/src/game_echo.h`
- Create: `firmware/lib/pet_games/src/game_echo.cpp`
- Create: `firmware/lib/pet_games/src/game_lift.h`
- Create: `firmware/lib/pet_games/src/game_lift.cpp`
- Create: `firmware/test/test_games/test_echo.cpp`
- Create: `firmware/test/test_games/test_lift.cpp`
- Modify: `firmware/test/test_games/games_suites.h`
- Modify: `firmware/test/test_games/test_main.cpp`

**Interfaces:**
- Consumes: `pet::games::{PressKind, GameOutcome}`, `pet::IRng`, `pet::timeReached`.
- Produces: `pet::games::EchoGame`, `pet::games::LiftGame`.

- [ ] **Step 1: Write failing `test_echo.cpp` and `test_lift.cpp` unit tests**

Update `firmware/test/test_games/games_suites.h` and `test_main.cpp` to declare and call `run_echo_tests();` and `run_lift_tests();`.

Create `firmware/test/test_games/test_echo.cpp`:
```cpp
#include <unity.h>

#include <array>

#include "game_echo.h"
#include "games_suites.h"
#include "pcg32.h"

namespace {

using pet::Button;
using pet::games::EchoGame;
using pet::games::GameOutcome;
using pet::games::PressKind;

void waitForEchoTurn(EchoGame& g, uint32_t& now) {
  int guard = 0;
  while (g.phase() == 0 && guard++ < 200) {
    now += 100u;
    g.step(now);
  }
  TEST_ASSERT_EQUAL_INT(1, g.phase());
  TEST_ASSERT_EQUAL_INT(-1, g.litStone());
}

void test_echo_motif_seed_and_win_at_length_5() {
  pet::Pcg32 rng(10u, 20u);
  EchoGame g;
  uint32_t now = 1000u;
  const std::array<uint8_t, 5> motif = {3, 1, 2, 0, 2};  // mod 3 -> {0, 1, 2, 0, 2}
  g.start(now, motif, rng);
  TEST_ASSERT_EQUAL_UINT8(0, g.stoneAt(0));
  TEST_ASSERT_EQUAL_UINT8(1, g.stoneAt(1));
  TEST_ASSERT_EQUAL_UINT8(2, g.stoneAt(2));

  // Clear lengths 3, 4, and 5 (best becomes 5 -> winning threshold), then miss on length 6
  for (int targetLen = 3; targetLen <= 5; ++targetLen) {
    waitForEchoTurn(g, now);
    TEST_ASSERT_EQUAL_INT(targetLen, g.length());
    for (int i = 0; i < targetLen; ++i) {
      g.onButton(Button(g.stoneAt(i)), PressKind::Short, now);
      now += 300u;
      g.step(now);
    }
    TEST_ASSERT_EQUAL_INT(2, g.phase());
    now += 950u;
    GameOutcome mid = g.step(now);
    TEST_ASSERT_FALSE(mid.finished);
  }
  TEST_ASSERT_EQUAL_INT(5, g.best());

  waitForEchoTurn(g, now);
  uint8_t wrong = uint8_t((g.stoneAt(0) + 1) % 3);
  g.onButton(Button(wrong), PressKind::Short, now);
  TEST_ASSERT_EQUAL_INT(2, g.phase());
  TEST_ASSERT_FALSE(g.roundOk());
  now += 1250u;
  GameOutcome out = g.step(now);
  TEST_ASSERT_TRUE(out.finished);
  TEST_ASSERT_TRUE(out.won);
  TEST_ASSERT_EQUAL_UINT16(5u, out.score);
}

void test_echo_early_miss_at_length_3_loses() {
  pet::Pcg32 rng(1u, 1u);
  EchoGame g;
  uint32_t now = 500u;
  g.start(now, {0, 0, 0, 0, 0}, rng);
  waitForEchoTurn(g, now);
  g.onButton(Button::Mid, PressKind::Short, now);  // expected Left (0)
  now += 1250u;
  GameOutcome out = g.step(now);
  TEST_ASSERT_TRUE(out.finished);
  TEST_ASSERT_FALSE(out.won);
  TEST_ASSERT_EQUAL_UINT16(0u, out.score);
}

}  // namespace

void run_echo_tests() {
  UnitySetTestFile(__FILE__);
  RUN_TEST(test_echo_motif_seed_and_win_at_length_5);
  RUN_TEST(test_echo_early_miss_at_length_3_loses);
}
```

Create `firmware/test/test_games/test_lift.cpp`:
```cpp
#include <unity.h>

#include "game_lift.h"
#include "games_suites.h"

namespace {

using pet::Button;
using pet::games::GameOutcome;
using pet::games::LiftGame;
using pet::games::PressKind;

void test_lift_hits_green_zone_on_button_down_and_wins() {
  LiftGame g;
  uint32_t now = 2000u;
  g.start(now);

  // Round 0: period = 2200 ms, meter reaches 65 at t = 65 * 2200 / 200 = 715 ms
  // Short release must be ignored; Down triggers the lift
  g.onButton(Button::Mid, PressKind::Short, now + 715u);
  TEST_ASSERT_EQUAL_INT(0, g.phase());

  g.onButton(Button::Mid, PressKind::Down, now + 715u);
  TEST_ASSERT_EQUAL_INT(1, g.phase());
  TEST_ASSERT_TRUE(g.roundOk());
  TEST_ASSERT_EQUAL_INT(1, g.lifted());

  now += 715u + 1300u;
  TEST_ASSERT_FALSE(g.step(now).finished);
  TEST_ASSERT_EQUAL_INT(1, g.round());

  // Round 1: period = 1900 ms, meter = 0 at t = 0 -> miss
  g.onButton(Button::Mid, PressKind::Down, now);
  TEST_ASSERT_FALSE(g.roundOk());
  now += 1300u;
  TEST_ASSERT_FALSE(g.step(now).finished);

  // Round 2: period = 1600 ms, meter = 65 at t = 65 * 1600 / 200 = 520 ms -> hit (2/3 wins)
  g.onButton(Button::Mid, PressKind::Down, now + 520u);
  TEST_ASSERT_TRUE(g.roundOk());
  now += 520u + 1300u;
  GameOutcome out = g.step(now);
  TEST_ASSERT_TRUE(out.finished);
  TEST_ASSERT_TRUE(out.won);
  TEST_ASSERT_TRUE(out.workout);
  TEST_ASSERT_EQUAL_UINT16(2u, out.score);
}

}  // namespace

void run_lift_tests() {
  UnitySetTestFile(__FILE__);
  RUN_TEST(test_lift_hits_green_zone_on_button_down_and_wins);
}
```

- [ ] **Step 2: Run `test_games` to confirm compile failure**

Run:
```powershell
& "$env:USERPROFILE\.platformio\penv\Scripts\pio.exe" test -d firmware -e native -f test_games
```
Expected: FAIL on missing `game_echo.h` / `game_lift.h`.

- [ ] **Step 3: Implement `EchoGame` and `LiftGame`**

Create `firmware/lib/pet_games/src/game_echo.h`:
```cpp
#pragma once
#include <array>
#include <cstdint>

#include "pet_games.h"

namespace pet::games {

class EchoGame {
 public:
  void start(uint32_t nowMs, const std::array<uint8_t, 5>& motifColours, pet::IRng& rng);
  GameOutcome step(uint32_t nowMs);
  void onButton(pet::Button btn, PressKind kind, uint32_t nowMs);

  int length() const { return len_; }
  int phase() const { return phase_; }  // 0 show, 1 your turn, 2 result, 3 done
  int litStone() const { return lit_; }
  bool roundOk() const { return ok_; }
  int best() const { return best_; }
  uint8_t stoneAt(int i) const { return seq_[i < 0 ? 0 : (i > 8 ? 8 : i)]; }

 private:
  uint8_t seq_[9] = {};
  int len_ = 3;
  int shown_ = 0;
  int input_ = 0;
  int phase_ = 0;
  uint32_t stepMs_ = 0;
  int lit_ = -1;
  bool ok_ = true;
  int best_ = 0;
};

}  // namespace pet::games
```

Create `firmware/lib/pet_games/src/game_echo.cpp`:
```cpp
#include "game_echo.h"

#include "time_math.h"

namespace pet::games {

void EchoGame::start(uint32_t nowMs, const std::array<uint8_t, 5>& motifColours, pet::IRng& rng) {
  *this = EchoGame();
  for (int i = 0; i < 9; ++i) {
    seq_[i] = uint8_t(i < 5 ? (motifColours[size_t(i)] % 3u) : rng.below(3));
  }
  stepMs_ = nowMs + 800u;
}

void EchoGame::onButton(pet::Button btn, PressKind kind, uint32_t nowMs) {
  if (phase_ != 1 || kind != PressKind::Short) return;
  int pick = int(btn);
  lit_ = pick;
  stepMs_ = nowMs + 250u;
  if (pick != int(seq_[input_])) {
    ok_ = false;
    phase_ = 2;
    stepMs_ = nowMs + 1200u;
  } else if (++input_ >= len_) {
    best_ = len_;
    phase_ = 2;
    stepMs_ = nowMs + 900u;
  }
}

GameOutcome EchoGame::step(uint32_t nowMs) {
  GameOutcome out;
  out.game = pet::Game::Echo;
  if (phase_ == 0 && pet::timeReached(nowMs, stepMs_)) {
    if (lit_ >= 0) {
      lit_ = -1;
      stepMs_ = nowMs + 180u;
      if (++shown_ >= len_) {
        phase_ = 1;
        input_ = 0;
      }
    } else {
      lit_ = int(seq_[shown_]);
      stepMs_ = nowMs + uint32_t(520 - len_ * 30);
    }
  } else if (phase_ == 1 && lit_ >= 0 && pet::timeReached(nowMs, stepMs_)) {
    lit_ = -1;
  } else if (phase_ == 2 && pet::timeReached(nowMs, stepMs_)) {
    if (ok_ && len_ < 9) {
      ++len_;
      shown_ = 0;
      lit_ = -1;
      phase_ = 0;
      stepMs_ = nowMs + 600u;
    } else {
      phase_ = 3;
      out.finished = true;
      out.won = best_ >= 5;
      out.score = uint16_t(best_);
    }
  }
  return out;
}

}  // namespace pet::games
```

Create `firmware/lib/pet_games/src/game_lift.h`:
```cpp
#pragma once
#include <cstdint>

#include "pet_games.h"

namespace pet::games {

class LiftGame {
 public:
  void start(uint32_t nowMs);
  GameOutcome step(uint32_t nowMs);
  void onButton(pet::Button btn, PressKind kind, uint32_t nowMs);

  int round() const { return round_; }
  int lifted() const { return lifted_; }
  int phase() const { return phase_; }  // 0 aim, 1 result hold, 2 done
  bool roundOk() const { return ok_; }
  int meter() const { return meter_; }
  uint32_t periodMs() const { return 2200u - uint32_t(round_) * 300u; }
  int zoneHalf() const { return 20 - round_ * 3; }

 private:
  int computeMeter(uint32_t nowMs) const;

  int round_ = 0;
  int lifted_ = 0;
  int phase_ = 0;
  uint32_t t0_ = 0;
  uint32_t until_ = 0;
  bool ok_ = false;
  int meter_ = 0;
};

}  // namespace pet::games
```

Create `firmware/lib/pet_games/src/game_lift.cpp`:
```cpp
#include "game_lift.h"

#include <cstdlib>

#include "time_math.h"

namespace pet::games {

void LiftGame::start(uint32_t nowMs) {
  *this = LiftGame();
  t0_ = nowMs;
}

int LiftGame::computeMeter(uint32_t nowMs) const {
  uint32_t per = periodMs();
  uint32_t ph = (nowMs - t0_) % per;
  return int(ph < per / 2u ? ph * 200u / per : (per - ph) * 200u / per);
}

void LiftGame::onButton(pet::Button btn, PressKind kind, uint32_t nowMs) {
  if (phase_ != 0 || btn != pet::Button::Mid || kind != PressKind::Down) return;
  meter_ = computeMeter(nowMs);
  ok_ = std::abs(meter_ - 65) <= zoneHalf();
  if (ok_) ++lifted_;
  phase_ = 1;
  until_ = nowMs + 1300u;
}

GameOutcome LiftGame::step(uint32_t nowMs) {
  GameOutcome out;
  out.game = pet::Game::Lift;
  out.workout = true;
  if (phase_ == 0) {
    meter_ = computeMeter(nowMs);
  } else if (phase_ == 1 && pet::timeReached(nowMs, until_)) {
    if (++round_ >= 3) {
      phase_ = 2;
      out.finished = true;
      out.won = lifted_ >= 2;
      out.score = uint16_t(lifted_);
    } else {
      phase_ = 0;
      t0_ = nowMs;
      meter_ = 0;
    }
  }
  return out;
}

}  // namespace pet::games
```

- [ ] **Step 4: Run `test_games` and commit**

Run:
```powershell
& "$env:USERPROFILE\.platformio\penv\Scripts\pio.exe" test -d firmware -e native -f test_games
```
Expected: `5/5` tests PASS (`-Werror`).

Commit:
```powershell
git add firmware/lib/pet_games/src/game_echo.h firmware/lib/pet_games/src/game_echo.cpp firmware/lib/pet_games/src/game_lift.h firmware/lib/pet_games/src/game_lift.cpp firmware/test/test_games/games_suites.h firmware/test/test_games/test_echo.cpp firmware/test/test_games/test_lift.cpp firmware/test/test_games/test_main.cpp; if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }; git commit -m "Extract EchoGame and LiftGame into pet_games with native tests"
```

---

### Task 3: Extract `DanceGame` & `DripGame` with Native Tests

**Files:**
- Create: `firmware/lib/pet_games/src/game_dance.h`
- Create: `firmware/lib/pet_games/src/game_dance.cpp`
- Create: `firmware/lib/pet_games/src/game_drip.h`
- Create: `firmware/lib/pet_games/src/game_drip.cpp`
- Create: `firmware/test/test_games/test_dance.cpp`
- Create: `firmware/test/test_games/test_drip.cpp`
- Modify: `firmware/test/test_games/games_suites.h`
- Modify: `firmware/test/test_games/test_main.cpp`

**Interfaces:**
- Consumes: `pet::games::{PressKind, ContinuousInput, GameOutcome}`, `pet::IRng`, `pet::timeReached`.
- Produces: `pet::games::DanceGame`, `pet::games::DripGame`, and full `pet_games.h` umbrella includes.

- [ ] **Step 1: Write failing `test_dance.cpp` and `test_drip.cpp` unit tests**

Update `firmware/test/test_games/games_suites.h` and `test_main.cpp` to declare and call `run_dance_tests();` and `run_drip_tests();`.

Create `firmware/test/test_games/test_dance.cpp`:
```cpp
#include <unity.h>

#include "game_dance.h"
#include "games_suites.h"
#include "pcg32.h"

namespace {

using pet::Button;
using pet::games::DanceGame;
using pet::games::GameOutcome;
using pet::games::PressKind;

void test_dance_never_generates_three_identical_lanes_and_scores_hits() {
  pet::Pcg32 rng(123u, 456u);
  DanceGame g;
  g.start(1000u, /*slowTempo=*/true, rng);
  TEST_ASSERT_EQUAL_UINT32(900u, g.beatMs());

  for (int i = 2; i < DanceGame::kNotes; ++i) {
    bool triple = (g.lane(i) == g.lane(i - 1)) && (g.lane(i) == g.lane(i - 2));
    TEST_ASSERT_FALSE(triple);
  }

  // Hit first 7 notes within [-300, +300] ms window, let remaining 5 expire
  for (int i = 0; i < 7; ++i) {
    uint32_t t = g.noteTime(i) - 50u;
    g.step(t);
    g.onButton(Button(g.lane(i)), PressKind::Down, t);
  }
  TEST_ASSERT_EQUAL_INT(7, g.hits());
  TEST_ASSERT_EQUAL_INT(7, g.combo());

  GameOutcome out = g.step(g.noteTime(DanceGame::kNotes - 1) + 950u);
  TEST_ASSERT_TRUE(out.finished);
  TEST_ASSERT_TRUE(out.won);
  TEST_ASSERT_TRUE(out.workout);
  TEST_ASSERT_EQUAL_UINT16(7u, out.score);
  TEST_ASSERT_EQUAL_INT(0, g.combo());  // broken by missed trailing notes
  TEST_ASSERT_EQUAL_INT(7, g.bestCombo());
}

}  // namespace

void run_dance_tests() {
  UnitySetTestFile(__FILE__);
  RUN_TEST(test_dance_never_generates_three_identical_lanes_and_scores_hits);
}
```

Create `firmware/test/test_games/test_drip.cpp`:
```cpp
#include <unity.h>

#include "game_drip.h"
#include "games_suites.h"
#include "pcg32.h"

namespace {

using pet::Button;
using pet::games::ContinuousInput;
using pet::games::DripGame;
using pet::games::GameOutcome;
using pet::games::PressKind;

void test_drip_button_and_tilt_clamp_bounds_and_abort() {
  pet::Pcg32 rng(7u, 11u);
  DripGame g;
  uint32_t now = 1000u;
  g.start(now);

  ContinuousInput left;
  left.leftHeld = true;
  for (int i = 0; i < 60; ++i) {
    now += 40u;
    g.step(now, left, rng);
  }
  TEST_ASSERT_FLOAT_WITHIN(0.01f, 12.0f, g.playerX());

  ContinuousInput tiltRight;
  tiltRight.hasTilt = true;
  tiltRight.tiltNorm = 1.0f;
  for (int i = 0; i < 60; ++i) {
    now += 40u;
    g.step(now, tiltRight, rng);
  }
  TEST_ASSERT_FLOAT_WITHIN(0.01f, 68.0f, g.playerX());

  // M+Long aborts immediately without marking finished
  g.onButton(Button::Mid, PressKind::Long, now);
  GameOutcome aborted = g.step(now + 40u, ContinuousInput{}, rng);
  TEST_ASSERT_TRUE(aborted.aborted);
  TEST_ASSERT_FALSE(aborted.finished);
}

void test_drip_completes_after_30_seconds_deterministically() {
  pet::Pcg32 rngA(55u, 99u), rngB(55u, 99u);
  DripGame a, b;
  a.start(0u);
  b.start(0u);

  GameOutcome outA, outB;
  // Step A at 40 ms intervals and B at 80 ms intervals: fixed-timestep physics must match identically!
  for (uint32_t t = 40u; t <= DripGame::kDurationMs; t += 40u) {
    ContinuousInput in;
    in.rightHeld = (t <= 800u);
    outA = a.step(t, in, rngA);
  }
  for (uint32_t t = 80u; t <= DripGame::kDurationMs; t += 80u) {
    ContinuousInput in;
    in.rightHeld = (t <= 800u);
    outB = b.step(t, in, rngB);
  }
  TEST_ASSERT_TRUE(outA.finished);
  TEST_ASSERT_TRUE(outB.finished);
  TEST_ASSERT_EQUAL_UINT16(outA.score, outB.score);
}

}  // namespace

void run_drip_tests() {
  UnitySetTestFile(__FILE__);
  RUN_TEST(test_drip_button_and_tilt_clamp_bounds_and_abort);
  RUN_TEST(test_drip_completes_after_30_seconds_deterministically);
}
```

- [ ] **Step 2: Run `test_games` to confirm compile failure**

Run:
```powershell
& "$env:USERPROFILE\.platformio\penv\Scripts\pio.exe" test -d firmware -e native -f test_games
```
Expected: FAIL on missing `game_dance.h` / `game_drip.h`.

- [ ] **Step 3: Implement `DanceGame`, `DripGame`, and umbrella includes in `pet_games.h`**

Create `firmware/lib/pet_games/src/game_dance.h`:
```cpp
#pragma once
#include <cstdint>

#include "pet_games.h"

namespace pet::games {

class DanceGame {
 public:
  static constexpr int kNotes = 12;

  void start(uint32_t nowMs, bool slowTempo, pet::IRng& rng);
  GameOutcome step(uint32_t nowMs);
  void onButton(pet::Button btn, PressKind kind, uint32_t nowMs);

  uint32_t startMs() const { return startMs_; }
  uint32_t beatMs() const { return beatMs_; }
  uint32_t noteTime(int i) const { return startMs_ + uint32_t(i + 2) * beatMs_; }
  uint8_t lane(int i) const { return lane_[i < 0 ? 0 : (i >= kNotes ? kNotes - 1 : i)]; }
  uint8_t noteState(int i) const { return state_[i < 0 ? 0 : (i >= kNotes ? kNotes - 1 : i)]; }
  int hits() const { return hits_; }
  int combo() const { return combo_; }
  int bestCombo() const { return bestCombo_; }
  bool flashing(uint32_t nowMs) const;
  bool flashOk() const { return flashOk_; }

 private:
  uint8_t lane_[kNotes] = {};
  uint8_t state_[kNotes] = {};  // 0 pending, 1 hit, 2 missed
  uint32_t startMs_ = 0;
  uint32_t beatMs_ = 780;
  int hits_ = 0;
  int combo_ = 0;
  int bestCombo_ = 0;
  uint32_t flashUntil_ = 0;
  bool flashActive_ = false;
  bool flashOk_ = false;
  bool done_ = false;
};

}  // namespace pet::games
```

Create `firmware/lib/pet_games/src/game_dance.cpp`:
```cpp
#include "game_dance.h"

#include "time_math.h"

namespace pet::games {

void DanceGame::start(uint32_t nowMs, bool slowTempo, pet::IRng& rng) {
  *this = DanceGame();
  for (int i = 0; i < kNotes; ++i) {
    do {
      lane_[i] = uint8_t(rng.below(3));
    } while (i >= 2 && lane_[i] == lane_[i - 1] && lane_[i] == lane_[i - 2]);
  }
  beatMs_ = slowTempo ? 900u : 780u;
  startMs_ = nowMs + 1500u;
}

bool DanceGame::flashing(uint32_t nowMs) const {
  return flashActive_ && !pet::timeReached(nowMs, flashUntil_);
}

void DanceGame::onButton(pet::Button btn, PressKind kind, uint32_t nowMs) {
  if (done_ || kind != PressKind::Down || !pet::timeReached(nowMs, startMs_)) return;
  for (int i = 0; i < kNotes; ++i) {
    if (state_[i] != 0) continue;
    int32_t d = int32_t(nowMs - noteTime(i));
    if (d < -300) break;
    if (d > 300) continue;
    if (lane_[i] == uint8_t(btn)) {
      state_[i] = 1;
      ++hits_;
      if (++combo_ > bestCombo_) bestCombo_ = combo_;
      flashOk_ = true;
    } else {
      combo_ = 0;
      flashOk_ = false;
    }
    flashActive_ = true;
    flashUntil_ = nowMs + 200u;
    return;
  }
}

GameOutcome DanceGame::step(uint32_t nowMs) {
  GameOutcome out;
  out.game = pet::Game::Dance;
  out.workout = true;
  if (done_) return out;
  for (int i = 0; i < kNotes; ++i) {
    if (state_[i] == 0 && int32_t(nowMs - noteTime(i)) > 300) {
      state_[i] = 2;
      combo_ = 0;
    }
  }
  if (int32_t(nowMs - noteTime(kNotes - 1)) > 900) {
    done_ = true;
    out.finished = true;
    out.won = hits_ >= kNotes / 2;
    out.score = uint16_t(hits_);
  }
  return out;
}

}  // namespace pet::games
```

Create `firmware/lib/pet_games/src/game_drip.h`:
```cpp
#pragma once
#include <cstdint>

#include "pet_games.h"

namespace pet::games {

class DripGame {
 public:
  static constexpr int kMaxDrops = 6;
  static constexpr uint32_t kDurationMs = 30000u;
  static constexpr uint32_t kStepMs = 40u;

  struct Drop {
    int16_t x = 0;
    int16_t y = 0;
    int8_t vy = 0;
    bool grit = false;
    bool active = false;
  };

  void start(uint32_t nowMs);
  GameOutcome step(uint32_t nowMs, const ContinuousInput& in, pet::IRng& rng);
  void onButton(pet::Button btn, PressKind kind, uint32_t nowMs);

  float playerX() const { return px_; }
  int playerLogicalX() const { return int(px_ + 0.5f); }
  int caught() const { return caught_; }
  int gritHits() const { return gritHits_; }
  bool stunned(uint32_t nowMs) const;
  bool celebratingCatch(uint32_t nowMs) const;
  uint32_t remainingSec(uint32_t nowMs) const;
  const Drop& drop(int i) const { return drops_[i < 0 ? 0 : (i >= kMaxDrops ? kMaxDrops - 1 : i)]; }

 private:
  void stepTick(uint32_t tickMs, const ContinuousInput& in, pet::IRng& rng);

  Drop drops_[kMaxDrops] = {};
  float px_ = 40.0f;
  float vx_ = 0.0f;
  float tiltFilt_ = 0.0f;
  uint32_t startMs_ = 0;
  uint32_t simMs_ = 0;
  uint32_t nextSpawnMs_ = 0;
  uint32_t stunUntil_ = 0;
  uint32_t catchUntil_ = 0;
  bool hasStun_ = false;
  bool hasCatch_ = false;
  bool aborted_ = false;
  bool done_ = false;
  int caught_ = 0;
  int gritHits_ = 0;
};

}  // namespace pet::games
```

Create `firmware/lib/pet_games/src/game_drip.cpp`:
```cpp
#include "game_drip.h"

#include <cmath>
#include <cstdlib>

#include "time_math.h"

namespace pet::games {

void DripGame::start(uint32_t nowMs) {
  *this = DripGame();
  px_ = 40.0f;
  startMs_ = nowMs;
  simMs_ = nowMs;
  nextSpawnMs_ = nowMs + 400u;
}

bool DripGame::stunned(uint32_t nowMs) const {
  return hasStun_ && !pet::timeReached(nowMs, stunUntil_);
}

bool DripGame::celebratingCatch(uint32_t nowMs) const {
  return hasCatch_ && !pet::timeReached(nowMs, catchUntil_);
}

uint32_t DripGame::remainingSec(uint32_t nowMs) const {
  uint32_t elapsed = pet::timeReached(nowMs, startMs_) ? (nowMs - startMs_) : 0u;
  return elapsed >= kDurationMs ? 0u : (kDurationMs - elapsed) / 1000u;
}

void DripGame::onButton(pet::Button btn, PressKind kind, uint32_t /*nowMs*/) {
  if (btn == pet::Button::Mid && kind == PressKind::Long) aborted_ = true;
}

void DripGame::stepTick(uint32_t tickMs, const ContinuousInput& in, pet::IRng& rng) {
  constexpr float kDt = 0.04f;
  const bool isStunned = stunned(tickMs);
  int dir = (in.rightHeld ? 1 : 0) - (in.leftHeld ? 1 : 0);
  if (dir != 0) {
    float speed = isStunned ? 25.0f : 50.0f;
    px_ += float(dir) * speed * kDt;
    vx_ = 0.0f;
  } else if (in.hasTilt) {
    float rawTilt = in.tiltNorm;
    if (rawTilt > 1.0f) rawTilt = 1.0f;
    if (rawTilt < -1.0f) rawTilt = -1.0f;
    tiltFilt_ += (rawTilt - tiltFilt_) * 0.5f;
    float scale = isStunned ? 0.5f : 1.0f;
    constexpr float kAccel = 1050.0f;
    constexpr float kDrag = 6.5f;
    constexpr float kMaxSpeed = 85.0f;
    vx_ += tiltFilt_ * kAccel * scale * kDt;
    vx_ *= std::exp(-kDrag * kDt);
    float maxV = kMaxSpeed * scale;
    if (vx_ > maxV) vx_ = maxV;
    if (vx_ < -maxV) vx_ = -maxV;
    px_ += vx_ * kDt;
  } else {
    vx_ *= std::exp(-6.5f * kDt);
    px_ += vx_ * kDt;
  }

  if (px_ < 12.0f) {
    px_ = 12.0f;
    if (vx_ < 0.0f) vx_ = -vx_ * 0.25f;
  } else if (px_ > 68.0f) {
    px_ = 68.0f;
    if (vx_ > 0.0f) vx_ = -vx_ * 0.25f;
  }

  uint32_t elapsed = tickMs - startMs_;
  if (pet::timeReached(tickMs, nextSpawnMs_)) {
    for (auto& d : drops_) {
      if (!d.active) {
        d.active = true;
        d.x = int16_t(8u + rng.below(65));
        d.y = 0;
        d.grit = rng.below(4) == 0;
        d.vy = int8_t(1 + (rng.below(3) == 0 ? 1 : 0));
        break;
      }
    }
    uint32_t gap = elapsed > 18000u ? 480u : 650u;
    nextSpawnMs_ = tickMs + gap;
  }

  int px = playerLogicalX();
  for (auto& d : drops_) {
    if (!d.active) continue;
    d.y = int16_t(d.y + d.vy);
    if (d.y >= 26 && d.y <= 38 && std::abs(int(d.x) - px) <= 10) {
      d.active = false;
      if (d.grit) {
        ++gritHits_;
        hasStun_ = true;
        stunUntil_ = tickMs + 450u;
      } else {
        ++caught_;
        hasCatch_ = true;
        catchUntil_ = tickMs + 260u;
      }
    } else if (d.y > 44) {
      d.active = false;
    }
  }
}

GameOutcome DripGame::step(uint32_t nowMs, const ContinuousInput& in, pet::IRng& rng) {
  GameOutcome out;
  out.game = pet::Game::Drip;
  if (done_) return out;
  if (aborted_) {
    done_ = true;
    out.aborted = true;
    out.score = uint16_t(caught_);
    return out;
  }
  // Cap catch-up to at most 5 ticks (200 ms) per frame if paused
  if (pet::timeReached(nowMs, simMs_ + 240u)) simMs_ = nowMs - 200u;
  while (pet::timeReached(nowMs, simMs_ + kStepMs) && !pet::timeReached(simMs_ + kStepMs, startMs_ + kDurationMs + 1u)) {
    simMs_ += kStepMs;
    stepTick(simMs_, in, rng);
  }
  if (pet::timeReached(nowMs, startMs_ + kDurationMs)) {
    done_ = true;
    out.finished = true;
    out.won = caught_ >= 10;
    out.score = uint16_t(caught_);
  }
  return out;
}

}  // namespace pet::games
```

- [ ] **Step 4: Run `pio test -e native` and commit**

Run:
```powershell
& "$env:USERPROFILE\.platformio\penv\Scripts\pio.exe" test -d firmware -e native
```
Expected: All 6 native test suites PASS (`-Werror`, including `8/8` tests in `test_games`).

Commit:
```powershell
git add firmware/lib/pet_games/src/game_dance.h firmware/lib/pet_games/src/game_dance.cpp firmware/lib/pet_games/src/game_drip.h firmware/lib/pet_games/src/game_drip.cpp firmware/test/test_games/games_suites.h firmware/test/test_games/test_dance.cpp firmware/test/test_games/test_drip.cpp firmware/test/test_games/test_main.cpp; if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }; git commit -m "Extract DanceGame and DripGame into pet_games with native tests"
```

---

### Task 4: Wire `src/ui/app.cpp` to `lib/pet_games` & Unify `Kind::Down` Input Routing

**Files:**
- Modify: `firmware/src/ui/app.h:10`
- Modify: `firmware/src/ui/app.cpp` (game state structs, `pollGestures`, `drawStage` Lift/Dance getters, game start/step/draw/handle, `consoleLine`, `begin`, `update`)

**Interfaces:**
- Consumes: `game_leaves.h`, `game_echo.h`, `game_lift.h`, `game_dance.h`, `game_drip.h`, `Pet::gameResult(bool won, Game g, uint16_t score)`.
- Produces: Hardware-verified `app.cpp` (~500 lines shorter) with zero inline game state machines and zero `pollGestures` / `consoleLine` game backdoors.

- [ ] **Step 1: Add `Down` to `app::Kind` in `firmware/src/ui/app.h`**

In `firmware/src/ui/app.h` (`line 10`), update `Kind`:
```cpp
enum class Kind : uint8_t { Down, Short, Long, Repeat, HoldStart, HoldEnd };
```

- [ ] **Step 2: Replace inline mini-games in `firmware/src/ui/app.cpp` with `pet::games::*` controllers**

In `firmware/src/ui/app.cpp`:
1. Add includes:
   ```cpp
   #include "game_dance.h"
   #include "game_drip.h"
   #include "game_echo.h"
   #include "game_leaves.h"
   #include "game_lift.h"
   #include "pcg32.h"
   ```
2. Replace inline `struct Echo`, `struct LiftGame`, `struct DanceGame`, `struct DripGame`, and `struct Leaves` definitions with controller instances + `pet::Pcg32 gameRng;`:
   ```cpp
   pet::Pcg32 gameRng;
   pet::games::LeavesGame lv;
   pet::games::EchoGame ec;
   pet::games::LiftGame lf;
   pet::games::DanceGame dn;
   pet::games::DripGame dr;
   ```
   In `app::begin()`, seed `gameRng` once:
   ```cpp
   gameRng.seed_((uint64_t(esp_random()) << 32) | esp_random(), (uint64_t(esp_random()) << 32) | esp_random());
   ```
3. In `pollGestures()` (`lines 233-240`), remove forward declarations `dancePress` / `liftPress` and push `Kind::Down` cleanly when `screenOn` is already true:
   ```cpp
   case pet::Press::Down:
     lastInputMs = now;
     if (b == Btn::M) { midDown = true; midLongFired = false; midDownMs = now; }
     if (b == Btn::R) { rightDown = true; rightDownMs = now; }
     if (screenOn) push(b, Kind::Down);
     break;
   ```
   And in `handle(const Ev& e, uint32_t now)`:
   - At the very top of `handle`: only call `P->input();` when `e.k != Kind::Down` (or on all presses; note `Kind::Down` only fires when `screenOn` is already true) and convert `app::Kind` to `pet::games::PressKind` via helper:
     ```cpp
     bool toGamePress(Kind k, pet::games::PressKind& out) {
       if (k == Kind::Down) { out = pet::games::PressKind::Down; return true; }
       if (k == Kind::Short) { out = pet::games::PressKind::Short; return true; }
       if (k == Kind::Long) { out = pet::games::PressKind::Long; return true; }
       return false;
     }
     ```
   - Route `Scene::Leaves`, `Scene::Echo`, `Scene::Lift`, `Scene::Dance`, and `Scene::Drip` in `handle()` directly to `lv.onButton(...)`, `ec.onButton(...)`, `lf.onButton(...)`, `dn.onButton(...)`, `dr.onButton(...)` using `pet::Button(uint8_t(e.b))`!
   - In `consoleLine("btn")`: when `k == Kind::Short && (scene == Scene::Dance || (scene == Scene::Lift && b == Btn::M))`, push `push(b, Kind::Down);` instead of calling `dancePress`/`liftPress` directly.
4. Update `drawStage()` (`Lift` & `Dance` pose/barbell reads) to use `lf.phase()`, `lf.roundOk()`, `lf.round()` and `dn.startMs()`, `dn.beatMs()`.
5. Replace the 5 game start/step/finish functions with thin adapters calling `P->gameResult(out.won, out.game, out.score)`:
   - `finishGameOutcome(const pet::games::GameOutcome& out, uint32_t now)`:
     - If `out.aborted`: `gestures.swallowHeld(); rightDown = false; midDown = false; scene = Scene::Home; return;`
     - If `!out.finished`: `return;`
     - `bool newBest = P->gameResult(out.won, out.game, out.score);`
     - If `out.workout`: `sweatyUntil = now + 60000u;`
     - If `out.game == pet::Game::Drip`: `gestures.swallowHeld(); rightDown = false; lastInputMs = now;`
     - `markDirty(true); scene = Scene::Home; startAnim(out.won ? Anim::Happy : Anim::None);`
     - Format the exact same per-game completion toast (`"what a game!"`/`"good try!"`, `"echoed %u glows%s"`, `"lifted a river stone!"`/`"lifted %u of 3"`, `"danced %u/%d steps%s"`, `"caught %u! new best!"`/`"caught %u drips!"`/`"caught %u - nice try!"`).
   - Build `pet::games::ContinuousInput` for `dr.step(now, ci, gameRng)` from flip-aware `buttons::held` and calibrated `lastAcc[cal.tiltAxis] * cal.tiltSign / 1000.0f`.
   - Update `drawLeaves` (using `lv.swapProgressPermille(now)`), `drawEcho` (using `ec.litStone()`, `ec.length()`, `ec.phase()`, `ec.roundOk()`), `drawLift` (`lf.zoneHalf()`, `lf.meter()`, `lf.round()`, `lf.phase()`, `lf.roundOk()`), `drawDance` (`dn.flashing(now)`, `dn.flashOk()`, `dn.noteState(i)`, `dn.noteTime(i)`, `dn.beatMs()`, `dn.lane(i)`, `dn.startMs()`, `dn.hits()`, `dn.combo()`), and `drawDrip` (`dr.stunned(now)`, `dr.celebratingCatch(now)`, `dr.playerLogicalX()`, `dr.drop(i)`, `dr.caught()`, `dr.remainingSec(now)`).
   - In `update()` (`line 2990`), check `!(scene == Scene::Echo && ec.litStone() >= 0)` before `animateSeam(now)`.

- [ ] **Step 3: Run full verification gate (`native`, `ttgo`, `pio check`) and commit**

Run:
```powershell
& "$env:USERPROFILE\.platformio\penv\Scripts\pio.exe" test -d firmware -e native; if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }; & "$env:USERPROFILE\.platformio\penv\Scripts\pio.exe" run -d firmware -e ttgo; if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }; & "$env:USERPROFILE\.platformio\penv\Scripts\pio.exe" check -d firmware -e ttgo --fail-on-defect=medium --fail-on-defect=high
```
Expected: All 6 native test suites PASS, `ttgo` firmware builds with 0 warnings, `cppcheck` reports 0 defects.

Commit:
```powershell
git add firmware/src/ui/app.h firmware/src/ui/app.cpp; if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }; git commit -m "Delegate all 5 UI mini-games to lib/pet_games and unify Kind::Down routing"
```
