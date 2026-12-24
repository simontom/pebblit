# Pebblit

<p align="center">
  <img src="docs/shots/cover_hero.png" alt="Pebblit smiling in its riverbank nook" width="420">
</p>

**Pebblit** is an original virtual desk pet — a small, fluffy, living river stone — built in C++17 for the **LilyGO TTGO TS v1.4** (ESP32) using PlatformIO. It hatches from a Dewstone, develops a personality shaped by your care, and eventually graduates downriver to leave a new Dewstone behind. **Pebblit never dies.**

<p align="center">
  <img src="docs/shots/09_lift.png" alt="Pebble Lift mini-game" width="220">
  <img src="docs/shots/12_dance.png" alt="River Dance mini-game" width="220">
  <img src="docs/shots/17_elder.png" alt="Elder Pebblit" width="220">
</p>

## Highlights

- **Kindness-first care:** No permadeath and no noise — quiet hours at night, a gentle LED pulse for needs, and a peaceful deep sleep you can always wake it from.
- **Growth & personality:** Six life stages (including the *Shingle* teen), six adult forms (*Brightstone*, *Skimmer*, *Driftle*, *Glint*, *Puddingstone*, *Cobble*), each with a small gift, a Forms collection across generations, six calendar moments through the year, five personality traits, and graduation downriver that passes down a glow motif and trait to the next Dewstone.
- **Seven mini-games:** *Three Leaves*, *Echo Glow*, *Pebble Lift*, *River Dance*, *Drip Catch*, *Stone Skip* and *Lamb Crossing* — plus reading, brushing, feeding, nuzzling, and tilt/shake/face-down/rock-to-sleep/double-tap/toss-and-catch IMU gestures.
- **A living riverbank:** Calendar-driven seasons and changing weather (*Clear*, *Mist*, *Rain*, *Storm*, *Snow*), riverbank visitors (a little sheep, a river dino), unlockable riverbank themes and beds in the Dew shop, collectible souvenirs on a shelf, and a Memories page.
- **Friends:** two to four boards find each other over the air (ESP-NOW, no Wi-Fi network and no account) for a leaf supper, where nobody can fill its own plate, and play all seven games together for one shared goal. New: tried between bare ESP32-S3 boards, not yet between two Pebblits; one board alone can have virtual friends from the serial console.
- **Phone portal:** on demand, Pebblit joins a saved Wi-Fi (up to 5 places) or opens its own, and shows a QR code: scan it and the page opens, paired with a fresh key that never crosses the network (everything after it is encrypted). See the Field Journal, manage saved networks, and back up / restore the pet (restore is confirmed on the device).
- **Original pixel art & clean architecture:** Custom 4bpp sprite engine and 5×7 bitmap font, with pure C++17 game core and mini-game libraries covered by host-side native unit tests.

## Hardware

Built for the **LilyGO TTGO TS v1.4**:
- ESP32-D0WDQ6 (4 MB flash)
- 1.8" ST7735 160×128 TFT display
- 3 tactile buttons (Left / Middle / Right) + status LED
- MPU9250 accelerometer (for tilt, shake, face-down bed, rock-to-sleep, pat-pat and toss-and-catch gestures)
- Wi-Fi (optional: NTP clock sync, the phone portal, and ESP-NOW for visits between boards)

## Quick Start

New Windows machine: check the tools, then add `-Install` to install the missing ones (or ask Claude Code to "check and install missing everything for this repository"):

```powershell
powershell -ExecutionPolicy Bypass -File setup.ps1
```

Requires [PlatformIO](https://platformio.org/). From the `firmware/` directory:

```sh
pio run -e ttgo                 # build firmware
pio run -e ttgo -t upload       # flash to the board
pio test -e native              # run pure C++ unit tests on your PC
```

## Documentation

- [MANUAL.md](MANUAL.md) ([PDF](Pebblit_Manual.pdf)) — Player's manual (controls, care, games, and life stages)
- [HANDOFF.md](HANDOFF.md) — Architecture map, hardware notes, and serial console commands
- [PLAN.md](PLAN.md) — Design vision, rules, and milestones

## License

Licensed under the [PolyForm Noncommercial License 1.0.0](LICENSE).
