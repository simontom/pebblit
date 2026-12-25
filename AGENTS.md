# Agent Engineering Guide — Pebblit

Read [HANDOFF.md](HANDOFF.md) for current project status and hardware facts, and [docs/clean_code.md](docs/clean_code.md) for mandatory module boundaries and the 10-point code-review checklist.

## Machine Setup
When asked to "check and install missing everything for this repository" (or similar), on Windows:
1. Check: `powershell -ExecutionPolicy Bypass -File setup.ps1` (changes nothing). Tell the user what is missing.
2. Install the required tools: the same command with `-Install`. A tool that is still missing right after its install usually needs a new terminal.
3. If optional items are missing, ask once before adding `-Extras`: it installs GitHub CLI, Claude Code CLI, Trail and the `mattpocock-skills` and `superpowers` plugins. Trail's hooks and both plugins go into `~/.claude`, so they apply to every repo on the machine. Afterwards, tell the user to restart Claude Code.
4. Run the verification gate below. The first firmware build downloads the ESP32 toolchain.
5. List what only the user can do: `gh auth login`, `git config` name/email, and the CP210x driver if the board has no COM port.

No skill is required to build or test. Reviews use Claude Code's built-in `/code-review`. The plans under `docs/superpowers/` name `superpowers:*` skills, which come from the `superpowers` plugin. Where a skill and this file disagree, this file wins.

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
The same commands side by side: `powershell -ExecutionPolicy Bypass -File firmware/tools/gate.ps1` (must end with `GATE GREEN`).
The gate does not build `peer_test/` and `headless/`. After a change in `src/hal`, `board_pins.h` or the party code also run `pio run -d peer_test` and `pio run -d headless`.

## Non-Negotiable Invariants
- **Hardware:** Never call `Wire.begin()` / `SPI.begin()` without explicit pins from `firmware/include/board_pins.h`. Never sleep the ST7735 TN display (turns white; paint black). Speaker is removed (no sound).
- **Pure Core/Games:** `firmware/lib/pet_core` and `firmware/lib/pet_games` are pure C++17 (no Arduino/ESP headers) and must have native Unity tests in `firmware/test/`.
- **Timers & RNG:** Use `pet::timeReached` / `pet::inTimeWindow` for `uint32_t` ms deadlines (49.7-day wrap). Never mutate `PetState::rngState` for cosmetic UI/weather effects.
- **Saves:** `PetState` serialization lives in `lib/pet_core/src/pet_save.*`. Keep `th::sameState()` and migration tests in lockstep with `kSaveSchema`.
- **Reviews:** Keep handwritten files ≤ 450 lines (600 hard cap), separate structural refactors from behavior changes, and run an independent adversarial review against `docs/clean_code.md` per task/PR. Report every finding to the user, nits included, and let them decide what to fix.
