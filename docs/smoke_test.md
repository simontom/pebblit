# Pebblit smoke test (play on the device, ~20 min)

Serial console at 115200 baud (`pio device monitor` in `firmware/`): `help` lists the commands.
Useful: `stat`, `set full 10`, `set clean 15`, `set joy 10`, `set dormant 1`, `warp 120`, `time <epoch>`, `save`, `reset`.

## Buttons
- **Home:** LEFT short = peek at the needs (4 s, click again to hide), LEFT hold = nuzzle, MIDDLE = act on the bubble (or "Hi!" when nothing is needed),
  RIGHT = menu, RIGHT hold = put the screen to sleep immediately.
- **Menu (carousel):** LEFT/RIGHT browse, MIDDLE open, MIDDLE long = back.
- Any press while the screen is off only wakes it. The screen sleeps after 30 s.

## Checklist
| # | Do | Expect |
|---|---|---|
| 1 | Power on (brand-new board only) | Clock screen pre-filled with 5 fields (hour, minute, day, month, year); MIDDLE x5 accepts. MIDDLE long = skip ("~" clock). |
| 2 | First boot only | Dewstone in the shallows; any press = nudge + ripple; seam brightens over ~4 min; it rises, opens its eyes; name picker. |
| 3 | Name picker | LEFT/RIGHT letters, MIDDLE adds, MIDDLE long deletes, `[done]` finishes. |
| 4 | Menu > Pantry > cracker | Eat animation, crumbs. Feed again when nearly full -> refuses, "too full". |
| 5 | `set clean 30` | Burrs appear in the fluff; bubble shows the brush; MIDDLE opens Brush; alternate L/R sweeps; burrs go. |
| 6 | `set full 10` then `set joy 10` | Bubble shows hungry first (priority), "+" dot; LED pulses softly while the screen is off. |
| 7 | Menu > Play | Three Leaves: watch the glinting pebble, follow the swaps, pick L/M/R. 3 rounds. |
| 8 | `set sick 1` | Shivers, tinted, seam flickers. Menu > Mend (tea), then Menu > Bed and `warp 40` -> cured. |
| 9 | `set dormant 1` | Leaf blanket, z's, "sleeping deeply". Three gentle presses (L nuzzle / M tea / R brush) -> wakes. |
| 10 | Menu > Bed | Rock-to-sleep scene: rock the board or tap RIGHT ("Rock") to fill drowsiness, or MIDDLE ("Tuck") immediately. Moss bed, z's; while asleep only MIDDLE ("Wake") or LEFT hold asks "Wake it up?" (RIGHT opens quiet menu). |
| 11 | Settings | Quiet from/until hours, Pause (II in the status strip), Clock. |
| 12 | Settings > Motion setup | Follow the 4 prompts (flat, left, right, face down), MIDDLE each time. "motion learned!" |
| 13 | Tilt the board left/right | Pebblit rolls toward the low side and back when level. |
| 14 | Shake the board | Dizzy stars, "whoa... dizzy" (small Joy cost, never below 30). |
| 15 | Lay it face down 4 s | Tucked into the moss bed, screen goes to sleep. |
| 16 | Menu > Play | Picker lists all 6 games: Three Leaves, Echo Glow (from child stage), Pebble Lift, River Dance, Drip Catch, Stone Skip. |
| 17 | Unplug, replug | Same pet resumes straight back with `~` approximate clock (no clock screen; see item 29); no time passed while unplugged. |

## Added 2026-12-12 (v0.9+)
18. **WiFi:** Settings → WiFi setup; join "Pebblit-setup" with the shown password; the page opens; save your network. Toast "time synced"; Settings → Sync time shows "0m ago". Power-cycle: the clock screen closes by itself.
19. **Animations:** feed a cracker (arc, chomp, chew, crumbs, hop), rain drop (splash), brush (leaf sweep), tea (cup + warm glow), bed (yawn, moss, big z). Hold L: warm glows rise.
20. **Personality:** Status page 3 shows trait bars; within 8 s of idle you see the trait moment; feeding the favourite shows "its favourite!".
21. **Elder:** console `set stage 5` → Elder art; `set adultdays 5` style test: Send-off asks to "graduate".
22. **Wandering:** console `set wander 1` → note on the stone, bubble "gone exploring"; nuzzle + brush + tea → "home! it brought a ..."; Journal shows the souvenir.
23. **Screen off:** R hold → screen black (dark grey glow), never white.
24. **Exercise:** R → Play → Pebble Lift: M when the white marker is in the green zone (3 lifts, sparkles on success). River Dance: press L/M/R as each note reaches the ring; the pet bounces and turns on the beat. Afterwards Health is a bit higher, Fullness/Clean a bit lower.
25. **States:** console `set clean 50/30/15` → 1/2/3 mud spots, at 15 dust + smell; `set sick 1` → pale + drip; hungry → rumble; after a workout → sweat beads.
26. **Reset:** Settings → Reset pet → warning; short press = "nothing was erased"; hold OK = new Dewstone.
27. **Hatch:** a fresh Dewstone waits; Nudge/Listen/Wait start a 4:00 countdown; hold Wait = Settings. Look and Status show the date; Life shows age + hatch date.
28. **Quiet menu:** while it sleeps, R shows only Status and Settings (toast "shh - quiet menu"), no wake question; M (Wake) still asks.
29. **No clock question:** reset or replug the board → straight back to the pet, time shown with "~", at most a minute behind (plus the unplugged time).
30. **Easier games:** Lift swings slowly with a wide green zone; Dance has 12 slow notes; presses count on button-down.
31. **Buttons:** L click = Look (meters, 4 s / Hide), L hold = Nuzzle (warm glows); R hold = screen black at once. Top strip shows dd.mm.; Settings → Clock has day/month/year.
