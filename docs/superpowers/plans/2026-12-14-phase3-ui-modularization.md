# Phase 3: `src/ui/` Modularization (`AppContext`, Stage, Weather FX, Scenes, Console) Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Decompose the ~2,350-line `firmware/src/ui/app.cpp` monolith into 10 focused `.cpp` modules + `ui_internal.h` (every file ≤ 380 lines), replacing scattered file-scope globals with an explicit `AppContext` struct while keeping `src/ui/app.h` and runtime behavior 100% unchanged.

**Architecture:** Introduce `firmware/src/ui/ui_internal.h` defining `AppContext`, declarative `sceneTraits(Scene)`, `StageOverride` (decoupling stage rendering from `Lift`/`Dance`), and cross-module entry points. Extract translation units incrementally (`chrome`, `weather_fx`, `stage_view`, `motion_net`, `scenes_games`, `scenes_status`, `scenes_setup`, `scenes_care`, `console`) so `pio run -e ttgo` links and passes `cppcheck` at every commit.

**Tech Stack:** C++17 (`build_src_flags` strict warnings + `-Werror=shadow=local`), PlatformIO (`espressif32@9.0.0` + `native`), `cppcheck`.

**Spec:** `docs/superpowers/specs/2026-12-14-phase3-ui-modularization-design.md`

## Global Constraints

- **Shell & Tooling (Windows PowerShell 5.1):** Never use bash `&&` or `||`. Chain commands with `; if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }`. Invoke PlatformIO as `& "$env:USERPROFILE\.platformio\penv\Scripts\pio.exe"`.
- **Parallel Worker Build Isolation:** If running concurrently with Track B (Phase 4), set `$env:PLATFORMIO_WORKSPACE_DIR = "$env:USERPROFILE\.pio-ws\pebblit-<worker-id>"` before running `pio`.
- **Parallelism File-Disjointness Rule:** Touch **ONLY** files inside `firmware/src/ui/`. Do **NOT** modify `firmware/src/ui/app.h`, `firmware/src/main.cpp`, `firmware/platformio.ini`, `firmware/lib/*`, or `firmware/test/*`.
- **Behavior & Protocol Preservation:** Every structural move must preserve runtime behavior and `firmware/tools/drive.py` serial commands (`shot` hex dump, `stat`, `set`, `warp`/`ff`, `btn`, `do`, `go`, `weather`, `season`, `save [dump]`, `time`, `led`, `wifi`, `ntp`, `imu`, `hatch`, `reset`).
- **Size & Memory Budget:** Zero dynamic heap allocation (`new`, `std::function`, `String`). Every `.h` and `.cpp` file under `firmware/src/ui/` MUST finish at **≤ 380 lines**.

---

## File Structure

- **Unchanged:** `firmware/src/ui/app.h` (24 lines) & `firmware/src/ui/gfx.h` / `gfx.cpp` (32 / 245 lines).
- **Create:** `firmware/src/ui/ui_internal.h` (~165 lines) — Shared constants, `Scene`, `ItemId`, `Anim`, `SceneTraits`, `StageOverride`, `WeatherFxState`, `AppContext`, and internal subsystem function declarations.
- **Create:** `firmware/src/ui/chrome.cpp` (~175 lines) — `currentMood`, `animateSeam`, `updateLed`, `softKeys`, `statusStrip`, `drawPips`, `drawToast`, `formatDate`, `localMinutes`, `nowEpoch`, `setEpoch`, `showToast`, `startAnim`.
- **Create:** `firmware/src/ui/weather_fx.cpp` (~220 lines) — `weatherToast`, `triggerSnowPuff`, `resetWeatherFx`, `weatherStep`, `drawRainStreak`, `drawWeatherBack`, `drawWeatherFront`.
- **Create:** `firmware/src/ui/stage_view.cpp` (~355 lines) — `formFor`, `form`, `idleFrame`, `drawBurrs`, `drawStage` (accepting `const StageOverride*`), `drawBubble`, `bubbleAction`.
- **Create:** `firmware/src/ui/motion_net.cpp` (~185 lines) — `isFlipped`, `rollStep`, `motionStep`, `netStep`.
- **Create:** `firmware/src/ui/scenes_games.cpp` (~270 lines) — `PlayPick`, `openPlay`, `startGameScene`, `stepGameScene`, `drawGameScene` (with `Lift`/`Dance` `StageOverride`), `handleGameScene`, `gameSuppressesSeam`.
- **Create:** `firmware/src/ui/scenes_status.cpp` (~125 lines) — `enterStatus`, `drawStatus`, `handleStatus`.
- **Create:** `firmware/src/ui/scenes_setup.cpp` (~345 lines) — `Hatch`, `Name`, `ClockSet`, `Settings`, `ResetAsk`, `WifiSetup`, `MotionSetup`.
- **Create:** `firmware/src/ui/scenes_care.cpp` (~335 lines) — `Home`, `WakeAsk`, `SendOff`, `Carousel`, `Pantry`, `Brush`, `Shop`, `react`, `openItem`, `bubbleAct`, `greet`, `finishSendOff`.
- **Create:** `firmware/src/ui/console.cpp` (~235 lines) — `printStat`, `consoleLine` (including `rng <seed>` deterministic hook).
- **Modify:** `firmware/src/ui/app.cpp` (shrinks from ~2,350 lines down to ~225 lines) — Static `AppContext`, gesture queue, `setScene`, `swallowHeldButtons`, `maybeSave`, `begin`, `update`, and public `app::*` wrappers.

---

### Task 1: Create `ui_internal.h` (`AppContext`, `sceneTraits`, `StageOverride`) & Wire `app.cpp` State

**Files:**
- Create: `firmware/src/ui/ui_internal.h`
- Modify: `firmware/src/ui/app.cpp`

**Interfaces:**
- Consumes: `app.h`, `gen/art.h`, `ui/gfx.h`, `motion.h`, `pcg32.h`, `game_leaves.h`, `game_echo.h`, `game_lift.h`, `game_dance.h`, `game_drip.h`.
- Produces: Complete `app::detail` / `app` internal header contract (`ui_internal.h`) consumed by all 10 UI `.cpp` modules in Tasks 2–6.

- [ ] **Step 1: Create `firmware/src/ui/ui_internal.h` with complete shared types and module declarations**

Create `firmware/src/ui/ui_internal.h`:
```cpp
// Internal UI types, AppContext, and module boundaries shared across src/ui/*.cpp.
#pragma once
#include <cstddef>
#include <cstdint>

#include "app.h"
#include "game_dance.h"
#include "game_drip.h"
#include "game_echo.h"
#include "game_leaves.h"
#include "game_lift.h"
#include "gen/art.h"
#include "motion.h"
#include "pcg32.h"
#include "ui/gfx.h"

namespace app {

// Framebuffer palette indices
constexpr uint8_t C_BLACK = 0, C_TEXT = 1, C_CELL = 2, C_CELL_HELD = 3, C_WARN = 4, C_WHITE = 5, C_DIM = 6,
                  C_STRIP = 7, C_BORDER = 8, C_ACCENT = 9;
constexpr uint8_t E_MOSS_DARK = 16 + 5, E_MOSS = 16 + 6, E_MOSS_LIGHT = 16 + 7, E_WATER_LIGHT = 16 + 10,
                  E_FOAM = 16 + 11, E_GLOW = 16 + 12;
constexpr uint8_t W_PETAL = 48, W_LEAF = 49;
constexpr uint8_t C_SEAM = 32 + 10;
constexpr uint8_t C_OUTLINE = 32 + 1;

constexpr uint32_t kIdleFrameMs = 125, kGameFrameMs = 40, kScreenOffMs = 30000;
constexpr int PET_LX = 20, PET_LY = 16;
constexpr int stagePy(int ly) { return gfx::STAGE_Y + ly * 2; }

enum class Scene : uint8_t {
  Hatch, Name, ClockSet, Home, Carousel, Pantry, Brush, Status, Settings,
  Leaves, WakeAsk, SendOff, MotionSetup, PlayPick, Echo, WifiSetup, Lift,
  Dance, ResetAsk, Drip, Shop
};

enum ItemId : int {
  kItPantry, kItBrush, kItPlay, kItRead, kItBed, kItMend, kItStatus, kItSettings, kItShop, kItCount
};

enum class Anim : uint8_t {
  None, Eat, Snack, Happy, Refuse, Brush, Revive, Wake, Evolve, Farewell, Dizzy, Tea, Tuck, Hi, Read
};

constexpr int animLen(Anim a) {
  switch (a) {
    case Anim::Eat: return 28;
    case Anim::Snack: return 22;
    case Anim::Brush: return 8;
    case Anim::Revive: return 20;
    case Anim::Wake: return 16;
    case Anim::Evolve: return 48;
    case Anim::Farewell: return 56;
    case Anim::Dizzy: return 28;
    case Anim::Tea: return 30;
    case Anim::Tuck: return 20;
    case Anim::Read: return 36;
    default: return 14;
  }
}

struct SceneTraits {
  uint8_t frameMs;
  bool isGame;
  bool alwaysKeepAwake;
};

constexpr SceneTraits sceneTraits(Scene sc) {
  switch (sc) {
    case Scene::Leaves:
    case Scene::Echo:
    case Scene::Lift:
    case Scene::Dance:
    case Scene::Drip:
      return {uint8_t(kGameFrameMs), true, true};
    case Scene::ClockSet:
    case Scene::MotionSetup:
    case Scene::WifiSetup:
      return {uint8_t(kIdleFrameMs), false, true};
    default:
      return {uint8_t(kIdleFrameMs), false, false};
  }
}

struct WeatherFxState {
  uint32_t nextLightningMs = 0;
  uint32_t nextSnowDustMs = 0;
  uint8_t lightningStage = 0;
  uint8_t snowDust = 0;
  uint8_t snowPuffFrames = 0;
  pet::Weather lastShown = pet::Weather::Clear;
  bool init = false;
};

struct AppContext {
  pet::Pet* pet = nullptr;
  Scene scene = Scene::Home;
  bool screenOn = true;
  uint32_t lastInputMs = 0, frame = 0, nextFrameMs = 0;
  bool dirty = false, urgentSave = false;
  uint32_t dirtySinceMs = 0, lastSaveMs = 0;

  // Home & reaction animations
  Anim anim = Anim::None;
  int animFrame = 0;
  uint32_t peekUntilMs = 0;
  bool nuzzling = false;
  uint32_t nextBlinkMs = 2000, blinkUntilMs = 0;
  uint32_t toastUntilMs = 0;
  uint32_t greetStartMs = 0, greetEndMs = 0, lastCheckInMs = 0;
  uint32_t sweatyUntil = 0, nuzzleGlowUntil = 0;
  bool sendOffAsked = false;
  char toast[40] = {};

  // Held-button visual feedback
  bool midDown = false, midLongFired = false, rightDown = false;
  uint32_t midDownMs = 0, rightDownMs = 0;

  // Motion & tilt roll
  pet::MotionGestures motion;
  uint32_t nextImuMs = 0, lastRollMs = 0, lastMotionDewMs = 0, autoFlipSince = 0;
  float rollPos = 0.0f, rollVel = 0.0f;
  int rollX = 0;
  int16_t lastAcc[3] = {0, 0, 1000};
  bool autoFlipped = false;

  // Weather visuals & Network sync state
  WeatherFxState weather;
  uint32_t lastTzMs = 0;
  bool syncRequested = false;

  // Mini-games & transient RNG
  pet::Pcg32 gameRng;
  int playIdx = 0;
  pet::games::LeavesGame leaves;
  pet::games::EchoGame echo;
  pet::games::LiftGame lift;
  pet::games::DanceGame dance;
  pet::games::DripGame drip;

  // Scene cursors & buffers
  int carouselIdx = 0, pantryIdx = 0, statusPage = 0, settingsIdx = 0, settingsTop = 0, shopIdx = 0;
  bool editing = false;
  int brushLast = -1, brushSweeps = 0;
  int csField = 0, csHour = 12, csMin = 0, csDay = 1, csMon = 1, csYear = 2026;
  uint32_t csBaseEpoch = 0;
  char nameBuf[9] = {};
  int nameLen = 0, nameChar = 0;
  uint32_t hatchStartMs = 0, hatchWobbleUntil = 0, hatchPhaseMs = 0;
  int hatchPhase = 0;
  int msStep = 0, msN = 0;
  uint32_t msCaptureAt = 0;
  int32_t msSum[3] = {};
  int16_t msAvg[4][3] = {};
};

struct StageOverride {
  const art::Sprite* body = nullptr;
  int8_t dx = 0;
  int8_t dy = 0;
  bool flip = false;
  bool hideBurrs = false;
  void (*drawProp)(const AppContext& ctx, int petDx, uint32_t now) = nullptr;
};

// app.cpp core helpers
AppContext& ctx();
void setScene(AppContext& c, Scene next, uint32_t nowMs, bool swallowHeld = false);
void swallowHeldButtons(AppContext& c);
void pushEvent(Btn b, Kind k);
void sleepScreenNow(AppContext& c);

// chrome.cpp
uint32_t nowEpoch();
void setEpoch(uint32_t e);
void showToast(AppContext& c, const char* s, uint32_t now, uint32_t ms = 1800);
void startAnim(AppContext& c, Anim a);
void formatDate(const AppContext& c, uint32_t epoch, char* out, size_t n, bool withYear = true);
int localMinutes(const AppContext& c, uint32_t epoch);
void animateSeam(const AppContext& c, uint32_t now, uint16_t brightOverride = 0);
void updateLed(const AppContext& c);
void softKeys(const AppContext& c, const char* l, const char* m, const char* r);
void statusStrip(const AppContext& c);
void drawPips(int x, int y, const art::Sprite& glyph, uint8_t value, const char* label = nullptr);
void drawToast(const AppContext& c, uint32_t now);

// weather_fx.cpp
const char* weatherToast(pet::Weather w);
void resetWeatherFx(AppContext& c, pet::Weather current);
void triggerSnowPuff(AppContext& c, uint32_t now);
void weatherStep(AppContext& c, uint32_t now);
void drawWeatherBack(uint32_t now, pet::Season season, pet::Weather weather, bool night);
void drawWeatherFront(const AppContext& c, uint32_t now, pet::Weather weather, int bx, int by, bool petPresent);

// stage_view.cpp
const art::FormFrames& formFor(pet::Stage st);
const art::FormFrames& form(const AppContext& c);
void drawStage(AppContext& c, uint32_t now, const StageOverride* ov = nullptr);
void drawBubble(AppContext& c, uint32_t now);
const char* bubbleAction(const AppContext& c);

// motion_net.cpp
bool isFlipped(const AppContext& c);
void rollStep(AppContext& c, uint32_t now);
void motionStep(AppContext& c, uint32_t now);
void netStep(AppContext& c, uint32_t now);

// scenes_care.cpp
void react(AppContext& c, pet::Reaction r, Anim okAnim, uint32_t now);
void openItem(AppContext& c, int idx, uint32_t now);
void bubbleAct(AppContext& c, uint32_t now);
void greet(AppContext& c, uint32_t now);
void finishSendOff(AppContext& c, uint32_t now);
void drawCareScene(AppContext& c, uint32_t now);
void handleCareScene(AppContext& c, const Ev& e, uint32_t now);

// scenes_games.cpp
void openPlay(AppContext& c, uint32_t now);
void startGameScene(AppContext& c, Scene gameScene, uint32_t now);
void stepGameScene(AppContext& c, uint32_t now);
void drawGameScene(AppContext& c, uint32_t now);
void handleGameScene(AppContext& c, const Ev& e, uint32_t now);
bool gameSuppressesSeam(const AppContext& c);

// scenes_status.cpp
void enterStatus(AppContext& c);
void drawStatus(AppContext& c, uint32_t now);
void handleStatus(AppContext& c, const Ev& e, uint32_t now);

// scenes_setup.cpp
void enterClockSet(AppContext& c);
void enterSettings(AppContext& c);
void hatchStep(AppContext& c, uint32_t now);
void motionSetupStep(AppContext& c, uint32_t now);
void drawSetupScene(AppContext& c, uint32_t now);
void handleSetupScene(AppContext& c, const Ev& e, uint32_t now);

// console.cpp
void printStat(const AppContext& c);

}  // namespace app
```

- [ ] **Step 2: Adapt `firmware/src/ui/app.cpp` to own static `AppContext g_ctx` and compile against `ui_internal.h`**

In `firmware/src/ui/app.cpp`:
1. `#include "ui_internal.h"` and remove the duplicate enum/struct/global declarations now defined in `ui_internal.h`.
2. Instantiate `AppContext g_ctx;` (`AppContext& ctx() { return g_ctx; }`), implement `swallowHeldButtons(AppContext& c)`, `setScene(AppContext& c, Scene next, uint32_t nowMs, bool swallowHeld)`, `pushEvent(Btn b, Kind k)`, and `sleepScreenNow(AppContext& c)`.
3. Update `update(uint32_t now)` to query `const SceneTraits tr = sceneTraits(g_ctx.scene);` for `tr.isGame`, `tr.alwaysKeepAwake || (g_ctx.scene == Scene::Hatch && g_ctx.hatchPhase >= 1)`, and `uint32_t frameMs = (tr.isGame || rolling) ? kGameFrameMs : tr.frameMs;`.

- [ ] **Step 3: Build `ttgo` and run `pio check` + `native` tests, then commit**

Run:
```powershell
& "$env:USERPROFILE\.platformio\penv\Scripts\pio.exe" test -d firmware -e native; if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }; & "$env:USERPROFILE\.platformio\penv\Scripts\pio.exe" run -d firmware -e ttgo; if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }; & "$env:USERPROFILE\.platformio\penv\Scripts\pio.exe" check -d firmware -e ttgo --fail-on-defect=medium --fail-on-defect=high
```
Expected: All builds/checks SUCCEED with zero warnings.

Commit:
```powershell
git add firmware/src/ui/ui_internal.h firmware/src/ui/app.cpp; if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }; git commit -m "Introduce ui_internal.h with AppContext and declarative sceneTraits"
```

---

### Task 2: Extract `chrome.cpp` & `weather_fx.cpp`

**Files:**
- Create: `firmware/src/ui/chrome.cpp`
- Create: `firmware/src/ui/weather_fx.cpp`
- Modify: `firmware/src/ui/app.cpp`

**Interfaces:**
- Consumes: `ui_internal.h`, `hal/buttons.h`, `hal/display.h`, `hal/led.h`, `time_math.h`.
- Produces: Non-anonymous `app::` definitions for all `chrome.cpp` and `weather_fx.cpp` functions declared in `ui_internal.h`.

- [ ] **Step 1: Move chrome/mood/LED/time helpers into `firmware/src/ui/chrome.cpp` (~175 lines)**

Create `firmware/src/ui/chrome.cpp` containing `nowEpoch`, `setEpoch`, `showToast`, `startAnim`, `formatDate`, `localMinutes`, file-local `Mood` + `currentMood(const AppContext&)`, `animateSeam`, `updateLed`, `softKeys`, `statusStrip`, `drawPips`, and `drawToast`, removing their copies from `app.cpp`. Ensure `STAGE_PY` is replaced with `stagePy(...)` everywhere.

- [ ] **Step 2: Move weather particle & lightning/snow effects into `firmware/src/ui/weather_fx.cpp` (~220 lines)**

Create `firmware/src/ui/weather_fx.cpp` containing `weatherToast`, `resetWeatherFx`, `triggerSnowPuff`, file-local `posMod` + `drawRainStreak`, `weatherStep`, `drawWeatherBack`, and `drawWeatherFront`, operating on `c.weather.*` and removing their copies from `app.cpp`.

- [ ] **Step 3: Build `ttgo` and run `pio check`, then commit**

Run:
```powershell
& "$env:USERPROFILE\.platformio\penv\Scripts\pio.exe" run -d firmware -e ttgo; if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }; & "$env:USERPROFILE\.platformio\penv\Scripts\pio.exe" check -d firmware -e ttgo --fail-on-defect=medium --fail-on-defect=high
```
Expected: `ttgo` build and `cppcheck` SUCCEED with zero warnings.

Commit:
```powershell
git add firmware/src/ui/chrome.cpp firmware/src/ui/weather_fx.cpp firmware/src/ui/app.cpp; if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }; git commit -m "Extract UI chrome and weather_fx translation units"
```

---

### Task 3: Extract `stage_view.cpp` (with `StageOverride`) & `motion_net.cpp`

**Files:**
- Create: `firmware/src/ui/stage_view.cpp`
- Create: `firmware/src/ui/motion_net.cpp`
- Modify: `firmware/src/ui/app.cpp`

**Interfaces:**
- Consumes: `ui_internal.h`, `hal/display.h`, `hal/imu.h`, `hal/net.h`, `time_math.h`.
- Produces: Game-decoupled `drawStage(AppContext&, uint32_t, const StageOverride*)` in `stage_view.cpp` (~355 lines) and IMU/tilt/NTP background steppers in `motion_net.cpp` (~185 lines).

- [ ] **Step 1: Move stage/pet rendering into `firmware/src/ui/stage_view.cpp` using `StageOverride`**

Create `firmware/src/ui/stage_view.cpp` containing `formFor`, `form`, file-local `idleFrame` and `drawBurrs`, `drawStage(AppContext& c, uint32_t now, const StageOverride* ov)`, `drawBubble`, and `bubbleAction`:
- In `drawStage`, replace the `else if (scene == Scene::Lift)` and `else if (scene == Scene::Dance ...)` branches with:
  ```cpp
  } else if (ov && ov->body) {
    body = ov->body;
    dx = ov->dx;
    dy = ov->dy;
    flip = ov->flip;
  ```
- Replace `scene != Scene::Lift && scene != Scene::Dance` on `drawBurrs` with `!(ov && ov->hideBurrs)`.
- Replace the inline `if (scene == Scene::Lift)` barbell block with:
  ```cpp
  if (ov && ov->drawProp) ov->drawProp(c, dx, now);
  ```
- Update `drawLift` and `drawDance` (currently still in `app.cpp`, moving to `scenes_games.cpp` in Task 4) to construct a `StageOverride` and pass `&ov` to `drawStage(c, now, &ov)`.

- [ ] **Step 2: Move IMU/tilt/NTP background loops into `firmware/src/ui/motion_net.cpp`**

Create `firmware/src/ui/motion_net.cpp` containing `isFlipped`, `rollStep`, `motionStep` (delegating to `motionSetupStep(c, now)` when `c.scene == Scene::MotionSetup` and `sleepScreenNow(c)` on face-down), and `netStep`, removing their copies from `app.cpp`.

- [ ] **Step 3: Build `ttgo` and run `pio check`, then commit**

Run:
```powershell
& "$env:USERPROFILE\.platformio\penv\Scripts\pio.exe" run -d firmware -e ttgo; if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }; & "$env:USERPROFILE\.platformio\penv\Scripts\pio.exe" check -d firmware -e ttgo --fail-on-defect=medium --fail-on-defect=high
```
Expected: `ttgo` build and `cppcheck` SUCCEED with zero warnings.

Commit:
```powershell
git add firmware/src/ui/stage_view.cpp firmware/src/ui/motion_net.cpp firmware/src/ui/app.cpp; if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }; git commit -m "Extract stage_view (decoupled via StageOverride) and motion_net modules"
```

---

### Task 4: Extract `scenes_games.cpp` & `scenes_status.cpp`

**Files:**
- Create: `firmware/src/ui/scenes_games.cpp`
- Create: `firmware/src/ui/scenes_status.cpp`
- Modify: `firmware/src/ui/app.cpp`

**Interfaces:**
- Consumes: `ui_internal.h`, `lib/pet_games`, `hal/buttons.h`, `hal/imu.h`, `hal/save.h`.
- Produces: `openPlay`, `startGameScene`, `stepGameScene`, `drawGameScene`, `handleGameScene`, `gameSuppressesSeam` (`scenes_games.cpp`, ~270 lines) and `enterStatus`, `drawStatus`, `handleStatus` (`scenes_status.cpp`, ~125 lines).

- [ ] **Step 1: Move `PlayPick` and all 5 mini-game UI adapters/renderers into `firmware/src/ui/scenes_games.cpp`**

Create `firmware/src/ui/scenes_games.cpp` owning:
- `openPlay(AppContext& c, uint32_t now)`
- `startGameScene(AppContext& c, Scene gameScene, uint32_t now)` (used by both `PlayPick` and `console.cpp` `go lift|dance|drip|echo|leaves`)
- `stepGameScene(AppContext& c, uint32_t now)` + `finishGameOutcome`
- `drawGameScene(AppContext& c, uint32_t now)` (`PlayPick`, `Leaves`, `Echo`, `Lift` with `StageOverride` + `drawLiftBarbellProp`, `Dance` with `StageOverride`, `Drip`)
- `handleGameScene(AppContext& c, const Ev& e, uint32_t now)`
- `bool gameSuppressesSeam(const AppContext& c)` (`return c.scene == Scene::Echo && c.echo.litStone() >= 0;`)

- [ ] **Step 2: Move 4-page `Status` scene into `firmware/src/ui/scenes_status.cpp`**

Create `firmware/src/ui/scenes_status.cpp` owning `enterStatus`, `drawStatus` (Needs, Life, Personality, Journal), and `handleStatus`. Remove the moved functions/cases from `app.cpp`.

- [ ] **Step 3: Build `ttgo` and run `pio check`, then commit**

Run:
```powershell
& "$env:USERPROFILE\.platformio\penv\Scripts\pio.exe" run -d firmware -e ttgo; if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }; & "$env:USERPROFILE\.platformio\penv\Scripts\pio.exe" check -d firmware -e ttgo --fail-on-defect=medium --fail-on-defect=high
```
Expected: `ttgo` build and `cppcheck` SUCCEED with zero warnings.

Commit:
```powershell
git add firmware/src/ui/scenes_games.cpp firmware/src/ui/scenes_status.cpp firmware/src/ui/app.cpp; if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }; git commit -m "Extract scenes_games and scenes_status UI modules"
```

---

### Task 5: Extract `scenes_setup.cpp` & `scenes_care.cpp`

**Files:**
- Create: `firmware/src/ui/scenes_setup.cpp`
- Create: `firmware/src/ui/scenes_care.cpp`
- Modify: `firmware/src/ui/app.cpp`

**Interfaces:**
- Consumes: `ui_internal.h`, `hal/display.h`, `hal/imu.h`, `hal/net.h`, `hal/save.h`, `time_math.h`.
- Produces: Onboarding/configuration scenes (`scenes_setup.cpp`, ~345 lines) and Home/menu/care/shop scenes (`scenes_care.cpp`, ~335 lines).

- [ ] **Step 1: Move `Hatch`, `Name`, `ClockSet`, `Settings`, `ResetAsk`, `WifiSetup`, and `MotionSetup` into `firmware/src/ui/scenes_setup.cpp`**

Create `firmware/src/ui/scenes_setup.cpp` implementing `enterClockSet`, `enterSettings`, `hatchStep`, `motionSetupStep`, `drawSetupScene`, and `handleSetupScene` (covering `Scene::Hatch`, `Scene::Name`, `Scene::ClockSet`, `Scene::Settings`, `Scene::ResetAsk`, `Scene::WifiSetup`, `Scene::MotionSetup`).

- [ ] **Step 2: Move `Home`, `WakeAsk`, `SendOff`, `Carousel`, `Pantry`, `Brush`, and `Shop` into `firmware/src/ui/scenes_care.cpp`**

Create `firmware/src/ui/scenes_care.cpp` implementing `react`, `openItem`, `bubbleAct`, `greet`, `finishSendOff`, `drawCareScene`, and `handleCareScene` (covering `Scene::Home`, `Scene::WakeAsk`, `Scene::SendOff`, `Scene::Carousel`, `Scene::Pantry`, `Scene::Brush`, `Scene::Shop`).

- [ ] **Step 3: Build `ttgo` and run `pio check`, then commit**

Run:
```powershell
& "$env:USERPROFILE\.platformio\penv\Scripts\pio.exe" run -d firmware -e ttgo; if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }; & "$env:USERPROFILE\.platformio\penv\Scripts\pio.exe" check -d firmware -e ttgo --fail-on-defect=medium --fail-on-defect=high
```
Expected: `ttgo` build and `cppcheck` SUCCEED with zero warnings.

Commit:
```powershell
git add firmware/src/ui/scenes_setup.cpp firmware/src/ui/scenes_care.cpp firmware/src/ui/app.cpp; if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }; git commit -m "Extract scenes_setup and scenes_care UI modules"
```

---

### Task 6: Extract `console.cpp`, Add `rng <seed>` Hook & Verify All `src/ui/` Line Budgets

**Files:**
- Create: `firmware/src/ui/console.cpp`
- Modify: `firmware/src/ui/app.cpp`

**Interfaces:**
- Consumes: `ui_internal.h`, `hal/display.h`, `hal/led.h`, `hal/net.h`, `hal/save.h`.
- Produces: Standalone `console.cpp` (~235 lines) preserving `tools/drive.py` commands + `rng <seed>` deterministic game-RNG hook, and a slim ~225-line `app.cpp` router.

- [ ] **Step 1: Move `printStat` and `consoleLine` into `firmware/src/ui/console.cpp` and add `rng <seed>`**

Create `firmware/src/ui/console.cpp` implementing `printStat(const AppContext& c)` and `void consoleLine(const char* line)`:
- Preserve every existing command (`stat`, `set`, `warp`/`ff`, `btn`, `do`, `go`, `shot`, `heap`, `time`, `led`, `save [dump]`, `wifi`, `ntp`, `imu`, `hatch`, `weather`, `season`, `reset`) verbatim.
- Route `go lift|dance|drip|echo|leaves` through `startGameScene(c, ...)` and `weather` reset through `resetWeatherFx(c, ...)`.
- Add deterministic test-driver command `rng <seed>`:
  ```cpp
  } else if (!std::strcmp(cmd, "rng") && n >= 2) {
    uint64_t seed = std::strtoull(arg, nullptr, 0);
    c.gameRng.seed_(seed, 0xda3e39cb94b95bdbULL);
    Serial.printf("game rng seeded: %llu\n", (unsigned long long)seed);
  ```

- [ ] **Step 2: Trim `firmware/src/ui/app.cpp` to clean top-level lifecycle, input queue, save policy, and scene dispatch**

Ensure `app.cpp` contains only `g_ctx` (`ctx()`), gesture queue (`pollGestures`, `popEvent`, `pushEvent`, `swallowHeldButtons`), `setScene`, `sleepScreenNow`, `maybeSave`, `thePet`, `markDirty`, `forceSave`, `showClockSet` (calling `enterClockSet(g_ctx)`), `begin`, and `update`.

- [ ] **Step 3: Enforce ≤ 380-line ceiling on every `src/ui/*` file and run full verification gate, then commit**

Run:
```powershell
$over = Get-ChildItem -Path firmware\src\ui -Include *.cpp,*.h -Recurse | ForEach-Object {
  $lines = (Get-Content $_.FullName | Measure-Object -Line).Lines
  [PSCustomObject]@{ File = $_.Name; Lines = $lines }
}; $over | Format-Table -AutoSize; if ($over | Where-Object { $_.Lines -gt 380 }) { Write-Error "File over 380 lines!"; exit 1 }
& "$env:USERPROFILE\.platformio\penv\Scripts\pio.exe" test -d firmware -e native; if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
& "$env:USERPROFILE\.platformio\penv\Scripts\pio.exe" run -d firmware -e ttgo; if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
& "$env:USERPROFILE\.platformio\penv\Scripts\pio.exe" check -d firmware -e ttgo --fail-on-defect=medium --fail-on-defect=high
```
Expected: Every file in `firmware/src/ui/` reports `Lines <= 380`; all native tests, `ttgo` firmware build, and `cppcheck` PASS with zero warnings.

Commit:
```powershell
git add firmware/src/ui/console.cpp firmware/src/ui/app.cpp; if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }; git commit -m "Extract serial console module and complete src/ui modularization"
```
