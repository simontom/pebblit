# Feature 7, friend visits: where the work stands

For whoever goes on with this on another computer. The rules are in [the spec](FEATURE7_FRIEND_VISITS_SPEC.md), the
tasks T1-T10 in [the plan](plans/2026-12-23-friend-visits.md). This file says what is done, what is not, and what was
found on the way. Last update: 2026-12-24, 07:30.

**You cannot play a party yet.** The parts below exist and are tested, but the supper, the scene and the console are
not written.

## Go on from here
1. `git clone`, then `powershell -ExecutionPolicy Bypass -File setup.ps1` (checks), with `-Install` (installs).
2. `git switch feature/friend-visits-b`: the most complete branch until T2 is committed. See the table of branches.
3. `powershell -ExecutionPolicy Bypass -File firmware/tools/gate.ps1` must end with `GATE GREEN`.
4. Tell Claude: "Continue Feature 7 from docs/superpowers/FEATURE7_PROGRESS.md".

Not on GitHub: `backups/` with the full copy of the Pebblit's flash of 2026-12-23. It is ignored on purpose, because it
holds the saved WiFi passwords and this repository is public. Copy it by hand before you flash the Pebblit elsewhere.

## Branches
| Branch | Holds |
|---|---|
| `feature/friend-visits` | the target: T1, the lists and the simulated radio of T2 |
| `feature/friend-visits-b` | T1, T3, T5, the party texts, old bugs fixed, docs. To be merged into the target |
| `feature/friend-visits-radio` | T5 alone, merged into `-b` |
| `feature/friend-visits-view` | T6, drawing only: layout, table, supper, card |
| `feature/friend-visits-bot` | T8, first half: the virtual friend that really plays, one seed = one round |
| `wip/...` | snapshots of files that were not committed yet: **not reviewed, may not build**. Useful only if the branch of the same name does not hold that work yet |

## Tasks
| Task | State |
|---|---|
| T1 wire format, frame ring, `elapsed()` | done, reviewed, fixed |
| T2 session: seats, handover, stalls, news | code and tests written, being checked. Still to do: an independent review |
| T3 pet rules, `contract_supper` | done, reviewed twice, fixed |
| T4 supper, texts, `PartyFriend` | texts done. The supper and the scripted friend are not started: they need T2 |
| T5 radio, sync that gives way, `pals` stamp, `peer_test/` | done, measured between two ESP32-S3 boards; the review is running. Missing: the scripted friend in `peer_test`, which needs T4 |
| T6 dinner on the screen | the LEFT bug is fixed, the drawing is being built. Missing: `scene_party.cpp`, menu, keys, `partyStep()` |
| T7 console, virtual friends, manual, checks on the board | world bible and originality text done, the rest not started |
| T8 rounds of the shared games | the bot is being built; `PartyRound` not started |
| T9 games on the screen | not started |
| T10 docs, "As built" | not started |
| Last review of the whole branch | not started |

Order from here: T2 commit and review; merge `-b`; T4; merge `-view`, then T6; T7; merge `-bot`, then T8; T9; T10.

Things the next tasks must not forget:
- T6 calls `keepCompany(a party is open)` every loop, not in pairs, so the flag cannot be left on. `partyStep()` runs in
  `netStep()` after the portal guard.
- `startParty()` returns false only when the radio is taken. A start that fails returns true, and then the link is
  `Failed`.
- After T4, `peer_test` gets a `PartyFriend` and the `party` commands, and the three-board check becomes possible.

## Boards
- The Pebblit still runs its old firmware. The owner agreed to flash the new one after the backup, which is made.
- Two ESP32-S3 Super Minis were used for the radio tests. They carry a throwaway sketch: flash `peer_test` again.
- `python peer_test/bench.py` sends a command to several boards at the same moment.
- Measured, in `docs/hw_findings.md`: start and stop times, heap, loss per channel between the two S3 boards.
- **Never tested:** ESP-NOW on the Pebblit's own ESP32, range, walls, three boards, frame time, heat, a real time sync
  that is cancelled.

## Review findings
Every finding is listed, nits included. The owner decides about the open ones.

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
| minor | A cancelled scan was freed while the core could still use it | fixed. `net_portal.cpp:176` has the same older order: open |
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

**T2 session, 25 findings.** 1 to 13, 16, 18, 20 to 22 and 25 are being fixed; see the commits of `feature/friend-visits`.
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
