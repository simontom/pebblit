# Feature 7, friend visits: where the work stands

For whoever goes on with this on another computer. The rules are in [the spec](FEATURE7_FRIEND_VISITS_SPEC.md), the
tasks T1-T10 in [the plan](plans/2026-12-23-friend-visits.md). This file says what is done, what is not, and what was
found on the way. Last update: 2026-12-24, 17:45.

**The supper works, the games together do not yet.** On `feature/friend-visits-b` friends find each other, sit down,
eat the leaf supper and are paid. The complete firmware played it with two other boards over ESP-NOW, on a board without
a display. The Pebblit itself runs an older state: the menu item and the table, without the supper.

## Go on from here
1. `git clone`, then `powershell -ExecutionPolicy Bypass -File setup.ps1` (checks), with `-Install` (installs).
2. `git switch feature/friend-visits-b`: the most complete branch. The others below are parts that are being built.
3. `powershell -ExecutionPolicy Bypass -File firmware/tools/gate.ps1` must end with `GATE GREEN`.
4. Tell Claude: "Continue Feature 7 from docs/superpowers/FEATURE7_PROGRESS.md".

**To see it:** flash the Pebblit (`pio run -d firmware -e ttgo -t upload`) and open Menu, Friends. A second board as the
friend: flash `peer_test/` on any ESP32-S3 and send it `friend 1`, or `friend 1 leaf` to let it set the leaf. Without any
Pebblit: `headless/` runs the whole firmware on a bare ESP32-S3, and `headless/party.py` presses the keys and saves the
screens.

Not on GitHub: `backups/` with the full copy of the Pebblit's flash of 2026-12-23. It is ignored on purpose, because it
holds the saved WiFi passwords and this repository is public. Copy it by hand before you flash the Pebblit elsewhere.

## Branches
| Branch | Holds |
|---|---|
| `feature/friend-visits` | the target: T1 and the finished session T2 with the fixes of its review |
| `feature/friend-visits-b` | the integration: T1-T6, bench, headless build, docs. To be merged into the target |
| `feature/friend-visits-fixes` | being built: the findings on the Friends scene (SC, W), then into `-b` |
| `feature/friend-visits-supper` | being built: the findings on the supper (SL), then into `-b` |
| `feature/friend-visits-bot` | T8: `RoundBot`, `PartyRound`. Being built: `RoundShow`, `RoundPlayer`, the pure half of T9 |
| `feature/friend-visits-games` | T9: the solo games split into parts (done), the screen of the games together (next) |
| `feature/friend-visits-sim` | being built: T7, virtual friends for the console |
| `feature/friend-visits-radio`, `-view` | T5 and T6, merged into `-b` |
| `wip/...` | snapshots of files that were not committed yet: **not reviewed, may not build**. Useful only if the branch of the same name does not hold that work yet |

## Tasks
| Task | State |
|---|---|
| T1 wire format, frame ring, `elapsed()` | done, reviewed, fixed |
| T2 session: seats, handover, stalls, news | done, reviewed, fixed. A second review of the fixes is running |
| T3 pet rules, `contract_supper` | done, reviewed twice, fixed |
| T4 supper, texts, `PartyFriend` | done and reviewed, the findings are being fixed |
| T5 radio, sync that gives way, `pals` stamp, `peer_test/` | done, reviewed, fixed, measured between boards |
| T6 dinner on the screen | done and reviewed, the findings are being fixed |
| T7 console, virtual friends, manual, checks on the board | world bible and originality text done, virtual friends being built, manual not started |
| T8 rounds of the shared games | done, the review is running |
| T9 games on the screen | first commit (no change in play) done, the rest is being built |
| T10 docs, "As built" | not started |
| Last review of the whole branch | not started |

Order from here: merge `-fixes`, `-supper`, `-bot`, `-games`, `-sim` into `-b`, each with a green gate; finish T9 and try
it on the boards; T7 manual; T10; the last review; `-b` into the target.

## Boards
- The Pebblit runs 735a495 since 2026-12-24, 08:13. Its start was not watched, and it needs one more flash.
- Three ESP32-S3 Super Minis: one runs `headless/`, two run `peer_test/`. None has a display or a sensor.
- `peer_test/table.py` sends commands to several boards on one clock and logs all of them.
- Measured, in `docs/hw_findings.md`: start and stop times, heap, loss per channel, and a supper of three boards.
- **Never tested:** ESP-NOW on the Pebblit's own ESP32, range, walls, four boards, frame time, heat, the real colours, a
  real time sync that is cancelled.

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

**T4 and T6, 49 findings, all confirmed by a second reviewer.** SC and W: the Friends scene (735a495), SL: the supper
(1ad1ceb). Severity as the second reviewer sees it.

**Scene logic**
| | Severity | Finding | State |
|---|---|---|---|
| SC-1 | important | The 3 minutes that a host waits for its first guest are counted from opening Friends (or from the last leaf heard), not from Set leaf | being fixed |
| SC-2 | important | The key guard compares only the labels, so 'Join' can change which leaf it means under the thumb | being fixed |
| SC-3 | minor | In PartyState::Rejoining after the host dropped my seat, mySeat() is kNoSeat, so atLeaf() is false while PartyLobby::page() still returns the table page | being fixed |
| SC-4 | minor | A wave or glow plays on any change of its counter, also backwards | being fixed |
| SC-5 | minor | A MIDDLE press that begins inside the 400 ms after a label change still counts if it is released after them | being fixed |
| SC-6 | minor | The reset 'if (leaves.size() == 0) own_ = false' never runs from the page, because lookingPage() returns nobodyPage() before it calls chosen() | being fixed |
| SC-7 | minor | The first choice, which the player never made, sticks to whatever was heard first | being fixed |
| SC-8 | minor | The leaf shows the need icon but never calls Pet::markShown() | being fixed |
| SC-9 | minor | The message about a failed knock covers whatever page comes next for its whole 2 s | being fixed |
| SC-10 | nit | All waiting frames are taken in a loop without a limit | being fixed |
| SC-18 | minor | Several rules can be removed without a failing test | being fixed |
| SC-11 | nit | The list of leaves of the last visit is still there when Friends is opened again | being fixed |
| SC-12 | nit | The 60 s for 'nothing heard' also run while the radio is busy or has failed, and end with 'a calm river today' although the board never listened | being fixed |
| SC-13 | nit | openFriends() does not reset ui.page, and `drawn` is set by any frame | being fixed |
| SC-14 | nit | atLeaf() and the table page are also true during Parting | being fixed |
| SC-15 | nit | keepCompany(true) is first called in the next partyStep(), but stepSimulation() runs in the same update() right after the key press | being fixed |
| SC-16 | nit | Waking the pet for Friends does not mark the save as due | being fixed |
| SC-17 | nit | A refused Dewstone gets no words, although ui_internal.h says of openFriends() 'refused: it says why on Home': react() has no case for Reaction::Refused | being fixed |
| SC-19 | nit | While looking for a leaf the own pet is drawn from ui.card, which is refreshed only in stepSession(), that is only while the radio is Ready | being fixed |

**Wiring**
| | Severity | Finding | State |
|---|---|---|---|
| W-1 | nit | stepSimulation() looks for a waiting souvenir before it calls showGrownUp() | being fixed |
| W-2 | minor | The need icon is drawn at the leaf, but drawFriends() never calls Pet::markShown() | the same as SC-8 |
| W-3 | nit | A growth that is held back lives only in RAM (AppContext::grewUp), while the new stage is saved at once by markDirty(true) | accepted, to be said in the spec |
| W-4 | nit | showGrownUp() does not check whether the pet has gone dormant since it grew | being fixed |
| W-5 | nit | A growth released on the way home overwrites the goodbye toast in the same update, so 'bye for now!', 'the leaf drifts on' or 'a calm river today' is never seen | being fixed |
| W-6 | nit | openFriends() resets everything of the visit except ui.page | the same as SC-13 |
| W-7 | nit | keepCompany(true) is set only by the next loop's partyStep(). openFriends() runs from drainEvents(), and stepSimulation() follows in the same update, so one minute tick can still send the pet to bed after Friends has opened. keepCompany() does not end a Bedtime that has begun | the same as SC-15 |
| W-8 | nit | The owed or daily sync is held off for only one second after the party's last request, not while the Friends screen is open | being fixed |
| W-9 | nit | 'Yes' to 'Wake it up?' on the way to Friends wakes the pet without markDirty() | the same as SC-16 |
| W-10 | nit | A Dewstone is refused without a word, although ui_internal.h says 'refused: it says why on Home': react() has no text for Reaction::Refused | the same as SC-17 |
| W-11 | nit | `set stage` still calls startAnim(Anim::Evolve) while Friends is open | being fixed |
| W-12 | nit | kNames[] and kSeat[] are indexed with int(PartyState) and int(SeatState) without a static_assert or a range check. clean_code.md point 3 asks for a static_assert on such parallel tables | being fixed |
| W-13 | nit | The commit edits this hand-over file but leaves it saying that the scene and the console are not written (lines 7-8), and that scene_party.cpp, the menu, the keys and partyStep() are missing (T6 row, line 37) | fixed here |
| W-14 | nit | The commit also changes the ping report of peer_test (first and last frame heard) | left: only the history |

**Supper**
| | Severity | Finding | State |
|---|---|---|---|
| SL-1 | minor | A sick pet that sits down during or after Serve, on a seat whose last pet was already served, gets real tea although nobody served it and it only watches. noteServes() has no eats(i) check for the tea | being fixed |
| SL-2 | minor | Supper numbers repeat at the same table after a Join that comes to nothing. keepTable() calls noteNumbers(table, 0, 0), but newest_ holds only one table and was overwritten by the leaf I knocked at | fixed in d5c3572 |
| SL-3 | minor | One forged or broken frame can stop every pet at a table from eating, for about 127 suppers. noteNumbers() accepts any number up to 127 ahead, from any TABLE that names my table id (even a stranger's) and from any guest's live.supper | being fixed |
| SL-4 | nit | A table in phase Supper with supper number 0 is accepted, though 0 means 'none yet'. newer(0, 0) is true, so joinSupper() runs in every step and wipes what I brought, and the time shared so far. eats() is also true for every pet whose live.supper is 0, late arrivals included | being fixed |
| SL-5 | nit | noted_[server] is set to 0 whenever that server is not at the table for a moment | being fixed |
| SL-6 | nit | After a standstill of the host's loop the course can end at once, although guests are still choosing | accepted, to be said in the spec |
| SL-7 | minor | The test for 'my own standstill does not count' does not notice when that rule is removed | being fixed |
| SL-8 | minor | test_the_same_supper_never_counts_twice ignores the return value of d.settled(21000), and that is the step in which a second settlement would show | being fixed |
| SL-9 | minor | More rules can be removed without any supper test failing | being fixed |
| SL-10 | minor | test_deaf_over_each_course_boundary does not cover each boundary, although its comment and the commit message say so | being fixed |
| SL-11 | minor | Five new test functions need more stack than the 8 KB loop task has, because each holds three Dinner objects | being fixed |
| SL-12 | nit | A friend whose list of games is open and who goes into the mist and comes back counts as a new press of Play. choosing_ forgets seats that are not Here, so the 60 s start again | being fixed |
| SL-13 | nit | The card of a missed supper can come up at another leaf. cardMissed_ is not bound to the table where the supper was | being fixed |
| SL-14 | nit | Boards can show different dishes on the same plate | accepted, to be said in the spec |
| SL-15 | nit | A new host takes over the old host's time limit without a bound of its own | being fixed |
| SL-16 | nit | When the stamp cannot be stored, the card says 'what a lovely evening' | accepted, to be said in the spec |
