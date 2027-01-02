# Pebblit smoke test (play on the device, ~20 min)

Serial console at 115200 baud (`pio device monitor` in `firmware/`): an unknown word (e.g. `help`) prints the usage line; HANDOFF.md §6 lists every command.
Useful: `stat`, `set full 10`, `set clean 15`, `set joy 10`, `set dormant 1`, `warp 120`, `time <epoch>`, `save`, `reset`.

## Buttons
- **Home:** LEFT short = peek at the needs (4 s, click again to hide), LEFT hold = nuzzle, MIDDLE = act on the bubble (or "Hi!" when nothing is needed),
  RIGHT = menu, RIGHT hold = put the screen to sleep immediately.
- **Menu (carousel):** LEFT/RIGHT browse, MIDDLE open, MIDDLE long = back. 10 entries: Pantry, Brush, Play, Read, Bed, Mend,
  Status, Settings, Shop, Friends.
- Any press while the screen is off only wakes it. The screen sleeps after 30 s.

## Waiting for the real Pebblit (written 2026-12-25)
Naming, hatching, graduation and the LEFT button were tested on a bare ESP32-S3 (whole firmware, buttons held down with real
timing, 54 checks): all OK, and the LEFT button again after its rule was merged with the one of Friends. It has no panel, buttons, motion sensor or phone. Still to do on the Pebblit (COM4), with its pet
backed up first (portal → "Download backup", or `save dump`). Delete each line once it passes:
- [ ] **Phone naming:** row 3 with a real phone: `[phone]`, scan both QR codes, type a name, Save → "Name saved.", the portal
  closes by itself after about 2 s and the pet is Home with its name. A bad name (`A1`) is refused.
- [ ] **Fingers:** items 21 and 27 with the real buttons: hold Wait, and a quick press as the graduation question appears.
- [ ] **Shake and face down during the farewell** (item 21): nothing reacts, the screen stays on.
- [ ] **On the panel:** the hatch messages and "hold Wait: settings" are readable.

## Checklist
| # | Do | Expect |
|---|---|---|
| 1 | Power on (brand-new board only) | Clock screen pre-filled with 5 fields (hour, minute, day, month, year); MIDDLE x5 accepts. MIDDLE long = skip ("~" clock). |
| 2 | First boot only | Dewstone in the shallows; any press = nudge + ripple; seam brightens over ~4 min; it rises, opens its eyes; name picker. |
| 3 | Name picker | LEFT/RIGHT letters, MIDDLE adds, MIDDLE long deletes, `[done]` finishes. `[phone]` opens the portal with a name field: Close returns to the picker; saving a name closes the portal and goes Home. Left alone, the screen turns off; a press shows the picker again with the letters so far. Unplugged before naming, it asks again after the restart. Once named, the portal page (from Settings) has no name field. |
| 4 | Menu > Pantry > cracker | Eat animation, crumbs. Feed again when nearly full -> refuses, "too full". |
| 5 | `set clean 20` | Burrs appear in the fluff; bubble shows the brush; MIDDLE opens Brush; alternate L/R sweeps; burrs go. |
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
| 16 | Menu > Play | Picker lists all 7 games: Three Leaves, Echo Glow (from child stage), Pebble Lift, River Dance, Drip Catch, Stone Skip, Lamb Crossing (the list stays above the soft keys). |
| 17 | Unplug, replug | Same pet resumes straight back with `~` approximate clock (no clock screen; see item 29); no time passed while unplugged. |

## Added 2026-12-12 (v0.9+)
18. **WiFi:** (Feature 5: see 40-45) Settings → WiFi & phone → direct mode → pair → WiFi networks → Save network. Toast "time synced"; Settings → Sync time shows "0m ago". Power-cycle: the clock screen closes by itself.
19. **Animations:** feed a cracker (arc, chomp, chew, crumbs, hop), rain drop (splash), brush (leaf sweep), tea (cup + warm glow), bed (yawn, moss, big z). Hold L: warm glows rise.
20. **Personality:** Status page 3 shows trait bars; within 8 s of idle you see the trait moment; feeding the favourite shows "its favourite!".
21. **Elder:** console `set stage 5` → Elder art; `set adultdays 5` (named and awake; more days after a "Not yet") → it asks to graduate. Leave the question until the screen turns off, wake it: it asks again. A button held while the question appears does not answer it. "Not yet", then `warp 1440` three times with care in between: it asks again. Graduate, then in the 7 s while the pet leaves press the buttons, hold RIGHT and shake it: nothing reacts, the button labels are empty, and the new Dewstone appears.
22. **Wandering:** console `set wander 1` → note on the stone, bubble "gone exploring"; nuzzle + brush + tea → "home! it brought a ..."; Journal shows the souvenir.
23. **Screen off:** R hold → screen black (dark grey glow), never white. The same after `set dormant 1` and after `set wander 1`: the bar fills under Brush, the screen goes black, and the hold does not count as a gentle action.
24. **Exercise:** R → Play → Pebble Lift: M when the white marker is in the green zone, as often as you can in 30 s (counter and seconds top right; the weight grows to a pebble at 5 and a river stone at 12; 12+ lifts win; holding M after a lift does not quit; sparkles on each lift). River Dance: press L/M/R as each note reaches the ring; the pet bounces and turns on the beat. Afterwards Health is a bit higher, Fullness/Clean a bit lower.
25. **States:** console `set clean 50/30/15` → 1/2/3 mud spots, at 15 dust + smell; `set sick 1` → pale + drip; hungry → rumble; after a workout → sweat beads.
26. **Reset:** Settings → Reset pet → warning; short press = "nothing was erased"; hold OK = new Dewstone.
27. **Hatch:** a fresh Dewstone waits; hold Wait = Settings (by hand; holding on does not scroll the list). With the screen off, holding RIGHT only wakes it. Let the screen turn off in Settings and wake it: the Dewstone is back. Then restart (the screen-off saved it): it is back again and waits. Nudge/Listen/Wait start a 4:00 countdown. While it runs, leave Settings open, then Settings → Clock: after 30 s the countdown is back each time, the screen stays on and it hatches in time. Listen and Wait show their messages. Look and Status show the date; Life shows age + hatch date.
28. **Quiet menu:** while it sleeps, R shows only Status and Settings (toast "shh - quiet menu"), no wake question; M (Wake) still asks.
29. **No clock question:** straight back to the pet, time shown with "~", within about 10 minutes (plus the unplugged time), and the pet resumes from its last save (at most ~10 min old). Both are a power-on for the chip (serial: `clock: from flash`).
30. **Easier games:** Lift starts slow with a wide green zone; Dance has 12 slow notes; presses count on button-down.
31. **Buttons:** L click = Look (meters, 4 s / Hide), L hold = Nuzzle (warm glows); R hold = screen black at once. Top strip shows dd.mm.; Settings → Clock has day/month/year.

## Added 2026-12-18 (Batch 2)
32. **Teen:** console `set stage 8` → Shingle art and name on Status → Life; a sleeping child dreams of the Shingle, a sleeping Shingle of its leaning adult.
33. **IMU toys (no Motion setup needed):** pat pat: double-tap the case on Home (screen, top edge and side; board flat and standing) → hop, warm glow + "pat pat!"; one tap, a slow tilt or a button press → nothing; toss & catch → splash + "wheee! splash!" (6th toss in a day still animates but gives no more Joy); roll hard into a bank → small ripple.
34. **Beds & Memories:** Shop → Beds > buy Driftwood (20 Dew) / Flat Fern (30 Dew) / Wool (40 Dew) with `set dew 90`; Menu → Bed and Rock-to-sleep show the chosen bed; Status page 6 Memories shows 5 bests (incl. Lamb) and seen seasons/weather.
35. **Phone portal (direct):** with no saved network nearby, Settings → WiFi & phone → "1/2 join" screen: a QR code, `Pebblit-portal`, an 8-digit pass and "N min"; serial logs `portal: open (direct), free heap ...`. Join on the phone (scan or password), then the "2/2 open" QR (or 192.168.4.1 + the key) → Field Journal with name, needs, Warmth embers, calls, traits, riverbank, Memories, Journal.
36. **Backup:** in a normal browser tap "Download backup (.pblt)" → file `pebblit.pblt`; the text box holds the same backup as hex.
37. **Restore (two-step):** change the pet (e.g. `set dew 5`), then upload the .pblt (or paste the text), tick the box, send → page says it is waiting; device asks "Restore this backup?". Short press → "nothing was restored", pet unchanged. Send again, **hold MIDDLE** → "backup restored!", Home, dew back; Settings (zone, quiet hours, rotate) unchanged; `stat` shows no catch-up jump.
38. **Bad input:** send without ticking the box → "Tick the confirm box"; send random text → "not a Pebblit backup"; the device does not change.
39. **Portal lifecycle:** M on the portal screen closes it (WiFi off, back to Settings). Leave it 5 min without loading a page → "phone portal closed". Console `ntp` while it is open → "ntp: busy". Open it right after Sync time → "WiFi busy, try again" until the sync finishes.

## Added 2026-12-18 (Feature 5: home network, saved networks, pairing)
40. **Migration:** a board that had a network from the old WiFi setup → after flashing, `wifi` on the console lists it as `0: <ssid>`; time still syncs at boot.
41. **Home mode:** at home, Settings → WiFi & phone → "looking for a saved WiFi network..." → a QR code, the key in four groups and the IP. On the phone (still on your own WiFi) scan it → Field Journal (see 46).
42. **Request security:** `python firmware/tools/portal_client.py <URL>` (Feature 5b) covers Host/Origin, replay, wrong key, tampering, multipart, oversized and slow clients; a wrong key → device toast "wrong key (old tab?)" (at most every 30 s), no lockout.
43. **Networks:** the page lists nearby networks (strongest first, lock / open, "saved"); tap one → its name fills in, the password field gets focus; **Show password** shows and hides what is typed (the keyboard stays open), and another network or Save hides it again; a password under 8 characters is refused without clearing the form. Search again → "Looking for networks..." then the list. Add a second network (tapped or typed, e.g. a hidden one), forget one → notes "Saved..." / "Forgotten..."; a 6th → "5 networks are already saved. Forget one first." After closing (M) the board syncs the time ("time synced").
44. **Away / Direct:** where no saved network is in range → toast "no saved WiFi here: direct" and the direct screen. At home press LEFT (Direct) → switches to `Pebblit-portal`.
45. **Back-off:** with only an out-of-range network saved, the serial log shows at most one sync attempt per hour (not continuous scanning).

## Added 2026-12-18 (Feature 5b: sealed portal)
Automated, run on the board 2026-12-18: `python firmware/tools/portal_client.py <URL from console "portal">`
(40 checks: shell/CSP, Host/Origin, sealed page/backup, replay 409, wrong key / tamper 401, add/forget network,
oversized and dripping clients), `python firmware/tools/qr_check.py firmware/tools/shots/<shot>.png` (all three
on-screen QR codes decode with valid format bits and Reed-Solomon), and the page in a desktop browser.
46. **Phone scan (home)** (verified by the user with a real phone, 2026-12-19): Settings → WiFi & phone → QR + key on screen. The phone camera opens the page already
    paired; the address bar shows only `http://<IP>/`. Reload → still paired.
47. **Typed key** (automated 2026-12-18 by `node firmware/tools/portal_page_test.mjs <URL>` against the board): another phone/browser opens `http://<IP>` → key card → type the key in lower case with spaces →
    journal. A wrong key → "That key does not match"; the device shows "wrong key (old tab?)".
48. **Direct:** LEFT → "1/2 join" QR: the camera offers to join Pebblit-portal; after joining the screen turns to
    "2/2 open" (or press RIGHT) → scan → journal (also in the captive sign-in sheet; downloads may need a browser).
49. **Re-open:** close and reopen the portal; scan the new QR with the old tab still open → the page switches to
    the new key by itself.
50. **QR at an angle:** the QR scans from about 30° and 45° off-axis on the TN panel. (2027-01-01: the phone did not
    recognise it from the side, only straight on; the user accepts that.)

## Added 2026-12-18 (shelf, visitors, Lamb Crossing)
51. **Souvenir shelf:** `set souvenirs 869` → Status page 5 (Souvenirs) shows 6 pictures + 4 dim outlines, the highlight names each; Journal page shows the small row; phone page Souvenirs card shows the same pictures. A Mystery Pebble find shows its picture in the toast.
52. **Visitors:** `visit sheep` / `visit dino` → the sheep on the right bank (grazes now and then), the dino wading left (nods); with the pet awake and no wish, Hi! → hop + "the sheep left a wool tuft!" (first time, picture) or "baa!"; again in the same visit → a normal Hi. `visit auto` returns to the clock.
53. **Lamb Crossing:** Play → Lamb Crossing: stones bob, ripple before sinking; MIDDLE hops, LEFT hops back; a sunk stone → splash and back to start; reaching the right bank → "across!" and quicker stones; 45 s, 2+ crossings win, best on Memories and the phone page.

## Added 2026-12-19 (six adult forms)
54. **New forms:** `set stage 9` → Glint (boxy stone, quartz window on the left flank, "oh?" mouth); `set stage 10` →
    Puddingstone (round dome with tiny warm raisins). Both animate like the others (blink, eat, happy, sleep, chew), the
    snow, sweat and sniffle overlays sit right, and Status → Life names them. `set stage 5` from each → "Elder (was …)".
55. **Dream bubble:** a sleeping Shingle with Curious or Foodie clearly ahead dreams of a Glint / Puddingstone silhouette.
56. **Perks:** as Glint, Read → Dew +2 (`stat` before and after); as Skimmer, a game → one more Dew than as
    Brightstone, and Stone Skip gives +5 Joy more than Three Leaves (its favourite game); as Puddingstone a cracker
    gives +4 Joy more.

## Added 2026-12-20 (Forms collection, calendar moments)
57. **Forms:** after flashing over an older save, `stat` shows `forms 1/6` (the current adult) plus any form named in
    the Journal; `go forms`: raised forms in colour, the rest dark with hints. `set forms 21` → three in colour; `set
    stage 5` → still normal colours (no silver). Status → Personality ends with "likes <game> best".
58. **All six:** `set stage 8` and note the dream bubble's form X; `set forms` to 63 minus X's bit (Brightstone 1, Skimmer 2,
    Driftle 4, Glint 8, Puddingstone 16, Cobble 32; `set forms` also clears the paid flag), `set adultdays 2`, wait a
    minute → "X! 6/6 +30 dew", Dew +30. Repeat with a bit cleared again → grows, but no second +30.
59. **Moments (scene only):** `moment feast|spring|yearsend|midsummer|autumn|solstice` with `go home` (the sparkler and the
    solstice night from 16:00, fireflies from 19:00, the moon at night); `moment auto` after.
60. **Moment gift:** `time 1797872400` (21.12.2026 18:00 CET) on Home → night sky, stars, "longest night - stars!", glow
    motif, Joy +5, Bond +2 (Dew +3 unless the daily cap is reached); `moment` shows mask 1. Reboot, set the same time
    again → no second gift. Afterwards `ntp` (or restore a backup) for the real time.
61. **Phone:** the portal shows a Forms card (6 pictures with hints), "Likes … best" and the moment name in Riverbank.

## Added 2026-12-24 (Friends)
One board is enough for 62-70: `party sim 3` in the console, before Friends is opened, invites the virtual friends MOSS,
FERN and WWWWWWWW. They need no radio, and they stay until `party sim off`. `party stat` shows the leaf, the supper and the
round. So far these screens were seen on a bare ESP32-S3 without a panel (`headless/`), and only a part of 71 and 72 was done,
with bare boards as the friends. On the Pebblit with its display 62-72 passed on 2026-12-31 and 2027-01-01, but for the
walk in 71; what was not seen is in [PEBBLIT_TEST_RUN.md](superpowers/PEBBLIT_TEST_RUN.md).
62. **Menu:** the tenth entry is Friends (a note on a leaf). Asleep: the quiet menu does not have it; after M (Wake), Yes, it is there again.
63. **Find a leaf:** `party sim 3`, Menu → Friends → "listening...", then "no leaf out yet / set one, friends can join". Wait
    3 to 6 s without a press → "MOSS set a leaf" → Join. All sit down with their own form and name; the strip changes
    between "4 at the leaf" and "hold MIDDLE: home"; the keys are Wave / Glow / Play. `set clean 20` → the brush icon
    beside the own pet only. Look at keys and icon at once: about 10 s after the last friend has sat down, MOSS starts its
    first supper by itself, and until the card is gone the keys are those of the supper and there is no icon.
64. **Own leaf:** hold MIDDLE → Home, open Friends again, press Set leaf at once → "your leaf is set / friends: Menu >
    Friends", then "MOSS joins the leaf!" and the others; the keys become Wave / Supper / Play,
    and the strip changes between "4 at the leaf" and "hold MIDDLE: home".
65. **Supper:** `party stamp clear`, `set joy 50`, `stat`; Supper → "a supper for 4!", then Cracker / Drop / Berry, `<` Serve `>`,
    and Splash / Glow / Hop, lights over the leaf, and the card "one leaf, 4 stones" with "+8 joy  +3 dew". `stat` after it: Joy
    +8, Bond +2, Dew +3 (less if the 16 of the day are reached). No River Berry is gone (Menu > Pantry shows how many there
    are). Leave one course without a press → after 7 s the pet acts by itself.
66. **Second supper of the day:** Supper again → the card says "happy all over again", and `stat` shows no second gain. The
    strip says "new friend: MOSS!" each time, but virtual friends bring no souvenir and `party stat` says "0 of 8 friends known". It
    does not start by itself any more when all have eaten.
67. **Tea:** `set sick 1` before a supper → "tea for ..." and a cup on its plate; afterwards Menu > Bed and `warp 40` → cured.
    `party friend 2 sick` → FERN gets the tea.
68. **Games:** Play → a list of 7 games (Up / Play / Down). `set stage 1` (the own pet is a Pebbling) → 6 games, without Echo
    Glow; then `set stage` back to the number it had. `party friend 2 stage 1` does the same for a virtual friend. Lamb
    Crossing → "asking friends...", "Lamb Crossing in 3", the game with all points and the goal at the top, then a card with
    "together N crossings" and Again / Leaf. `stat` before and after: Joy +8 (won: +15), Bond +2, Dew +1 (won: +3), Energy
    -10, as when it is played alone; its favourite game gives 5 more Joy, and a Skimmer gets 1 more Dew. `party friend 1
    offer lift` → "MOSS: Pebble Lift?" with Watch / Play!; 15 s without an answer = Watch. Hold MIDDLE in a game → back at
    the leaf, nothing paid. `set energy 10` → "too sleepy - will watch".
69. **Mist and a new host:** `party friend 2 mute 5` → "mist hides FERN", then "FERN is back!"; `party friend 2 mute 15` →
    "lost sight of FERN". At MOSS's leaf `party hostgone` → about 8 s later somebody else keeps the leaf ("... keeps the
    leaf" or "you keep the leaf now"), and nobody has to join again.
70. **Leaving:** hold MIDDLE → "leave the leaf?" with Stay / Home / Stay; Home → "bye for now!" (in the middle of the first
    supper of the day, after 20 s of it: "+8 joy, bye for now!"). 5 minutes without a press → "the leaf drifts on".
    `party sim off`, open Friends and wait → after 60 s "a calm river today". The screen stays on all the time and turns
    off as usual afterwards. In the quiet hours: once "staying up for friends", no bed while Friends is open, asleep about
    20 minutes later.
71. **Two real boards** (no `party sim`; the second one is a Pebblit, or any ESP32-S3 with `peer_test/` and `friend 1`): both open
    Friends, one sets a leaf → the other lists it within 1 s, and Join seats it. One supper → the same course on both, picks and
    serves seen within about half a second. One game → the same goal and the same points on both. Unplug the guest → mist, then
    "lost sight of ..."; powered up and joined again, it gets no second reward that day (only a Pebblit as the guest can show
    this; `peer_test/` has no pet that is paid, and needs `friend 1` again). Unplug the host → about 8 s later the guest keeps
    the leaf. Then walk away with one board and note dBm and loss from `party stat` in hw_findings.md: range and walls have not
    been measured yet.
72. **Real boards, the smaller checks:** `save` ten times during a supper → nobody goes into the mist. A second supper on the
    same day → "happy all over again", and `stat` shows no gain. `party stat` after 60 s → "dropped" is less than 1 % of
    "received". With three boards: the host goes home → within about a second one guest keeps the leaf, and the third stays.
73. **New friend:** `party friends clear`, `set souvenirs 0`, a supper with one real board → "new friend: ..." in the strip after
    the gain, and at Home the souvenir; `party stat` says "1 of 8 friends known", also after a restart. A second supper with it →
    nothing new. With two new boards: one is named at the first supper, the other at the second, also on the same day.
    *Passed on the Pebblit on 2027-01-02 by console and `shot`, with two `peer_test` boards: as the host two friends at two
    suppers of one day, as a guest one friend and then nothing more; known after a restart. `reset` forgets
    them: after it and `hatch` the same board was a new friend again and brought a souvenir. Also seen: `hold MIDDLE: home`
    in the strip of a host with a friend. Not done on the board: looking at it with real eyes.*
