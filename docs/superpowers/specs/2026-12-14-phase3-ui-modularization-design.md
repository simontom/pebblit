# Phase 3 Design Spec: `src/ui/` Modularization (`AppContext`, Stage, Weather FX, Scenes, Console)

**Date:** 2026-12-14  
**Prerequisite:** Phase 2 complete (`lib/pet_games` integrated into `src/ui/app.cpp`, `app::Kind::Down` unified)  
**Parallelism Contract:** File-disjoint from Phase 4 — Phase 3 ONLY creates/modifies files under `firmware/src/ui/`.

---

## 1. Purpose & Scope

Phase 3 decomposes the remaining ~2,350-line `firmware/src/ui/app.cpp` monolith into **10 focused `.cpp` translation units + 1 internal header (`ui_internal.h`)**, each 130–375 lines with one clear responsibility, zero heap allocations, zero virtual `IScene` boilerplate, and **100% unchanged runtime behavior and `src/ui/app.h` public API**.

---

## 2. Target Module Map (`firmware/src/ui/`)

| File | Target Size | Responsibility |
|---|---|---|
| `app.h` | 24 lines | **Unchanged** public interface consumed by `src/main.cpp` (`begin`, `update`, `thePet`, `markDirty`, `forceSave`, `showClockSet`, `consoleLine`). |
| `gfx.h` / `gfx.cpp` | 32 / 245 lines | **Unchanged** 8bpp framebuffer blitter & environment/sick palette tinting. |
| `ui_internal.h` | ~165 lines | Internal `namespace app` types (`Scene`, `ItemId`, `Anim`, `animLen`, `SceneTraits`, `sceneTraits(Scene)`, `StageOverride`, `WeatherFxState`, `AppContext`), palette constants, `setScene()`, and internal module declarations. |
| `chrome.cpp` | ~175 lines | `Mood`, `currentMood`, `animateSeam`, `updateLed`, `softKeys`, `statusStrip`, `drawPips`, `drawToast`, `formatDate`, `localMinutes`, `nowEpoch`, `setEpoch`, `showToast`, `startAnim`. |
| `weather_fx.cpp` | ~220 lines | `weatherToast`, `triggerSnowPuff`, `resetWeatherFx`, `weatherStep`, `drawRainStreak`, `drawWeatherBack`, `drawWeatherFront`. |
| `stage_view.cpp` | ~355 lines | `formFor`, `form`, `idleFrame`, `drawBurrs`, `drawStage(AppContext&, uint32_t now, const StageOverride* ov = nullptr)`, `drawBubble`, `bubbleAction`. Zero dependency on mini-game types. |
| `motion_net.cpp` | ~185 lines | `isFlipped`, `rollStep`, `motionStep` (50 Hz IMU, auto-180° rotation, shake/snow-puff, face-down bedtime), `netStep` (TZ refresh, captive AP completion, NTP clock rebase & daily resync). |
| `scenes_status.cpp` | ~125 lines | `enterStatus`, `drawStatus` (Needs, Life, Personality, Journal), `handleStatus`. |
| `scenes_setup.cpp` | ~345 lines | `Hatch` (`hatchStep`, `drawHatch`, `handleHatch`), `Name`, `ClockSet` (`enterClockSet`, `drawClockSet`, `handleClockSet`), `Settings`, `ResetAsk`, `WifiSetup`, `MotionSetup` (`motionSetupStep`, `drawMotionSetup`, `handleMotionSetup`). |
| `scenes_games.cpp` | ~270 lines | `PlayPick`, `openPlay`, `startGameScene`, `stepGameScene`, `drawGameScene` (constructing `StageOverride` for `Lift` pose/barbell and `Dance` beat pose), `handleGameScene`, `gameSuppressesSeam`. |
| `scenes_care.cpp` | ~335 lines | `Home`, `WakeAsk`, `SendOff`, `Carousel`, `Pantry`, `Brush`, `Shop`, `react`, `openItem`, `bubbleAct`, `greet`, `finishSendOff`. |
| `console.cpp` | ~235 lines | `printStat`, `consoleLine` (preserving `tools/drive.py` commands & `shot` hex dump byte-for-byte, plus `rng <seed>` for deterministic `ctx.gameRng` testing). |
| `app.cpp` | ~225 lines | Owns static `AppContext g_ctx`, gesture queue (`pollGestures`, `popEvent`, `pushEvent`, `swallowHeld`), `setScene`, `maybeSave`, `begin`, `update`, and public `app::*` entry points. |

---

## 3. Key Architectural Boundaries

### 3.1 Explicit `AppContext` & Declarative `sceneTraits(Scene)`
- Replaces 60+ scattered anonymous-namespace globals with a single value-initialized `AppContext` instance (`g_ctx`) passed explicitly (`AppContext& ctx`) to internal subsystem functions.
- `constexpr SceneTraits sceneTraits(Scene s)` centralizes per-scene metadata (`uint8_t frameMs`, `bool isGame`, `bool keepScreenAwake`) in one `switch`, eliminating scattered `scene == ...` lists in `update()`.

### 3.2 `StageOverride` Decoupling (`stage_view.cpp` <-> `scenes_games.cpp`)
- `drawStage()` no longer checks `scene == Scene::Lift` or `scene == Scene::Dance`.
- Instead, `StageOverride` allows a caller (`drawLift` / `drawDance` in `scenes_games.cpp`) to supply an optional body sprite override, `(dx, dy, flip)`, `hideBurrs = true`, and a pre-waterline `void (*drawProp)(AppContext&, int petDx, uint32_t now)` callback (used by `Lift` to draw the twig barbell and effort sweat/sparkles).

### 3.3 Centralized `setScene()` & Serial Console Contract
- `setScene(AppContext& ctx, Scene next, uint32_t nowMs, bool swallowHeld = false)` centralizes scene transitions and optional held-button swallowing (`gestures.swallowHeld()`, `ctx.rightDown = false`, `ctx.midDown = false`).
- `console.cpp` preserves the exact serial syntax and output format expected by `firmware/tools/drive.py` (`SHOT\n<1536 hex chars>\n<128 lines x 320 hex chars>\nEND`, `ok`, `stat`, `set`, `warp`/`ff`, `btn`, `do`, `go`, `weather`, `season`, `save`, `save dump`, `time`, `led`, `wifi`, `ntp`, `imu`, `hatch`, `reset`), and adds `rng <seed>` to seed `ctx.gameRng` deterministically during hardware screenshot scripts.

---

## 4. Verification Criteria
- Every intermediate task in the Phase 3 plan compiles and links cleanly (`pio run -d firmware -e ttgo`) with zero warnings.
- At Phase 3 completion:
  - Every `.cpp` and `.h` file under `firmware/src/ui/` is **≤ 380 lines** (verified by automated line-count check).
  - `pio run -d firmware -e ttgo`, `pio check -d firmware -e ttgo`, and `pio test -d firmware -e native` all pass with zero warnings/defects.
  - Flash and RAM usage stay within ±0.5% of Phase 2 baseline (zero static-buffer bloat or heap allocation).
