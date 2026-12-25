# Pebblit Clean-Code Standards & Adversarial Code-Review Checklist

## 1. One-Way Layer Architecture
1. `firmware/lib/pet_core/` — Pure C++17 simulation, binary save codec, gestures, motion, time math. **Zero** `<Arduino.h>`, `<Preferences.h>`, or `esp_random()`. 100% tested via `pio test -e native`.
2. `firmware/lib/pet_games/` — Pure C++17 mini-game state machines depending only on `pet_core`. Deterministic via `pet::IRng&` and millisecond/fixed-timestep progression. 100% tested via `pio test -e native`.
3. `firmware/src/hal/` — Thin hardware adapters (`display_lgfx` + `font5x7.h`, `save`, `net`, `net_creds`, `net_portal`, `net_party`, `imu`, `buttons`, `led` + `mood_light.h`, `backlight`). `<LovyanGFX.hpp>` may be `#include`d **only** in `src/hal/display_lgfx.cpp`. Pins come **only** from `include/board_pins.h`.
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
7. **Concurrency & memory:** Zero `volatile` for cross-core FreeRTOS sync (a secure memory wipe may use it) (`std::atomic` acquire/release only); zero heap allocation on the per-frame render/update path; all struct arrays/fields value-initialized (`= {}`); `float` literals carry `f` suffix (review item; `-Wdouble-promotion` is not enabled in `platformio.ini`).
8. **Size & warning budgets:** Touched files ≤ 450 lines (hard cap 600); zero compiler warnings; `cppcheck` clean.
9. **Contracts & originality:** All balancing contracts (`test_contracts`) pass; text/art respects `docs/originality.md` and `docs/world_bible.md`; `tools/drive.py` console commands remain intact.
10. **Commit hygiene:** Structural refactors are 100% behavior-preserving and never mixed in the same commit as runtime bug fixes or gameplay tuning.
