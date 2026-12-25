# Friends on the Pebblit: checks that wait for the board

Everything here needs the Pebblit itself (LilyGO TTGO TS: display, buttons, motion sensor, its own radio). The rest was
tried on bare ESP32-S3 boards and is not repeated. When the Pebblit is connected again, tell Claude: **"Do the Pebblit checks
from docs/superpowers/FEATURE7_PEBBLIT_CHECKS.md"**. Write the result behind each line.

## Before the start
1. The pet lives in the flash of the board. A copy from 2026-12-23 is in `backups/` on the first computer (not on GitHub, it
   holds the WiFi passwords). For a newer one, about 2 minutes:
   ```powershell
   & "$env:USERPROFILE\.platformio\packages\tool-esptool\esptool.exe" --port COM4 --baud 460800 read-flash 0 0x400000 backups\pebblit_before_friends.bin
   ```
2. Flash `main`. The pet, the settings and the networks stay:
   ```powershell
   & "$env:USERPROFILE\.platformio\penv\Scripts\pio.exe" run -d firmware -e ttgo -t upload --upload-port COM4
   ```
3. `stat` in the console (115200): it is the same pet, with its age, form and dew.

## With the Pebblit alone
| No. | Check | Why only here |
|---|---|---|
| 1 | Rows 62-70 of [smoke_test.md](../smoke_test.md) with `party sim 3` | no visit was ever seen on the panel |
| 2 | The four seat colours and the glows are easy to tell apart, also from the side; names and the strip are readable | the bench boards have no panel |
| 3 | `perf` at the leaf, at a supper and in a game with `party sim 3`: about 16 fps at the leaf, 25 fps in a game | another chip than on the bench |
| 4 | The real buttons: a press right after new labels does nothing, a held MIDDLE asks "leave the leaf?", LEFT held at the leaf waves once | the bench presses keys through the console |
| 5 | A game with tilt (Drip Catch, River Crossing) with friends | no sensor on the bench |
| 6 | `temp` before Friends and after 15 minutes at the leaf; the back is no more than warm | no sensor on the bench |
| 7 | Settings → sync now, and open Friends while it runs, once at the start and once some seconds later: "one moment", then the leaf. The clock is right afterwards, or syncs again later | needs a saved network |
| 8 | `set stage 1`, wait until it grows at the leaf (`warp`), go Home: the celebration comes there, after "bye for now!" | only the growth itself was seen |
| 9 | Phone portal: open it, close it at once while it still looks for networks, five times; then open it once more and add a network | the order at the end of a scan has changed |
| 10 | "Waiting for the real Pebblit" in smoke_test.md: naming, hatch, graduation, auto-rotate (pull request 2) | not seen on the panel |

## With a second board, and more
A friend is any ESP32-S3 with `peer_test/` and the command `friend 1`, or another Pebblit.
| No. | Check | Why only here |
|---|---|---|
| 11 | Rows 71 and 72 of smoke_test.md | ESP-NOW was never used on the Pebblit's own ESP32 |
| 12 | `ping 60` on the other board beside the open Pebblit: the loss. On the bench it was 0-1 % | the same |
| 13 | Walk away with one board, through one wall and through two: mist first, "lost sight of ..." after about 12 s, and it finds back | range and walls were never tried |
| 14 | The Pebblit and three other boards at one leaf: a supper and one game | four real boards were never together |
| 15 | An hour at the leaf with a friend: no restart (`stat` shows the uptime), `heap` stays the same | the long run was on other chips |

If a board restarts during a visit, copy the lines from the console before anything else, and compare them with "Boards" in
[FEATURE7_PROGRESS.md](FEATURE7_PROGRESS.md).
