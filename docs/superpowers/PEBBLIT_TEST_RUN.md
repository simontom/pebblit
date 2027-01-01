# One session with the Pebblit: all open checks in one order

This puts everything that waits for the real board into one run with one backup and one restore. What to do and what to
expect stays in the sources, this file only orders them:
**F** = [FEATURE7_PEBBLIT_CHECKS.md](FEATURE7_PEBBLIT_CHECKS.md), **S** = [smoke_test.md](../smoke_test.md).
Write the result in the last column; when a check passes, note it in its source, too.

Start it with: **"The Pebblit is connected, go through docs/superpowers/PEBBLIT_TEST_RUN.md"**.
Claude types the commands and reads the console; you press, tilt, look at the panel and hold the phone.

## You need
- The Pebblit on USB (CP210x, COM4), its Motion setup done; a phone; a saved WiFi network in range.
- For part C the three ESP32-S3 boards on USB, and a power bank to walk with.
- A time between 07:00 and 19:00: in the quiet hours the pet goes to bed between the checks.

| Port on 2026-12-25 | Board | Program | Role |
|---|---|---|---|
| COM6 | ..B8:7C | `peer_test/` | first friend: `friend 1` |
| COM5 | ..1B:34 | `peer_test/` | second friend: `friend 2`. It has restarted by itself before: not for the long run |
| COM3 | ..1C:4C | `headless/` | third friend, and the one that measures the signal |

**Prepared on 2026-12-25 (bench boards: f230c8e; the Pebblit: 89e3af1 since 2026-12-31):** the gate is green and all three programs build. The three boards were flashed with
it and rehearsed one visit: a supper of three, a friend in the mist for 5 s and back, the host going home; 0 % lost, -48 dBm on one
desk. **Since 2027-01-01 all four boards run 695be0f** (the party radio at 11 dBm); the pet as it was
just before is in `backups/pebblit_before_11dbm_2027-01-01.bin`. If `main` has changed since, flash them again, and always send `friend 1` / `friend 2` anew after a restart.

For the walk (C3), from the main folder. COM3 sets the leaf, join it with the Pebblit, then walk. One line of signal and loss every
5 s for 4 minutes; `btn l` keeps the leaf open. Run it again for the second wall:
```powershell
$walk = 0..47 | ForEach-Object { "$(10 + 5 * $_):COM3=party stat" }
```
```powershell
& "$env:USERPROFILE\.platformio\penv\Scripts\python.exe" peer_test\table.py 255 "$env:TEMP\walk.txt" "0:COM3=party open" "2:COM3=party set" "120:COM3=btn l" @walk
```

## A. Start
| Step | Do | Result |
|---|---|---|
| A1 | F "Before the start" 1: back up the whole flash. The file must have 4194304 bytes | done 2026-12-31: `backups/pebblit_before_friends.bin`, 4194304 bytes |
| A2 | `stat` on the old firmware, keep the lines | done: `backups/pebblit_before_friends_stat.txt` |
| A3 | F "Before the start" 2: flash `main` | done: 89e3af1 |
| A4 | `stat` again: the same name, age, form and dew | done: the same pet, all values equal |

## B. The Pebblit alone, its pet stays as it is
| Step | Check | Source | Result |
|---|---|---|---|
| B1 | `temp`, before anything has used the radio | F6, first half | 2026-12-31: 38.0 °C, three readings in 20 s |
| B2 | `perf` on Home: about 8 fps, 34 % busy | S "On the panel" | 8.0 fps, no late frame, 39.7 % busy awake, 40.5-42.3 % asleep (34 % in hw_findings; the cause is there, "Measured again on 2027-01-01"). Readable on the panel: yes, 2027-01-01 |
| B3 | LEFT long, then short; waking with RIGHT held | S 27, 31 ("Fingers") | passed 2027-01-01 with the real buttons, at Home |
| B4 | Auto-rotate with a button held | S "Auto-rotate" | passed 2027-01-01: flips both ways, with LEFT held only after the release |
| B5 | Rows 62-70 with `party sim 3`; the colours and buttons at the same time | F1, F2, F4 | console part passed, 62-70: +8 joy, +2 bond, +3 dew once a day; tea for the own sick pet, cured after `warp 40` in bed; lists of 6 and 7 games; an invitation without an answer = Watch; a game left early pays nothing; "+8 joy, bye for now!". Row 63 named a wrong value, corrected: the brush icon comes below 25. Not seen: "your leaf is set" (in the quiet hours "staying up for friends" is there instead), asleep 20 min after the visit. Seen on the panel 2027-01-01 at the leaf and in the games: names and labels readable, the colours easy to tell apart, also from the side (F2). Real buttons passed: LEFT held waves once, MIDDLE held asks "leave the leaf?", a press right after new labels does nothing, Echo Glow (F4) |
| B6 | `perf` at the leaf, at a supper, in a game | F3 | leaf 16.1 fps, 83 % busy; supper 16.1 fps, 83 %; Pebble Lift with real friends 24.9-25.0 fps, 88 % |
| B7 | Drip Catch with friends, by tilting | F5 | 2027-01-01: 19 drops caught by tilting only, no button; 101 of 40 points at the table. Direction and speed felt fine to the player. The other six games ran to the end, too, played through the console |
| B8 | `party sim off`; sync time and open Friends, early and late | F7 | passed: the leaf opens 0.4 s and 3 s after the start of a sync, which comes back 4.7 s after leaving. "one moment" not seen |
| B9 | Portal opened and closed five times, then a network added | F9 | passed: closed five times after 0.4-1.4 s, heap 216168 before, 216100 after; portal_client.py 40 of 40, with a network added and forgotten, again 40 of 40 on 2027-01-01. Adding a network with a phone: not done |
| B10 | The portal QR from about 30 and 45 degrees | S 50 | 2027-01-01: NOT recognised from the side by the phone; the player finds that acceptable |
| B11 | Direct mode: the sign-in sheet of the phone | S 48 | 2027-01-01, by console: Direct opens, both QR codes decode without an error, it closes. Joining with a phone and the sign-in sheet: open |

## C. With the bench boards
| Step | Check | Source | Result |
|---|---|---|---|
| C1 | One friend (COM6): rows 71 and 72, `party stat` | F11, F12 | passed on one desk: -47 to -50 dBm, 0 % lost, 0 dropped of 1126; ten saves during a supper, nobody in the mist; a guest keeps the leaf 0.13 s after the host went home. Restarted instead of unplugged: a guest is in the mist after 2.4 s, gone after 7.9 s, and back after `friend 1`; the host is replaced after 7.8 s, and the Pebblit keeps its seat |
| C2 | `temp` after 15 minutes at the leaf, a press every few minutes | F6, second half | 45.5 °C after 15 min, 46.2 °C at the most in an hour (38.0 °C before the radio was used). The back is only warm: felt 2027-01-01 at 45.5 °C inside, 4 min into a visit with FERN |
| C3 | Walk. **Carry the Pebblit on the power bank**; COM3 stays at the PC and logs `party stat`. A `peer_test` board forgets `friend 1` when it is unplugged, and prints no dBm | F13 | put off by the player on 2027-01-01 |
| C4 | All four boards: a supper and one game | F14 | passed: game with 25.0 fps, a whole supper of four, 0 % lost in both. That was at full power; at 11 dBm a supper of four again with 0 % lost, no game with the Pebblit |
| C5 | An hour at the leaf with COM6 | F15 | passed: no restart, heap 183292 from minute 3 to the end and 216072 after it, 0 % lost in all 22 samples; 5 min after the last press the pet went home by itself |

## D. The pet is changed or sent away
| Step | Check | Source | Result |
|---|---|---|---|
| D1 | Growing up at the leaf | F8 | passed: grew within 20 s at the leaf, at Home "bye for now!", then "grew into Pebblit!" |
| D2 | Graduation with real fingers; shake and face down during the farewell | S 21 | NOT confirmed 2027-01-01: the player reported it fine, but just before the restore `stat` still showed the Elder Kamenac, 3 min after the question was raised. To repeat |
| D3 | The new Dewstone: hold Wait, messages readable | S 27, "On the panel" | NOT confirmed 2027-01-01: the player reported it fine, but just before the restore `stat` still showed the Elder Kamenac, 3 min after the question was raised. To repeat |
| D4 | Naming with the phone, a bad name first | S 3, "Phone naming" | NOT confirmed 2027-01-01: the player reported it fine, but just before the restore `stat` still showed the Elder Kamenac, 3 min after the question was raised. To repeat |

## E. End
| Step | Do | Result |
|---|---|---|
| E1 | F "At the end": write the copy of A1 back, then flash `main` again | done 2027-01-01, both verified by esptool |
| E2 | `stat`: the pet of A2 is back | done: the same pet; dew 127 instead of 125, the clock runs on 20 h after the backup |
| E3 | Figures into docs/hw_findings.md, results into F and S | done 2027-01-01 |

## Open, but not for this session
- Battery and sleep current (PLAN.md section 8, checks 12-15 and 19): blocked by the backlight that is always on.
- Originality: a friend who has not seen the design looks at the silhouettes, then Google Lens and TinEye
  ([originality.md](../originality.md)). Needs no board, but a person.
- How long the lookup of a dead time server blocks: needs a network with a broken DNS.
- The bench boards' first visit after a restart keeps about 18 KB of heap for good; for F15 compare `heap` from the second visit on.
