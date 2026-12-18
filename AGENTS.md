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
& "$env:USERPROFILE\.platformio\penv\Scripts\pio.exe" check -d firmware -e ttgo --fail-on-defect=medium --fail-on-defect=high; if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
node firmware/tools/portal_js_test.mjs   # phone-portal page script vs the C++/Python seal vectors (needs python)
node firmware/tools/portal_page_test.mjs # page glue on a fake DOM: typed key, QR fragment, error paths, key changes
```

## Non-Negotiable Invariants
- **Hardware:** Never call `Wire.begin()` / `SPI.begin()` without explicit pins from `firmware/include/board_pins.h`. Never sleep the ST7735 TN display (turns white; paint black). Speaker is removed (no sound).
- **Pure Core/Games:** `firmware/lib/pet_core` and `firmware/lib/pet_games` are pure C++17 (no Arduino/ESP headers) and must have native Unity tests in `firmware/test/`.
- **Timers & RNG:** Use `pet::timeReached` / `pet::inTimeWindow` for `uint32_t` ms deadlines (49.7-day wrap). Never mutate `PetState::rngState` for cosmetic UI/weather effects.
- **Saves:** `PetState` serialization lives in `lib/pet_core/src/pet_save.*`. Keep `th::sameState()` and migration tests in lockstep with `kSaveSchema`.
- **Reviews:** Keep handwritten files ≤ 450 lines (600 hard cap), separate structural refactors from behavior changes, and run an independent adversarial review against `docs/clean_code.md` per task/PR.
