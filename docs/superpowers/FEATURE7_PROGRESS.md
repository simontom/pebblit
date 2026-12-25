# Feature 7, friend visits: where the work stands

For whoever goes on with this on another computer. The rules are in [the spec](FEATURE7_FRIEND_VISITS_SPEC.md), the
tasks T1-T10 in [the plan](plans/2026-12-23-friend-visits.md). This file says what is done, what is not, and what was
found on the way. Last update: 2026-12-25, afternoon.

**The supper and the games together work, and everything is in `main`.** All seven
games have been played by three boards over ESP-NOW. The Pebblit itself still runs an older state: the menu item and the
table, without the supper and the games. **All tasks are done and reviewed.** What is left is for the owner, see "Order from
here", and nothing of this has been seen on the display of a Pebblit yet.

## Go on from here
1. `git clone`, then `powershell -ExecutionPolicy Bypass -File setup.ps1` (checks), with `-Install` (installs).
2. Work on a branch from `main`, as always.
3. `powershell -ExecutionPolicy Bypass -File firmware/tools/gate.ps1` must end with `GATE GREEN`.
4. Tell Claude: "Continue Feature 7 from docs/superpowers/FEATURE7_PROGRESS.md".

**To see it:** flash the Pebblit (`pio run -d firmware -e ttgo -t upload`) and open Menu, Friends. A second board as the
friend: flash `peer_test/` on any ESP32-S3 and send it `friend 1`, or `friend 1 leaf` to let it set the leaf. It plays along
(`skill 0-100`, `offer skip`, `play`, `watch`). With one board alone: `party sim 3` in the console before Friends is
opened; `party friend 1 offer lift` lets such a friend ask for a game. Without any
Pebblit: `headless/` runs the whole firmware on a bare ESP32-S3, and `headless/party.py` presses the keys and saves the
screens.

Not on GitHub: `backups/` with the full copy of the Pebblit's flash of 2026-12-23. It is ignored on purpose, because it
holds the saved WiFi passwords and this repository is public. Copy it by hand before you flash the Pebblit elsewhere.

## Branches
Everything is in `main` since 2026-12-25: pull request 1 brought T1 and T2, the pull request from `feature/friend-visits-b` the
rest. The branches `feature/friend-visits*` and `wip/friend-visits*` are deleted.

## Tasks
| Task | State |
|---|---|
| T1 wire format, frame ring, `elapsed()` | done, reviewed, fixed |
| T2 session: seats, handover, stalls, news | done, reviewed twice, fixed |
| T3 pet rules, `contract_supper` | done, reviewed twice, fixed |
| T4 supper, texts, `PartyFriend` | done, reviewed, fixed |
| T5 radio, sync that gives way, `pals` stamp, `peer_test/` | done, reviewed, fixed, measured between boards |
| T6 dinner on the screen | done, reviewed, fixed |
| T7 console, virtual friends, manual, checks on the board | done, but for the checks on a Pebblit with a display |
| T8 rounds of the shared games | done, reviewed, fixed |
| T9 games on the screen | done: list, invitation, strip, card, console, virtual friends that play. The console part was reviewed with the whole branch |
| T10 docs, "As built" | done; one review with 24 findings, corrected |
| Last review of the whole branch | done: 46 findings, 13 about the fixes, 51 about `FriendVisit`, see below |

Order from here: the Pebblit. Of the 13 assumptions in the spec the owner has answered two on 2026-12-25: anyone in range may
join for now (3), and a sleeping pet has no Friends in its menu (11, turned down and changed). The other eleven stand until
the owner says otherwise. **[FEATURE7_PEBBLIT_CHECKS.md](FEATURE7_PEBBLIT_CHECKS.md) lists all that waits for the Pebblit**, with the
backup and the flash command.

## Boards
- The Pebblit runs 735a495 since 2026-12-24, 08:13. Its start was not watched, and it needs one more flash.
- Three ESP32-S3 Super Minis: one runs `headless/`, two run `peer_test/`. None has a display or a sensor.
- `peer_test/table.py` sends commands to several boards on one clock and logs all of them.
- Measured, in `docs/hw_findings.md`: start and stop times, heap, loss per channel, and a supper of three boards.
- Frame time on a bare S3 at 80 MHz, in a shared game with three boards or three virtual friends: 25.0 fps, 84-86 % busy.
- **One bench board restarts now and then, probably a fault of that board.** The one on COM5 did it four times: three times on
  2026-12-24 between 23:00 and 23:20, and on 2026-12-25 at 03:44, 50 s into a run. Each time the interrupt watchdog of core 1
  fired. Two dumps show where core 1 was, one of them from a plain `ping` without a party: in ESP-IDF, in the loop that waits for
  the chip's system timer to answer (`systimer_hal_get_counter_value`). It holds the lock of the scheduler there, so core 0
  waits too. In the other two dumps that place is lost ("Double exception" in the idle task). Nothing of ours is in that
  loop, holds a lock or runs in an interrupt. Its twin never did it, with the same program and for longer. Before some of the
  restarts frames were lost in both directions, up to 53 %. Radio and system timer run from the same crystal, so a bad one would
  explain both, but that is not proven. The Pebblit's ESP32 uses another timer and has no such loop. The party went on without
  the board, as it should. If a Pebblit ever restarts in Friends, look here first.
- **Never tested:** ESP-NOW on the Pebblit's own ESP32, range, walls, four boards, heat, the real colours, a real
  time sync that is cancelled.

## Review findings
Every finding is listed, nits included. The owner decides about the open ones.

**Two reviews of `FriendVisit`, 2026-12-25, 51 findings, and one from the bench (V3).** One compared the old code with the
new (V1), one read tests, texts and documents (V2). No fault that costs a visit anything; the tests were the weak spot. Since then the visit was broken on
purpose in 74 places, one at a time: 70 turn a test red. The other four were lines without any effect: one is gone, three reset
what the way home has cleared already.
| Severity | No. | Finding | State |
|---|---|---|---|
| minor | V1-M1 | The test "my name never on the row of a friend" did not create that situation | fixed: `test_visit_guest.cpp` |
| minor | V1-M2 | No test noticed `letGoOfKeys()`, `petChanged()` after the tea, or the rules of the games in `open()` | fixed |
| nit | V1-N1 | `setGamesRev()` runs in `open()` now, not when the radio is ready | no effect, stays |
| nit | V1-N2 | The line of the supper card is written on every frame of a supper | no effect, stays |
| nit | V1-N3 | Each line of a visit has room for the longest place, 26 letters | stays; `test_text` checks the widths |
| nit | V1-N4 | Another order of two steps in `comeOut()` | no effect, stays |
| nit | V1-N5 | `ShownPet::card` did not say how long it is valid | fixed |
| nit | V1-N6 | `FriendVisit` could be copied, and a copy would point into the first one | fixed |
| nit | V1-N7 | Two includes: one that nobody needs, one in the wrong order | fixed |
| nit | V1-N8 | Documents still named the old files | fixed |
| important | V2-T1 | As V1-M1: that test could not fail | fixed |
| important | V2-T2 | The test for Retry passed without a retry | fixed |
| important | V2-T3 | The test for the goodbye passed without a goodbye | fixed |
| important | V2-T4 | The test for SUPPER-4 did not notice SUPPER-4 | fixed: two tests, for the same card again and for the next supper |
| important | V2-T5 | No test opened a second visit | fixed |
| important | V2-T6 | No test noticed that the pet stays up at the leaf | fixed |
| important | V2-T7 | No test looked at seed, seat, start and slow dance of my game | fixed |
| important | V2-T8 | Most keys were never pressed in a test | fixed: `test_visit_keys.cpp` presses each one |
| important | V2-T9 | As V1-M2, `letGoOfKeys()` | fixed |
| important | V2-T10 | Nothing tested that `next game is yours` comes once, nor its second cause | fixed |
| minor | V2-T11 | Nor that friends see my points while I play | fixed |
| minor | V2-T12 | Nor the rules of my games | fixed |
| minor | V2-T13 | Nor that a pet is saved after the tea | fixed |
| minor | V2-T14 | Nor that friends see when my pet gets sick or grows up | fixed |
| minor | V2-T15 | Nor that a forgotten supper is stored | fixed |
| minor | V2-T16 | A line in `step()` that another line does already | fixed: gone |
| minor | V2-T17 | Two loops in the tests could run for ever | fixed |
| minor | V2-T18 | No test for the pets: held seats, mist, no seat, two glows | fixed |
| minor | V2-T19 | The scene did not say where a text stands | fixed |
| nit | V2-T20 | An assertion inside an `if` | fixed |
| nit | V2-T21 | "Without a word" looked for one word only | fixed |
| nit | V2-T22 | A supper that cannot be stored was not tested through the visit | fixed |
| nit | V2-T23 | Badly wrapped comments | fixed |
| minor | V2-B1 | After a key the board could draw one frame that does not fit: `together 31 skips` over the card when MIDDLE is held | fixed: the page is ready after each key |
| minor | V2-B2 | The radio of the scene was ready at once, and never failed later | fixed |
| nit | V2-B3 | The friends of the scene never end a game, so a round takes its 90 s there | stays, its header says so; `test_crowd_player.cpp` has friends that play |
| minor | V2-B4 | Console and scene each built the `PartyDesk` | fixed: `FriendVisit::run()` |
| minor | V2-N1 | The spec said that a late Play! leads back to the leaf | fixed |
| nit | V2-N2 | `next game is yours` could come for a later round that I had not answered | fixed |
| nit | V2-N3 | After a split table it did not come when the next round had the same number | fixed |
| nit | V2-N4 | The comment of `takeTooLate()` was too narrow | fixed |
| nit | V2-N5 | A pet that has become too tired meanwhile reads it too | stays: by the next game it may have slept |
| nit | V2-N6 | The flag behind it waited for ever for somebody to take it | fixed: it lasts one step |
| minor | V2-I1 | `cardLine()` was public for nobody | fixed |
| minor | V2-I2 | Two old file descriptions in the spec | fixed |
| minor | V2-I3 | This file called F-5 and SUPPER-4 tested | fixed |
| nit | V2-I4 | Parts of the visit could be changed from outside, for the console only | fixed |
| nit | V2-I5 | `ShownLine::what` did not say that only tests read it | fixed |
| nit | V2-I6 | Order of includes and members, a list in a comment without `one moment` | fixed |
| nit | V2-I7 | Five places without `bitOf()` | fixed |
| nit | V2-I8 | A blank line cut the list of known limits in two | fixed |
| nit | V3-1 | Seen on the bench: after `party open` with a pet that has no name, the name picker keeps the strip of the leaf, `3 at the leaf` | fixed: the picker draws its own strip |

**Review of those fixes, 2026-12-25, 13 findings**
| Severity | No. | Finding | State |
|---|---|---|---|
| minor | F-1 | `mineOnTable()` compared only the number of the round. After a split table came together, a late player saw the points of the other half and never read its own | fixed |
| nit | F-2 | On the card my name still stood on the row of seat 0 when the table had no record of me | fixed |
| nit | F-3 | Whoever finished late in the 8 s of the results saw its points for a moment only | fixed |
| nit | F-4 | `PartyPage::about` was missing for Again on the card and for Serve, when the marked friend goes into the mist | fixed |
| nit | F-5 | Six parts of the fixes were noticed by no test | fixed. The first test for SUPPER-4 noticed nothing, see V2-T4 |
| nit | F-6 | The header of `friends_scene.h` left out `party_games.cpp`, and the scene did not know two of the news | fixed |
| nit | F-7 | Five comments stood over the wrong function | fixed |
| nit | F-8 | `party_ui.h` did not name `chrome.cpp` | fixed |
| nit | F-9 | An include in `party_moves.cpp` that nobody needs | fixed |
| nit | F-10 | The spec said two things about who eats along, and did not name all cases of the 400 ms rule | fixed |
| nit | F-11 | `bit()` stands in three files | fixed: `bitOf()` in `party_wire.h`, everywhere since V2-I7 |
| nit | F-12 | `9866503` mixes a clean-up in `net.cpp` with bug fixes | open: the history stays as it is |
| nit | F-13 | In `PartyRound::takeOver()` the variable `start` held an end | fixed |

**Review of the merge with pull request 2, 2026-12-25, 16 findings.** It read what the merge changed and the check list for the
Pebblit. Nothing was lost or doubled. The LEFT button was then tried on a bench board with timed presses, 11 cases, all right.
| Severity | No. | Finding | State |
|---|---|---|---|
| minor | M-1 | The console could open Friends in the middle of a farewell | fixed |
| nit | M-2 | LEFT held at Home while another scene opened: the pet still nuzzled afterwards | fixed: `swallowHeldButtons()` ends it |
| nit | M-3 | The graduation question did not wait for a growth that was still to be shown (console only) | fixed |
| nit | M-4 | The portal freed a scan that it had given up while the radio was still on | fixed, tried with a limit of 300 ms |
| nit | M-5 | An argument alone on its line in `peer_test` | fixed |
| minor | M-6 to M-11 | Check list: `warp` shows no growth, the Pebblit has no `ping`, 5 minutes without a press end a visit, `stat` has no uptime, a wrong name of a game, and the backup was optional without a way back | corrected |
| nit | M-12 to M-16 | Check list: 8 s instead of 12, `Sync time`, `perf` twice, `backups` may be missing; the note about the LEFT button in smoke_test.md | corrected |

**Final review of the whole branch, 2026-12-25, 46 findings.** Four reviewers, and a sceptic for each who tried to refute
them. X1: found by the sceptic. Nothing critical.
| Severity | No. | Finding | State |
|---|---|---|---|
| important | RELEASE-1 | The gate can end with GATE GREEN and exit code 0 although no test ran, or although all tests fail. When cmd.exe cannot open the log file for `> log 2>&1`, it skips the command and leaves ERRORLEVEL at 0. `exit /b %ERRORLEVEL%` then reports success. The gate reads an old log, or none, and prints `ok`. | fixed |
| minor | ENGINE-1 | The note about the three crashes of the bench board names the wrong fault, the wrong core and the wrong place. All three dumps hold an interrupt watchdog timeout on core 1. The ping crash has no double exception at all. There, core 1 hung inside ESP-IDF while it waited for the chip's system timer. | fixed |
| minor | ENGINE-2 | The log is sorted by time, port and text. Lines that arrive in one read have the same time, so they are put in alphabetical order. A crash dump comes out scrambled. | fixed |
| minor | ENGINE-5 | The unexplained restarts of a bench board are not in the spec's 'Known limits' or 'Not tested', nor in docs/hw_findings.md. Only the progress file has them. | fixed |
| minor | ENGINE-X1 | A guest that comes back to its host can keep a wrong, much too early end of the phase (`party_guest.cpp`, `stand()` with `takeDeadline()`). | fixed |
| minor | SUPPER-1 | When the supper card comes up while my own party game is still on the screen, the reward is paid but the player is never told. The code counts the card as read, although the game scene is what the player sees. | fixed |
| minor | SUPPER-2 | The code that joins supper, reward, save and screen (scene_supper.cpp, scene_party.cpp, party_games.cpp) is not compiled by any native test. The tests run a hand-made copy of it. A fault in the real wiring turns no native test red. | fixed: `FriendVisit` in `pet_core` decides all of it now, and the tests drive it. `src/ui` only draws and passes on |
| minor | SUPPER-X1 | When the only friend goes home during the finale, the card with the reward is up for a moment only, and nothing says it again (`Supper::hostStep()`). | fixed |
| minor | GAMES-4 | Another board can change the marked game in my open list, and my next press asks for that other game. The 400 ms rule does not see the change. | fixed |
| minor | RELEASE-2 | The party tests cannot run through on the board, although HANDOFF.md line 30 (`also on the board: pio test -e ttgo`) and the spec line 910-911 (`On the board the session objects are static (the loop stack is 8 KB)`) say so. Several test functions keep whole tables on the stack. SL-11 is listed as left open, but it names only five functions with three Dinner objects; these are others and bigger. | fixed |
| minor | RELEASE-3 | Neither the gate nor the list of commands in AGENTS.md builds `peer_test/` or `headless/`. Both compile the firmware's own sources, and headless keeps its own copy of board_pins.h, so they can break without a sign. | fixed |
| nit | ENGINE-3 | The decoder accepts a table in Results with 'no limit' (0xFFFF), which no honest host sends. The board that takes such a table over inherits it, and then Results never ends. | fixed |
| nit | ENGINE-4 | takeOver() keeps 'Held' seats also when no round runs. Such a seat is never freed around the leaf, so alone() stays false for a host that sits alone. | fixed |
| nit | ENGINE-6 | readyToStart() measures the time since tookOverAt_ even when this host never took a table over. After 24.8 days of uptime that time reads as 0, so the 1 second way out is closed. | fixed |
| nit | ENGINE-7 | Copies of pet::stamp() are left, although commit bbb26e1 is called 'the last two copies of stamp()'. One is in the same file that uses stamp() at line 161. | fixed in `net.cpp`; older places stay |
| nit | ENGINE-8 | The bench command 'ping' takes a negative number and then practically never ends. | fixed |
| nit | ENGINE-9 | The bench friend empties the radio ring in an open 'while'. The firmware takes at most 16 frames per loop with pet::takeFrames(). | refuted |
| nit | SUPPER-3 | News that arrives while the box 'leave the leaf?' is open is thrown away. preparePage() lets each line run its 2.5 s (line 100), but writeWords() returns before it shows it. | fixed |
| nit | SUPPER-4 | What the card says is forgotten as soon as the supper is off the screen for one loop, not when a new supper begins. When a split table heals during the card, the same first supper then says 'happy all over again' instead of '+8 joy +3 dew'. | fixed; a test that notices it came with V2-T4 |
| nit | SUPPER-5 | Whoever came too late and only watches still reads orders that it cannot follow: 'serve your friends!' and 'how to say thank you?', with only Wave and Glow as keys. | fixed |
| nit | SUPPER-6 | The hand-over file does not tell the true state in two places. S-10 'The time bar also shows while only watching' is marked fixed, but the bar still shows. And 38 lines of the lists SC, W and SL still say 'being fixed', although the text above them says that nearly all are fixed. | fixed |
| nit | GAMES-1 | A player who finishes after the 90 s cap and the 8 s of results never reads its score, nor that it was a new best. | fixed, a new best included |
| nit | GAMES-2 | The strip over a game that still runs goes empty when the round is over, and then shows the points and the goal of another round without me. | fixed |
| nit | GAMES-3 | The key Play at the leaf does nothing and says nothing while the only friend still plays after the cap. | fixed |
| nit | GAMES-5 | Again on the result card is a dead key when somebody has joined who cannot play that game. | fixed |
| nit | GAMES-6 | While my seat is lost, the result card shows my name on the row of seat 0. At a full leaf one row is missing. | fixed |
| nit | GAMES-7 | After my own game has ended, the screen can go back to the countdown 'Stone Skip in 1', without any key. | fixed |
| nit | GAMES-8 | Two ways out of a round come without a word: a Play! that reaches the host too late, and a game that ends after 30 s without a press. | fixed: `rested`, and `next game is yours` |
| nit | GAMES-9 | The host sees its own invitation for one loop after its Play or Again. | fixed |
| nit | GAMES-10 | The card says 'together 1 crossings', '1 lifts', '1 glows'. | fixed |
| nit | GAMES-11 | Played alone, Lamb Crossing does not swallow the held buttons at its end. This is older than Feature 7. | fixed for every game played alone: the press that ends it no longer reaches Home |
| nit | GAMES-12 | `party skip` does nothing in an offer, a countdown, a running round or under the results, but the spec says that it 'ends the current course or timer'. | fixed in the spec |
| nit | GAMES-13 | `party pay off` does not hold for games: they are still paid, cost Energy and set personal bests. | fixed in the spec |
| nit | GAMES-14 | Small helpers exist two or three times in pet_core, and two different ones have the same name. | fixed |
| nit | RELEASE-4 | Three numbers of checks in HANDOFF.md are out of date: `960 unit tests` (line 30), `two lanes, 248 + 712` (line 36) and `32 checks` for portal_page_test.mjs. | fixed |
| nit | RELEASE-5 | The hand-over file contradicts itself about what is still open. | fixed |
| nit | RELEASE-6 | The spec says that its assumptions are `still the user's to confirm`, but `Order from here` in FEATURE7_PROGRESS.md and HANDOFF.md do not ask the owner for it. | fixed |
| nit | RELEASE-7 | party.py needs pyserial but does not say so. Its header and HANDOFF.md line 51 show `python headless/party.py ...`. The two scripts of peer_test/ do say that they need PlatformIO's own Python. | fixed |
| nit | RELEASE-8 | The bench scripts can end with a UnicodeEncodeError when their output goes into a pipe or a file. They decode serial data with `replace`, which makes U+FFFD, and then print it. On Windows a pipe uses cp1252, which does not have that character. | fixed |
| nit | RELEASE-9 | Four of about 100 small changes to the new code are noticed by no test. Only the first one is something a player could see. | fixed for the two that a player or tester could notice |
| nit | RELEASE-10 | Small helpers exist two or three times, against the rule `no copies of logic` in docs/clean_code.md. | fixed |
| nit | RELEASE-11 | The length of the glow motif is added up twice with bare numbers (`i < 5`, `* 100u`), although this change adds glow_motif.h with kMotifUnitMs and kMotifSteps for just that. | fixed |
| nit | RELEASE-12 | The comment on PartyPatience::step() is wrong. It says `Each loop, outside a game`, but the scene calls it in every loop, also during a game. | fixed |
| nit | RELEASE-13 | `the longest new test file has 474` lines is out of date. It is test_page.cpp with 466. That is above the 450 lines of AGENTS.md, and no reason is given. | fixed |
| nit | RELEASE-14 | The spec says that the strip leaves `4 letters for 3 players, 2 for 4`. The code gives 5 letters for 3 players and 3 for 4. | fixed |
| nit | RELEASE-15 | Commit fe0cf6b has its whole message in the subject line (303 characters with the hash); the empty line after the title is missing. | open: the history stays as it is |

**Second review, 35 findings: the rounds (R) and what the fixes changed (S)**
| Severity | No. | Finding | State |
|---|---|---|---|
| important | R-1 | A friend that finished out of range lost its points when it came back | fixed |
| important | R-2 | With two friends, the one that came back ended the round of the one that still played | fixed, and rule 6 of the spec changed |
| minor | R-3 | After a split table healed, one host was no player any more | fixed |
| minor | R-4 | A new host may cancel a round that others already play (bad link, host unplugged in the countdown) | **stated in the spec as a known limit**: they play to the end and are paid, but see no common card |
| nit | R-5 | A newcomer on the seat of the friend that asked looked like the one who asked | fixed |
| nit | R-6 | Again did not check that somebody else is free | fixed, and the key is hidden then |
| nit | R-7 | The spec did not know the 0.5 s rule and the timers of Part B | fixed |
| nit | R-8 to R-12 | Five rules without a test: two must be ready, Pebbling on any seat, a late Again, who counts for the goal, the times | tests added |
| nit | R-13 | Three test loops without a limit | fixed |
| nit | R-14, R-15 | Two comments, one wrong, one in the wrong place | fixed |
| important | S-1 | `peer_test/` did not compile | fixed |
| minor | S-2 | A guest that comes late reads "the river serves PIP" in its own words | fixed: the show asks the supper who was served |
| minor | S-3 | An older copy of the table thanked and served again | fixed on `-fixes` |
| minor | S-4 | 31 of 39 changes of `supper_show.cpp` are not noticed by any test | tests added: 106 of 110 such changes are noticed now, and nobody could see the other four |
| nit | S-5 | The card of the last supper may show at the next visit | fixed, test added |
| nit | S-6 | The Supper key does nothing right after OK on the card | fixed |
| nit | S-7 | The card first says "what a lovely evening", then what was really reached | fixed: the line stays empty until it is known |
| nit | S-8 | "one leaf, 1 stones" | fixed |
| nit | S-9 | Paid, but not told, when the seat is lost just then | fixed: the strip or the goodbye tells it |
| nit | S-10 | The time bar also shows while only watching: it began at two thirds then. A watcher keeps the bar on purpose | fixed |
| nit | S-11 | `<` and `>` are shown when they do nothing | fixed |
| nit | S-12 | A dish is shown for a pet that does not eat | fixed |
| nit | S-13 | A raw time of 0 where `stamp()` belongs | fixed |
| nit | S-14 | A new pet on a seat inherits the movement of the one before | fixed |
| nit | S-15 to S-19 | Small things of `peer_test/` and its scripts | fixed |
| nit | S-20 | Spec and code differ on the seat of a board that restarted | fixed |

**First review of supper, scene and wiring, 49 findings (SL, SC, W, listed below):** all are fixed, but for these: SL-2, no fault
found in 3500 evenings (ten rare ones end without a finale, because the host vanished before anybody had heard of the
supper); SL-11, large stack frames in tests; W-14, only about the history.

**Reviews of the last fixes, 15 + 9 findings, and 24 on the documents:** all closed. The supper ones changed what the player
reads, the scene ones only added tests.

**Design:** 78 findings (23 major, 36 minor, 19 nits), in the spec under "Review amendments". 77 applied, 1 in part.

**T1, 13 findings, all fixed**
| Severity | Finding |
|---|---|
| minor | When the friend who proposed a game left, boards dropped the table. The rule is gone |
| minor | The range check of the host's seat had no test |
| minor | The fuzz test did not see missing length checks. One gap stays: `len < kTableHeadLen` alone can be deleted unnoticed |
| minor | The rule for the ring's `clear()` had no test |
| nit | Fuzz assertions that never ran, and copies that were not damaged |
| nit | The limit case of the proposer's seat was not tested |
| nit | "`decode()` fills only the named frame" was not tested |
| nit | A comment named the wrong limit for safe indexes (`kWireSeats` is right) |
| nit | `liveFits()` said yes for a seat that does not exist |
| nit | The goodbye of a host with another version was lost |
| nit | The limit of `elapsed()`, 24.8 days, was not written down |
| nit | Enum limits were tied to each other by hand |
| nit | The ring test with two threads could hang |

**T3, 13 findings of the first review, all fixed**
| Severity | Finding |
|---|---|
| major | The guard in `markShown()` did not help, and the contract skipped the step on Home |
| major | The checks for sniffles and deep sleep checked nothing in 3 of 7 play styles |
| minor | The contract did not use `keepCompany()` |
| minor | "Never harms" holds only for short visits |
| minor | A wrong reason in the spec for the look before the care |
| minor | The company flag survived a restore |
| nit | A Dewstone was paid for a supper |
| nit | The guard cost a pet its credit for an answered call |
| nit | Two neighbouring days could share a key |
| nit | Leaving in the first minute after 19:00 sent the pet to bed at once |
| nit | Missing test cases |
| nit | A misleading name in the contract (`otherwise`) |
| nit | `tick / 1440` in four places |

**T3, second review**
| Severity | Finding | State |
|---|---|---|
| minor | The spec quoted figures of another play style, and still described the removed guard | fixed |
| minor | A new test could not fail | fixed |
| minor | Nothing noticed when a restored pet kept its late evening | fixed |
| minor | The pet that visits also answers Home once more a day than its twin, which can hide a small harm | written into the spec |
| nit | A pet that is paused right after a daytime visit and comes back at 21:00 may stay up 20 minutes | open, no change suggested |
| nit | A condition in `keepCompany()`'s rule no longer changes anything | open, no change suggested |

**T5 radio, 16 findings**
| Severity | Finding | State |
|---|---|---|
| minor | An owed sync and a party that asks again and again could lock each other out | fixed: a request holds the radio for a second |
| minor | A LEFT press of 300-400 ms on a dark screen also acted | fixed |
| minor | A cancelled scan was freed while the core could still use it | fixed. `net_portal.cpp` had the same older order: fixed, closed six times on a bench board, four of them during its scan |
| minor | A scan that failed counted as "no network here" | fixed |
| minor | 4 s are too short for a hidden network | fixed: 12 s as before, a cancel ends the wait |
| minor | The one wait that cannot be cancelled, a name lookup, was neither measured nor named | written down, still not measured |
| minor | `peer_test` claimed to be the scripted friend | comment corrected, the friend is still to come |
| minor | The figures could not be repeated from the program they named | written down |
| minor | "Loss in both directions" was the same loss counted twice; a cause was ruled out too firmly | corrected |
| nit | A comment in `peer_test` contradicted the measurement | fixed |
| minor | `ping` could report a wrong loss at the start and the end | fixed: numbered runs with a closing frame |
| nit | `open` twice waited 15 s and failed | fixed |
| minor | A `pals` record over 64 bytes reads as "no supper yet" | rule: anything larger gets its own key |
| nit | A sync that is done but not yet acknowledged says "busy" for one loop | open, harmless |
| nit | A frame was not set to zero before use | fixed |
| nit | LEFT holds of 400 ms and more do nothing in PlayPick, Status, Bed, WakeAsk, Leaves, Echo and on Home in deep sleep (older) | open |

**T2 session, 25 findings.** 1 to 13, 16, 18, 20 to 22 and 25 are fixed; see the commits of `feature/friend-visits`.
| No. | Severity | Finding |
|---|---|---|
| 1 | major | No test noticed when a guest left without a goodbye |
| 2 | major | "Set leaf" could lead back to the friends' table, after I had once taken it over |
| 3 | minor | "Waves goodbye" was shown for friends that had not left: two halves of a table that meet, a host that changes |
| 4 | minor | A pause of more than 250 ms after leaving cut the goodbyes short |
| 5 | minor | The goodbye of a host that joins another table could be lost completely |
| 6 | minor | Supper and round numbers were used twice after a vain visit elsewhere |
| 7 | minor | `live()` was wiped when it was set while the last goodbye was still going out |
| 8 | minor | `mySeat()` kept the old seat on the list of leaves |
| 9 | minor | `deadline()` stayed true without a table |
| 10 | minor | Two seats with one MAC could both become present; then everybody drops the table. Needs a forged frame today |
| 11 | minor | `party stat` cannot show loss and RSSI per friend |
| 12 | minor | The interface is not enough for `PartyRound` |
| 13 | minor | Twelve smaller planted mistakes that no test noticed |
| 14 | nit | One forged goodbye hides a live host until it goes home. Open: accepted under "Threats", but not that it lasts |
| 15 | nit | A replayed frame of an earlier visit can end a silent friend's seat. Open |
| 16 | nit | One wrong bit froze a friend's waves and glow too |
| 17 | nit | `join(index)` can hit another leaf when the list was sorted anew. Open: the scene builds the page and reads the keys in one loop |
| 18 | nit | Nothing said that a nonce must not be 0 |
| 19 | nit | `setLeaf()` and `open()` say nothing when they are ignored. Open |
| 20, 21 | nit | Two wrong comments |
| 22 | nit | `present()` existed three times |
| 23 | nit | A check that is made twice. Open, harmless |
| 24 | nit | A race test returns early in some runs. Open: enough runs do reach the race |
| 25 | nit | Leftovers in the tests |

**Older bugs found on the way:** a failed lookup of a time server was never noticed (fixed); a LEFT hold ate the next
LEFT press (fixed); a pet called home could bring the wool tuft or the fossil track (fixed); `contract_weekend_only`
rests on a single seed (open).

**Not explained:** the radio sometimes loses many frames for a while: 64 and 70 % in the first run, 21 and 26 % in one
direction in two later ones, close to nothing otherwise. Four causes in the own code were tested and ruled out.

**T4 and T6, 49 findings, all confirmed by a second reviewer.** SC and W: the Friends scene (735a495), SL: the supper
(1ad1ceb). Severity as the second reviewer sees it.

**Scene logic**
| | Severity | Finding | State |
|---|---|---|---|
| SC-1 | important | The 3 minutes that a host waits for its first guest are counted from opening Friends (or from the last leaf heard), not from Set leaf | fixed |
| SC-2 | important | The key guard compares only the labels, so 'Join' can change which leaf it means under the thumb | fixed |
| SC-3 | minor | In PartyState::Rejoining after the host dropped my seat, mySeat() is kNoSeat, so atLeaf() is false while PartyLobby::page() still returns the table page | fixed |
| SC-4 | minor | A wave or glow plays on any change of its counter, also backwards | fixed |
| SC-5 | minor | A MIDDLE press that begins inside the 400 ms after a label change still counts if it is released after them | fixed |
| SC-6 | minor | The reset 'if (leaves.size() == 0) own_ = false' never runs from the page, because lookingPage() returns nobodyPage() before it calls chosen() | fixed |
| SC-7 | minor | The first choice, which the player never made, sticks to whatever was heard first | fixed |
| SC-8 | minor | The leaf shows the need icon but never calls Pet::markShown() | fixed |
| SC-9 | minor | The message about a failed knock covers whatever page comes next for its whole 2 s | fixed |
| SC-10 | nit | All waiting frames are taken in a loop without a limit | fixed |
| SC-18 | minor | Several rules can be removed without a failing test | fixed |
| SC-11 | nit | The list of leaves of the last visit is still there when Friends is opened again | fixed |
| SC-12 | nit | The 60 s for 'nothing heard' also run while the radio is busy or has failed, and end with 'a calm river today' although the board never listened | fixed |
| SC-13 | nit | openFriends() does not reset ui.page, and `drawn` is set by any frame | fixed |
| SC-14 | nit | atLeaf() and the table page are also true during Parting | fixed |
| SC-15 | nit | keepCompany(true) is first called in the next partyStep(), but stepSimulation() runs in the same update() right after the key press | fixed |
| SC-16 | nit | Waking the pet for Friends does not mark the save as due | fixed |
| SC-17 | nit | A refused Dewstone gets no words, although ui_internal.h says of openFriends() 'refused: it says why on Home': react() has no case for Reaction::Refused | fixed |
| SC-19 | nit | While looking for a leaf the own pet is drawn from ui.card, which is refreshed only in stepSession(), that is only while the radio is Ready | fixed |

**Wiring**
| | Severity | Finding | State |
|---|---|---|---|
| W-1 | nit | stepSimulation() looks for a waiting souvenir before it calls showGrownUp() | fixed |
| W-2 | minor | The need icon is drawn at the leaf, but drawFriends() never calls Pet::markShown() | the same as SC-8 |
| W-3 | nit | A growth that is held back lives only in RAM (AppContext::grewUp), while the new stage is saved at once by markDirty(true) | accepted, to be said in the spec |
| W-4 | nit | showGrownUp() does not check whether the pet has gone dormant since it grew | fixed |
| W-5 | nit | A growth released on the way home overwrites the goodbye toast in the same update, so 'bye for now!', 'the leaf drifts on' or 'a calm river today' is never seen | fixed |
| W-6 | nit | openFriends() resets everything of the visit except ui.page | the same as SC-13 |
| W-7 | nit | keepCompany(true) is set only by the next loop's partyStep(). openFriends() runs from drainEvents(), and stepSimulation() follows in the same update, so one minute tick can still send the pet to bed after Friends has opened. keepCompany() does not end a Bedtime that has begun | the same as SC-15 |
| W-8 | nit | The owed or daily sync is held off for only one second after the party's last request, not while the Friends screen is open | fixed |
| W-9 | nit | 'Yes' to 'Wake it up?' on the way to Friends wakes the pet without markDirty() | the same as SC-16 |
| W-10 | nit | A Dewstone is refused without a word, although ui_internal.h says 'refused: it says why on Home': react() has no text for Reaction::Refused | the same as SC-17 |
| W-11 | nit | `set stage` still calls startAnim(Anim::Evolve) while Friends is open | fixed |
| W-12 | nit | kNames[] and kSeat[] are indexed with int(PartyState) and int(SeatState) without a static_assert or a range check. clean_code.md point 3 asks for a static_assert on such parallel tables | fixed |
| W-13 | nit | The commit edits this hand-over file but leaves it saying that the scene and the console are not written (lines 7-8), and that scene_party.cpp, the menu, the keys and partyStep() are missing (T6 row, line 37) | fixed here |
| W-14 | nit | The commit also changes the ping report of peer_test (first and last frame heard) | left: only the history |

**Supper**
| | Severity | Finding | State |
|---|---|---|---|
| SL-1 | minor | A sick pet that sits down during or after Serve, on a seat whose last pet was already served, gets real tea although nobody served it and it only watches. noteServes() has no eats(i) check for the tea | fixed |
| SL-2 | minor | Supper numbers repeat at the same table after a Join that comes to nothing. keepTable() calls noteNumbers(table, 0, 0), but newest_ holds only one table and was overwritten by the leaf I knocked at | fixed in d5c3572 |
| SL-3 | minor | One forged or broken frame can stop every pet at a table from eating, for about 127 suppers. noteNumbers() accepts any number up to 127 ahead, from any TABLE that names my table id (even a stranger's) and from any guest's live.supper | fixed |
| SL-4 | nit | A table in phase Supper with supper number 0 is accepted, though 0 means 'none yet'. newer(0, 0) is true, so joinSupper() runs in every step and wipes what I brought, and the time shared so far. eats() is also true for every pet whose live.supper is 0, late arrivals included | fixed |
| SL-5 | nit | noted_[server] is set to 0 whenever that server is not at the table for a moment | fixed |
| SL-6 | nit | After a standstill of the host's loop the course can end at once, although guests are still choosing | accepted, to be said in the spec |
| SL-7 | minor | The test for 'my own standstill does not count' does not notice when that rule is removed | fixed |
| SL-8 | minor | test_the_same_supper_never_counts_twice ignores the return value of d.settled(21000), and that is the step in which a second settlement would show | fixed |
| SL-9 | minor | More rules can be removed without any supper test failing | fixed |
| SL-10 | minor | test_deaf_over_each_course_boundary does not cover each boundary, although its comment and the commit message say so | fixed |
| SL-11 | minor | Five new test functions need more stack than the 8 KB loop task has, because each holds three Dinner objects | open: tests only, they run on the PC |
| SL-12 | nit | A friend whose list of games is open and who goes into the mist and comes back counts as a new press of Play. choosing_ forgets seats that are not Here, so the 60 s start again | fixed |
| SL-13 | nit | The card of a missed supper can come up at another leaf. cardMissed_ is not bound to the table where the supper was | fixed |
| SL-14 | nit | Boards can show different dishes on the same plate | accepted, to be said in the spec |
| SL-15 | nit | A new host takes over the old host's time limit without a bound of its own | fixed |
| SL-16 | nit | When the stamp cannot be stored, the card says 'what a lovely evening' | accepted, to be said in the spec |
