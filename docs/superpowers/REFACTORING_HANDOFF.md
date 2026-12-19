# Pebblit Refactoring & Clean-Code Master Handoff (Gemini 4 Neon Medium + Workers)

> **STATUS: COMPLETED & ARCHIVED** — All 4 phases are merged on main (0e7a756, 223eebf). Current test suite: 176/176 passing across 6 suites.

**Prepared:** 2026-12-14  
**Clean Baseline:** `master` (post-`acadea7`, including Seasons & Weather implementations `cb4a12c`, tracked `pin_probe/` `ada881e`, `bubbleAct` `ItemId` fix `997791d`, and Pebble Lift tuning `ef0aa7c`)  
**Verified Baseline Health:**
- `pio test -d firmware -e native`: **132 / 132 tests passing** (5 suites, ~8.7 s)
- `pio run -d firmware -e ttgo`: **SUCCESS** (`RAM: 25.4% / 83,304 B`, `Flash: 38.9% / 1,222,935 B`)

---

## 1. Specs & Worker-Ready Implementation Plans Index

Every phase has an authoritative **Design Spec** and a zero-placeholder **Implementation Plan** (verified for method parity, test parity, Windows PowerShell 5.1 syntax, and file disjointness):

| Phase | Design Spec | Implementation Plan | Tasks | Summary |
|---|---|---|---|---|
| **Phase 1** | [phase1-guardrails-and-bugfixes-design.md](specs/2026-12-14-phase1-guardrails-and-bugfixes-design.md) | [phase1-guardrails-and-bugfixes.md](plans/2026-12-14-phase1-guardrails-and-bugfixes.md) | 7 | Pure `pet_save` codec + Schema 1–9 tests, `th::sameState()`, `time_math.h`, `Pet::gameResult(..., score)`, strict compiler/`cppcheck`/`.clang-format` gates, 49.7-day `millis()` rollover & 25 fps `Lift`/`Dance` fixes, `net.cpp` cross-core `std::atomic`, `AGENTS.md` + `docs/clean_code.md` |
| **Phase 2** | [phase2-pet-games-extraction-design.md](specs/2026-12-14-phase2-pet-games-extraction-design.md) | [phase2-pet-games-extraction.md](plans/2026-12-14-phase2-pet-games-extraction.md) | 4 | Pure C++17 `firmware/lib/pet_games` (`Leaves`, `Echo`, `Lift`, `Dance`, `Drip`) + `test/test_games` native tests + unified `app::Kind::Down` routing |
| **Phase 3** | [phase3-ui-modularization-design.md](specs/2026-12-14-phase3-ui-modularization-design.md) | [phase3-ui-modularization.md](plans/2026-12-14-phase3-ui-modularization.md) | 6 | Split `firmware/src/ui/app.cpp` into 10 focused `.cpp` modules + `ui_internal.h` (`AppContext`, `sceneTraits`, `StageOverride`, `console.cpp` w/ `drive.py` parity; every file ≤ 380 lines) |
| **Phase 4** | [phase4-pet-core-and-tests-split-design.md](specs/2026-12-14-phase4-pet-core-and-tests-split-design.md) | [phase4-pet-core-and-tests-split.md](plans/2026-12-14-phase4-pet-core-and-tests-split.md) | 3 | `Pet::rollDay()` decoupling, prune dead `pet_interfaces.h` virtual classes, split `pet.cpp` (71 symbols -> 4 TUs ≤ 295 lines), split `test_rules` (91 tests -> 4 TUs ≤ 460 lines in 1 fast binary) |

---

## 2. Execution DAG & Parallel Worker Topology

Phase 1 was purposefully engineered (by placing `Pet::gameResult(..., uint16_t score = 0)` and `time_math.h` in Phase 1) so that once Phase 1 finishes, **Track A (Phases 2 -> 3)** and **Track B (Phase 4)** touch **0 overlapping files** (32 files vs 14 files, verified disjoint):

```text
                  ┌────────────────────────────────────────────────────┐
                  │  STAGE 1: Phase 1 (7 Tasks, Serialized Foundation) │
                  │  Guardrails + pet_save + time_math + Bug Fixes     │
                  └─────────────────────────┬──────────────────────────┘
                                            │
                   ┌────────────────────────┴────────────────────────┐
                   ▼                                                 ▼
┌──────────────────────────────────────────┐       ┌─────────────────────────────────────────┐
│  STAGE 2 — WORKER TRACK A (Worktree A)   │       │  STAGE 2 — WORKER TRACK B (Worktree B)  │
│  1. Phase 2: lib/pet_games + test_games  │       │  Phase 4: lib/pet_core split (4 TUs)    │
│  2. Phase 3: src/ui/* split (11 files)   │       │           + test_rules split (91 tests) │
│  Touches: lib/pet_games, test_games,     │       │  Touches: lib/pet_core/src/*,           │
│           src/ui/*, platformio.ini       │       │           test/test_rules/* ONLY        │
└──────────────────┬───────────────────────┘       └─────────────────┬───────────────────────┘
                   └────────────────────────┬────────────────────────┘
                                            ▼
                  ┌────────────────────────────────────────────────────┐
                  │  STAGE 3: Merge Track A + Track B & Final Review   │
                  │  Full native tests + ttgo build + cppcheck + size  │
                  └────────────────────────────────────────────────────┘
```

---

## 3. Critical Operational Rules for Coordinator & Workers

1. **Windows PowerShell 5.1 Syntax Only:**
   - Never use `&&` or `||` in `run_command`. Chain with `; if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }`.
   - PlatformIO CLI path: `& "$env:USERPROFILE\.platformio\penv\Scripts\pio.exe"`.

2. **MANDATORY Parallel Build-Cache Isolation (`PLATFORMIO_WORKSPACE_DIR`):**
   - `firmware/platformio.ini` hardcodes `workspace_dir = ${sysenv.USERPROFILE}/.pio-ws/pebblit` to dodge Windows 260-char path limits.
   - **If two workers run `pio` concurrently without overriding `PLATFORMIO_WORKSPACE_DIR`, they will corrupt each other's `.pio-ws/pebblit/build` object files!**
   - Every parallel worker in an isolated workspace (`Workspace: "share"` / `"branch"` or `git worktree`) **MUST** prefix every `pio` command with a worker-unique short path:
     ```powershell
     $env:PLATFORMIO_WORKSPACE_DIR = "$env:USERPROFILE\.pio-ws\pebblit-trackA"
     & "$env:USERPROFILE\.platformio\penv\Scripts\pio.exe" test -d firmware -e native
     ```

3. **Two-Stage Per-Task Quality Gate:**
   - **Automated Gate:** `pio test -d firmware -e native`, `pio run -d firmware -e ttgo`, and (from Phase 1 Task 4 onward) `pio check -d firmware -e ttgo --fail-on-defect=medium --fail-on-defect=high`.
   - **Adversarial Review Gate:** Dispatch a fresh read-only reviewer subagent on each task's `git diff BASE..HEAD` checking spec compliance + the 10-point checklist in `docs/clean_code.md`.

4. **Untracked User Files:**
   - Leave any unrelated untracked files at repo root untouched — always stage explicit paths (`git add <exact-files>`), never `git add -A` or `git clean -fdx`.

---

## 4. Ready-to-Paste Kickoff Prompts for the New Chat (historical, done)

Switch model to **Gemini 4 Neon (Medium)** in a new chat and paste either Option A or Option B:

### Option A (Recommended — Subagent-Driven Coordinator + Parallel Track Workers)
```text
Read docs/superpowers/REFACTORING_HANDOFF.md, HANDOFF.md, and all 4 specs + 4 implementation plans under docs/superpowers/.

Execute the complete 4-phase Pebblit clean-code & modularization roadmap using subagent-driven-development without stopping until all 4 phases are merged and verified on master:
1. Execute Phase 1 (docs/superpowers/plans/2026-12-14-phase1-guardrails-and-bugfixes.md) task-by-task with a fresh implementer subagent and an adversarial reviewer subagent after each task.
2. Once Phase 1 is complete and verified, execute Track A (Phase 2 -> Phase 3) and Track B (Phase 4) in parallel isolated workspaces (remembering $env:PLATFORMIO_WORKSPACE_DIR = "$env:USERPROFILE\.pio-ws\pebblit-<worker>" on every pio command so parallel builds never collide!).
3. Merge both tracks cleanly, run the full verification suite (pio test -e native, pio run -e ttgo, pio check -e ttgo, file line-count audit, RAM/Flash comparison against baseline), run a final whole-branch adversarial review, and report the summary and any rulings made.
```

### Option B (`/swarm` Multi-Agent Board Execution)
```text
/swarm Execute the 4-phase Pebblit refactoring roadmap documented in docs/superpowers/REFACTORING_HANDOFF.md and docs/superpowers/plans/2026-12-14-phase{1..4}-*.md. Run Phase 1 first as our foundation gate, then run Track A (Phases 2 & 3 in workspace:"share" with unique PLATFORMIO_WORKSPACE_DIR) in parallel with Track B (Phase 4 in workspace:"share" with unique PLATFORMIO_WORKSPACE_DIR), enforce adversarial code reviews against docs/clean_code.md on every phase, merge both tracks, and verify all native tests, ESP32 ttgo build, cppcheck, and line-count budgets.
```
