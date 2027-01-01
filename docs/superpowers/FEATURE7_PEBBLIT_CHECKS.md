# Friends on the Pebblit: checks that wait for the board

Everything here needs the Pebblit itself (LilyGO TTGO TS: display, buttons, motion sensor, its own radio). The rest was
tried on bare ESP32-S3 boards and is not repeated. When the Pebblit is connected again, tell Claude: **"Do the Pebblit checks
from docs/superpowers/FEATURE7_PEBBLIT_CHECKS.md"**. Write the result behind each line.

**Done on 2026-12-31 and 2027-01-01, but for the walk (13), and naming, hatch and graduation (10).** The details are in
[PEBBLIT_TEST_RUN.md](PEBBLIT_TEST_RUN.md).

## Before the start
1. **Back up first, always.** The pet lives in the flash of the board, and these checks change it: check 10 even sends it
   away. A copy from 2026-12-23 is in `backups/` on the first computer (not on GitHub, it holds the WiFi passwords), but the
   pet has lived on since. From the main folder, about 2 minutes:
   ```powershell
   New-Item -ItemType Directory -Force backups | Out-Null
   ```
   ```powershell
   & "$env:USERPROFILE\.platformio\packages\tool-esptool\esptool.exe" --port COM4 --baud 460800 read-flash 0 0x400000 backups\pebblit_before_friends.bin
   ```
2. Flash `main`. The pet, the settings and the networks stay:
   ```powershell
   & "$env:USERPROFILE\.platformio\penv\Scripts\pio.exe" run -d firmware -e ttgo -t upload --upload-port COM4
   ```
3. `stat` in the console (115200): it is the same pet, with its age, form and dew.

## At the end
Give the pet its old state back, then flash `main` again (step 2), because the copy holds the old firmware, too:
```powershell
& "$env:USERPROFILE\.platformio\packages\tool-esptool\esptool.exe" --port COM4 --baud 460800 write-flash 0 backups\pebblit_before_friends.bin
```

## With the Pebblit alone
| No. | Check | Why only here | Result (2026-12-31 and 2027-01-01) |
|---|---|---|---|
| 1 | Rows 62-70 of [smoke_test.md](../smoke_test.md) with `party sim 3` | no visit was ever seen on the panel | passed by console and on the panel; not seen: "your leaf is set", asleep 20 min after a visit |
| 2 | The four seat colours and the glows are easy to tell apart, also from the side; names and the strip are readable | the bench boards have no panel | passed, readable and easy to tell apart |
| 3 | `perf`, and once more after 10 s, at the leaf, at a supper and in a game with `party sim 3`: about 16 fps at the leaf, 25 fps in a game | another chip than on the bench | passed: 16.1 fps at the leaf and at a supper, 24.9-25.0 fps in Pebble Lift |
| 4 | The real buttons: a press right after new labels does nothing, a held MIDDLE asks "leave the leaf?", LEFT held at the leaf waves once | the bench presses keys through the console | passed with real fingers |
| 5 | Drip Catch with friends, by tilting the board | no sensor on the bench | passed: 19 drops by tilting only |
| 6 | `temp` before Friends and after 15 minutes at the leaf (press a key every few minutes: after 5 without one the pet goes home); the back is no more than warm | no sensor on the bench | passed: 38.0 °C before, 45.5 °C after 15 min, at most 46.2 °C; the back is only warm |
| 7 | Settings → Sync time, and open Friends while it runs, once at the start and once some seconds later: "one moment", then the leaf. The clock is right afterwards, or syncs again later | needs a saved network | passed: the sync comes back later; "one moment" not seen |
| 8 | At the leaf `set stage 1`, `set adultdays 1`, then wait up to a minute: it grows there. Go home: "grew into ..." comes after "bye for now!", before anything else | the celebration was not seen on a panel | passed |
| 9 | Phone portal: open it, close it at once while it still looks for networks, five times; then open it once more and add a network | the order at the end of a scan has changed | passed, the network added from the PC; with a phone: open |
| 10 | "Waiting for the real Pebblit" in smoke_test.md: naming, hatch, graduation, auto-rotate (pull request 2) | not seen on the panel | auto-rotate, Home and the held buttons passed; **naming, hatch and graduation: open** |

## With a second board, and more
A friend is any ESP32-S3 with `peer_test/` and the command `friend 1`, or another Pebblit.
| No. | Check | Why only here | Result (2026-12-31 and 2027-01-01) |
|---|---|---|---|
| 11 | Rows 71 and 72 of smoke_test.md | ESP-NOW was never used on the Pebblit's own ESP32 | passed; boards restarted by command, not unplugged |
| 12 | `party stat` on the Pebblit after some minutes with `friend 1`: the signal and the loss. On the bench 0-1 %, with rare bursts of 21-70 % for some seconds | the same | passed: -47 to -50 dBm, 0 % lost (full power) |
| 13 | Walk away with one board, through one wall and through two: mist after 2.5 s without a word, "lost sight of ..." after 8 s, and it finds back | range and walls were never tried | **open**, put off by the player |
| 14 | The Pebblit and three other boards at one leaf: a supper and one game | four real boards were never together | passed: 0 % lost, game with 25.0 fps |
| 15 | An hour at the leaf with a friend, a press every few minutes: no restart (no boot lines in the console), and `heap` stays the same | the long run was on other chips | passed: 66 min, no restart, heap unchanged |

If a board restarts during a visit, copy the lines from the console before anything else, and compare them with "Boards" in
[FEATURE7_PROGRESS.md](FEATURE7_PROGRESS.md).
