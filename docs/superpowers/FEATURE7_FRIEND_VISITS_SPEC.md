# Feature 7 — Friend visits: the leaf supper and games together (ESP-NOW)

Status: **built** (2026-12-24), both parts. Tried with bare ESP32-S3 boards over ESP-NOW and with virtual friends, **not yet
on a Pebblit with its display**. What differs from the plan, the known limits and what was never tested are in the section
[As built](#as-built-2026-12-24); the state of the branches and the open findings are in
[FEATURE7_PROGRESS.md](FEATURE7_PROGRESS.md). Before it was built, three independent reviews (protocol and security, ESP32
and radio, player rules) gave 78 findings; each was checked and is listed under Review amendments at the end. The rules above
"As built" were kept in step with the code while it was written; where the text speaks of a prototype, a render or a
simulation, it means the time before.

Names: **party** in code and console, **Friends** in the menu, **the leaf supper** in the world.

## Problem
A Pebblit lives alone. Its riverbank visitors (sheep, dino) are drawn from the clock and nobody is behind
them. PLAN.md:1081 lists "ESP-NOW visits (needs a second board)" as shelved. The user now wants a party
dinner where several friends' pets are there at the same time, and then multiplayer for the current games.

## Goals
1. **Several pets visibly together.** 2 to 4 boards share one table; every screen shows every pet.
2. **Everyone does something the others see.** At this table nobody can feed themselves: friends feed each
   other. A wave, a glow, a dish or a thank-you appears on every screen within about half a second.
3. **Nothing is ever at stake.** The pet never leaves its own board. A lost link can cost a view of a
   friend, never a pet, a stat, a save or a finished reward.
4. **Come and go.** Friends join and leave while it runs. If the host leaves or is unplugged, another board
   takes the table over and the others stay together.
5. **Testable with one board.** All protocol and session rules are pure C++17 with native tests over a bad
   simulated link, and the console can seat virtual friends that run the same code.
6. **Games second.** The dinner ships complete without them. Session, wire format and state machine carry
   both from the first version, so adding the games changes no byte on the air.

## Non-goals
- Trading, gifts, battles, ranking, breeding, sending a pet or its data to another board.
- Internet or router play, phones as players, BLE (never used on this board).
- Meeting strangers in the background. The radio is on only while the Friends screen or a party game is open.
- Encryption or pairing (see Threats: nothing secret is sent and nothing received can do harm).
- New art, sound, new souvenirs, a new save schema.

## Where the designs disagreed
| Question | Decision | Why, in one line |
|---|---|---|
| Biggest party | **4** (`kPartyMax`), wire allows 2-6 | the last size where every player still has a name in the games strip (see Facts) |
| Host leaves | **another board takes over** | boards are unplugged all the time; handover healed in every simulated run |
| Joining | **open invitation**, no approval by the host | a prompt would interrupt a host who is mid-game; joining can cost the host nothing |
| Topology | host sends the whole table, guests send only themselves | late joiners, lost frames and handover all become "draw the newest table" |
| ACKs, retries | none, full state 5 times a second | a repeated snapshot repairs loss, duplicates and reordering with one rule |
| Transport | raw `esp_now_*`, not the Arduino `ESP_NOW` class | the class keeps an unsynchronised peer array (ESP32_NOW.cpp:20, 84-88) |
| WiFi task to loop | own SPSC ring, not a FreeRTOS queue | same guarantees, no second copy, and the ring runs in native tests |
| Games | co-op goal, no ranking | kindness-first; a slow player still adds to the total |
| Player still busy at the round's time cap | keeps playing and is paid | a game the player finishes always counts, as in solo play |
| Reward | once per pet-day, same for any size | no reason to prefer a crowd, and nothing to farm |
| Friend book, meeting history | later | nice, but the supper feels complete without it |

## Facts this design rests on (checked 2026-12-23)
Paths are under `firmware/` unless noted. IDF headers are the installed ones in
`~/.platformio/packages/framework-arduinoespressif32-esp32-libs/include`.

**Radio ownership**
- `net::State` is one atomic. `startSync()` and `startPortal()` both leave `Idle` by CAS
  (`src/hal/net.cpp:121`, `src/hal/net_portal.cpp:132`). `busy()` means *a portal is up* only (`net.cpp:139`),
  and `scene_portal.cpp:173` relies on that meaning, so **`busy()` must not change**.
- `stopPortal()` does nothing outside portal states (`net_portal.cpp:162`), so it can never kill a party's radio.
- `netStep()` stops a portal whose scene was left (`src/ui/motion_net.cpp:234-238`), acknowledges Done and
  Failed (244-260), then starts the daily resync (261-262).
- A boot sync starts whenever a network is saved (`src/ui/app.cpp:338`). At a friend's house the saved network is
  missing, and it still scans, waits 12 s for a join and then fails. Today nothing can stop it.
- `hostByName()` returns 1 on success and the **non-zero** error code on failure (`NetworkManager.cpp`, core 4.0.0),
  so the `!hostByName(...)` test in `net.cpp:44` never sees a failed lookup.
- `esp_random()` is a true RNG only while the radio is on (`net_portal.cpp:63`).
- A failed WiFi start leaves the driver initialised: `WiFi.mode(WIFI_OFF)` returns early because the core has
  already cleared its "started" flag. The driver's memory is not freed until a later start works.

**ESP-NOW in this core (Arduino-ESP32 4.0.0 / IDF 6.1.1)**
- Receive callback: `void(const esp_now_recv_info_t*, const uint8_t*, int)` (`esp_wifi/include/esp_now.h:120`).
  It runs on the WiFi task, which is pinned to core 0 (`sdkconfig:2800`); the loop runs on core 1. The info
  pointer is valid only inside the callback.
- Data "must be less than `ESP_NOW_MAX_DATA_LEN`" = 250 (`esp_now.h:36, 209`). Longer v2 frames exist
  (1470, line 37) but this design does not need them.
- 20 peers at most (`esp_now.h:32`). Broadcast needs one, so peers do not limit the party.
- `esp_wifi_set_channel()` works only after the WiFi start (`esp_wifi.h:827`).
- The core turns modem sleep on by default (`WiFiGeneric.cpp:388`) and applies it on the STA start event
  (`STA.cpp:122`); a sleeping modem misses broadcasts. `WiFi.setSleep(WIFI_PS_NONE)` called *before* the start
  is stored and then applied (`WiFiGeneric.cpp:779-797`).
- `esp_now_unregister_recv_cb()` only clears a pointer (disassembly of the installed library), so a callback
  that is already running may finish after it returns. Shutdown must tolerate one late frame.
- The callback stamps frames with its own `millis()`, while `app::update(now)` got its `now` earlier and may
  spend milliseconds on I2C before the party runs. **A frame can be newer than `now`.**

**Screen and input**
- 160x128, stage area y 12-107, soft keys y 108-127 with at most 8 characters each. The font is 6 px wide:
  **26 characters** fill the strip, 25 fit a box.
- Palette entries 50 and up are unused (`src/ui/gfx.cpp:11-15, 213-236`), and a sprite picks its colours by
  `bank * 16`, so a copied `art::Sprite` with another bank gives each friend its own colours without new art.
- `sceneTraits` (`ui_internal.h:88`) with `alwaysKeepAwake` rewrites `lastInputMs` every frame (`app.cpp:365`),
  so the party needs its own idle timer. It does not wake a dark screen; only `Scene::PhonePortal` does.
- A LEFT hold over 300 ms ends in `NuzzleEnd`, which makes the UI swallow the next LEFT tap in **every** scene.
- Amber, pale blue, coral and lavender already mean moods, and they are also the four motif colours.
- A growing-up animation is started by `stepSimulation()` in any scene and runs out there.

**Party size**
- Three 8-letter name plates (49 px each) fit side by side on 160 px: three friends across plus the own pet = 4.
- The live games strip gives each player `160 / n` px. That leaves 5 letters for 3 players and 3 for 4.
- Real-sprite renders of 2 to 6 pets were all readable. Drawing speed for four pets at 80 MHz is unmeasured.
- Airtime (simulated, 4 boards): 17.5 frames/s = 2.1 % idle, 67 frames/s = 7.8 % with everything changing.
- RAM is no limit: about 40 bytes per seat.

**Session, simulated on a PC.** A throwaway prototype of the session rules below: 4 boards, 1000 runs per case,
20 % duplicates, 0-400 ms delay (heavy reordering), frames stamped up to 100 ms ahead of the loop, median / worst:

| 4 boards | 0 % loss | 30 % loss | 60 % loss |
|---|---|---|---|
| all seated | 0.6 / 0.8 s | 0.9 / 2.1 s | 1.5 / 4.6 s |
| host says goodbye, others whole again | 0.5 / 0.8 s | 0.6 / 6.6 s | 1.4 / 10.8 s |
| host unplugged, others whole again | 8.4 / 8.9 s | 8.5 / 9.6 s | 8.5 / 12.3 s |
| a dropped guest is back, no press | 1.0 / 3.7 s | 1.4 / 4.5 s | 2.3 / 8.1 s |
| game start difference between boards | 20 / 60 ms | 120 / 320 ms | 160 / 520 ms |

- The reviews broke the first rules in ways the first simulation had missed. The amended rules were run on each of
  those cases (1000 runs each at 0 and 30 % loss): no ghost after a goodbye, never two takeovers at once, no reused
  round number, a ring of three Joins always leaves a host, 4 s and 10 s stalls of guest or host always heal,
  and the replayed frames that were tried moved nobody.
- One-way links: a guest that stops hearing the host splits off after 8 s and came back within 40 s of the repair in
  every run. A guest the host cannot hear loses its seat after 8 s, knocks for another 8 s and is then back on the list,
  without a single takeover. A host the guest cannot hear costs exactly one takeover.
- 3 minutes with 35 % of all links failing at random: 65 % ended at one table, in the other 35 % at least one board
  was back on the list of leaves and needed a press. Never two tables, never a stuck board.
- One proposed amendment was wrong: hosts that ignore a rival with a **lower** epoch never healed a split table
  (1000 of 1000). The rule used here compares guests first, then the epoch.
- **Never simulated**: supper courses, automatic acts, held seats, game proposals from guests, "choosing a game",
  the versions rule. These rows rest on the native tests still to be written.

**Games.** One seed gives every player the same round. Over 2000 seeds per game, with different start times,
frame timing and play, all 76,000 comparisons matched up to the point where one player's round ended. Drip can
spawn a few drops fewer after a stall and Lamb draws more stones for whoever crosses more; the order never
differs. Longest rounds seen: Echo 59.5 s, Lamb 46 s, Lift and Drip 31 s.

**Pet rules**
- `blocked()` refuses only a dormant or sleeping pet (`lib/pet_core/src/pet_internal.h:20-24`); sick is allowed, and
  so is a Dewstone. `canPlay()` also asks for Energy 15 (`pet_care.cpp:283-288`).
- Dew has a cap of 16 a day inside `addDew()` (`pet.h:52`, `pet_care.cpp:48`). `mend()` is free and unlimited
  (`pet_care.cpp:242`), and on a dormant pet it counts as one of the three gentle actions that wake it.
- A pet awake before quiet hours is sent to bed the minute they start, even mid-play (`pet_sim.cpp:80`), and
  Energy 0 forces a nap every minute. No key at the leaf could end that sleep.
- `finishGameOutcome()` is the only place a game is paid (`src/ui/scenes_games.cpp:28`); it goes Home at :24
  (left early) and :35 (finished), and then starts a toast and an animation.

---

# Part A — The dinner

## Player flow

### Words of the world
"Some days the river lays one broad leaf across several bends at once. Whoever sits at the edge can see the
others across the water, and pass them a dish. Nobody leaves home." No text may therefore say that a pet travels.

### Opening it
The menu gets a tenth item, **Friends**, after Shop, with the existing `leaf_note` as its icon (22x14, drawn one
scale smaller and centred; the teacup already means "sick").

- `Pet::canVisit()` decides for menu, console and session alike: refused when dormant ("needs gentle care") or
  still a Dewstone; a tired, hungry or sick pet is welcome, because the supper costs no energy.
- **Asleep:** the quiet menu stays as it was, Status and Settings, without Friends (user, 2026-12-25). Whoever wants a
  visit after bedtime wakes the pet at Home first; then the whole menu is there.

**Hold MIDDLE** means "leave" on every party screen. Keys are LEFT / MIDDLE / RIGHT; `-` is an empty key.
`MOSS`, `FERN` and `PIP` stand for names. A friend without a name is shown by its form (`Cobble`) if that has at
most 8 letters, else as `a friend`. Every strip line fits 26 characters and every box line 25, with 8-letter names.

### Finding a leaf
The own pet stands on its riverbank; two text lines sit in a full-width box at y 14-42 above it. Party screens
never draw toasts. How a knock ended (`no answer from MOSS`, `the leaf is full`, `lost sight of MOSS`) takes line 1 of
this box for 2 s; line 2 stays. It goes away at once, or is not shown at all, when the page is about another leaf than
the one I knocked at, and when a key acts: no key ever means something that the screen does not name.

| Situation | Line 1 / line 2 | Keys | Notes |
|---|---|---|---|
| radio taken by a sync | `WiFi busy, one moment` | Back / - / - | the sync is told to stop; asks again every 250 ms for 25 s |
| still taken after 25 s | `WiFi is still busy` / `please try again` | Back / Retry / - | 60 s without a press: Home with the toast `WiFi is still busy` |
| the start failed | `the radio did not start` / `please try again` | Back / Retry / - | 60 s without a press: Home with the toast `the radio did not start` |
| first 1.5 s | `listening...` | Back / Set leaf / - | drawn before the radio is started; whatever is heard in that time is shown at once |
| nothing heard | `no leaf out yet` / `set one, friends can join` | Back / Set leaf / - | 60 s without a press: Home with the toast `a calm river today` |
| only a guest is heard | `a leaf is near...` / `one moment` | Back / Set leaf / - | its host will be heard soon |
| a table is near | `MOSS set a leaf` / `3 of 4 here` | Back / Join / Next | the first of up to 4 tables, most guests first, until Next is pressed; Next walks through them, then the next row, and stays on the table it chose |
| last entry of the list | `or set your own leaf` | Back / Set leaf / Next | |
| it is full | `MOSS set a leaf` / `the leaf is full` | Back / - / Next | |
| other version | `a leaf from another time` / `needs the same version` | Back / - / Next | update the older board |
| joining | `reaching MOSS...` | Back / - / - | usually under a second; after 5 s `no answer from MOSS`, back to the list |

Without a radio the board has not listened, so it never calls the river calm: the toast says why it could not listen.
Its 60 s are counted from opening Friends or from the last press, not from when the page appears: without a press
`WiFi is still busy` is on the screen for 35 s. The 60 s of `nothing heard` start when the radio is ready.

### Around the leaf
The top strip becomes one centred line with a 2 px time bar under it (y 10-11).

| Situation | Strip | Keys |
|---|---|---|
| host, alone | `your leaf is set`, box: `friends: Menu > Friends` | Wave / Home / - |
| host, alone, another leaf has room | `MOSS has a leaf too`, box: `2 of 4 here`; it stays the same leaf while that has room | Wave / Join / - |
| host, friends here | `3 at the leaf`, every few seconds `hold MIDDLE: home` | Wave / Supper / Play |
| guest | `3 at the leaf`, every few seconds `hold MIDDLE: home` | Wave / Glow / Play |

While my pet has no seat or is on its way to another host, or nobody else is here, RIGHT is Glow and MIDDLE of a guest is empty: there is no game then.

- **Wave**: the pet rocks and sends a ripple over the water (`splash0/1`). No limbs, per the art rules.
- **Glow**: the pet plays its own five-step glow motif. Its colours are shown only while the motif plays.
- **News**, queued and shown 2.5 s each: `MOSS joins the leaf!`, `MOSS waves goodbye`, `mist hides MOSS`,
  `MOSS is back!`, `lost sight of MOSS`, `MOSS grew up!`, `FERN keeps the leaf`, `you keep the leaf now`.
  Who vanishes out of the mist is lost, everybody else waves. But a new host may not know all friends yet, and a host
  that goes to the other half of a split table says goodbye too. Who vanishes that way is only missing: no news if it
  sits down at the new host within 8 s, and after that `waves goodbye` if it said so, else `lost sight of`.
  News of the own pet (`staying up for friends`, `+8 joy from the supper`) go before these, one after the other.
- **Needs stay visible**: the pet's need icon shows beside it around the leaf, not during courses and games. Calls
  do not age while friends are here. The icon at the leaf is a look like any other: what the supper cures counts as
  answered, and what is still open when Home shows the pet again waits there for its player, as after any look.
- **Automatic supper**: the host starts one after 60 s in Gather if at least two pets are here and one of them has
  not had its supper today. The 60 s start again on every arrival, every return to Gather and every press of Play.
  While somebody is choosing a game the host waits up to 20 s more.
- A host nobody joins for 3 minutes goes Home with `a calm river today`.

### The supper
Six courses and a card. A course ends at its minimum time once everyone who is present has acted, or at its maximum.
Nobody can hold it up: **7 s without a press and the pet acts by itself**.

| Course | Strip | Keys | Time | What everyone sees |
|---|---|---|---|---|
| Hello | `a supper for 4!` | Wave / - / Glow | 4 s | all pets hop once |
| Bring | `what will you bring?` | Cracker / Drop / Berry | 6-12 s | a bubble with each friend's favourite replaces its name plate; each pick lands on the leaf |
| Look | `a bit of everything!` (3 kinds), `two kinds of treat!`, `great minds pick alike!` | Wave / - / Glow | 2.5 s | the full leaf |
| Serve | `serve your friends!` | `<` / Serve / `>` (one friend to serve: - / Serve / -) | 6-12 s with two pets that eat, +4 / +6 s per further one | `PIP feeds MOSS!`, the friend chews, its plate fills |
| Thanks | `how to say thank you?` | Splash / Glow / Hop | 4-10 s | each pet does its pick |
| Finale | `thank you, river!` | - / - / - | 8 s | six lights rise in the pets' colours |
| Card | see below | - / OK / - | 6 s | |

Whoever sat down once Serve had begun only watches. During Serve and Thanks its strip says `next supper is yours`, and its keys are
Wave and Glow. Whoever is alone at the end still reads its card for the full 6 s.

Two pets need 30.5 to 48.5 s before the card, four pets 38.5 to 60.5 s.

Rules of the table:
- The own plate stays empty until a friend fills it. There is no key to feed yourself.
- Serve puts the dish you brought on the highlighted friend's plate, once per 900 ms. After each serve the
  highlight jumps to a friend nobody has served yet. Anybody unserved at the end is served by the river
  (`the river serves MOSS`), so no plate stays empty. A plate shows the first serve that this board heard of, so
  after a lost frame two boards can show different dishes on the same plate.
- Its favourite earns `MOSS: a favourite!` and a hop. A berry is nobody's favourite and everybody's treat:
  `MOSS: ooh, a berry!` and a small sparkle.
- Supper news has **one slot, the newest wins**, shown 1 s and cleared when the course changes. The line is shown only
  for the first serve of each pair, or when the own pet serves or is served; the picture shows every serve.
- Serving a sick friend brings tea instead: `tea for MOSS`. The sick pet's **own** board then calls `Pet::mend()`,
  only if the pet is sick, not dormant and has had no tea yet, and at most once per supper. It still needs its rest.
- The dishes are pictures. No pantry stock is used and Fullness does not change, so the supper replaces no meal.
- After a pick the side keys become Wave / Glow until the course ends.
- **Whenever a key label changes for any reason, or the same keys come to mean something else without a press of mine (Join
  another leaf, Play or Again another game, Serve another friend), presses are ignored for 400 ms and
  held buttons are swallowed.** A press that begins in that time does not count when it ends later either. One rule
  (`KeyGuard` in `party_life.h`), so another board's action never changes what a finger is about to do.
- Whoever sits down **before Serve starts** eats along. Later arrivals watch and get the next supper.
- Light *i* of the finale takes motif step `(i / n) % 5` of member `i % n`, ringed in that seat's colour.
- **Fewer than two pets Here for 8 s** ends the supper: what was earned is settled, and the table is back in Gather.

**Card**: `one leaf, 4 stones`, a portrait and name per member, then one line about the own pet. A friend in the mist
still counts as a member, and so does the own pet while its board knocks for a lost seat. When everybody else is gone
the title is `one leaf, one stone`.

| Case | Line |
|---|---|
| first supper today | what it really gained: `+8 joy  +3 dew` (a part that is 0 is left out) |
| nothing gained, Joy full and Dew cap reached | `what a lovely evening` |
| later supper that day | `happy all over again` |
| arrived after Serve began | `next supper is yours` |
| Fullness under 25 | `still a little hungry` follows after 3 s |
| first supper today, but its 20 s with a friend are not full yet | no line; the right one follows, usually within 2 s |

If the day stamp cannot be stored, nothing is paid and the card shows `what a lovely evening` too; the next supper
tries again.
A board that missed the Card course on the air shows it for 6 s from its own knowledge, but not when it has lost its seat
for good meanwhile: then the strip tells the gain, and coming back to the same leaf brings no card.
The card says what the pet has gained, or the toast on the way home, whatever the reason to go home is. When neither
does, the strip says it once, as news: `+8 joy from the supper`. That is so when my seat is lost and nobody gives me
another one, when the next supper has begun already, when OK closed the card before the 20 s were full, and when the card
says something else at that moment:
`next supper is yours` (it belongs to a supper that my pet did not eat) or `still a little hungry`. When Joy was full,
the toast and the strip name the dew: `+3 dew, bye for now!`, `+3 dew from the supper`.
A new friend is named in the strip after that, for 2.5 s: `new friend: MOSS!`. Who goes home in that very moment does not
read it. What the friend brought is told at Home, as any souvenir is.

### Leaving, losing, handing over
- Hold MIDDLE: box `leave the leaf?`, keys Stay / Home / Stay. Then Home with the toast `bye for now!`, or
  `+8 joy, bye for now!` if leaving settled the supper.
- No press for 5 minutes outside a game: Home with the toast `the leaf drifts on`, as if chosen. When that settles a
  supper the toast is `+8 joy, bye for now!` here too.
- A friend that falls silent fades into mist after 2.5 s and is let go after 8 s. It finds its seat again by
  itself if it returns. A guest whose host is silent sees the host fade in the same way. The own pet never fades on
  its own screen.
- **The host leaves or is unplugged**: the lowest remaining seat takes over. The others see `MOSS waves goodbye` (or
  `lost sight of MOSS`), then `FERN keeps the leaf`. A supper continues in the same course.
- A pet that lost its seat, because its host did not hear it, stays at the leaf on its own screen while its board
  knocks again: the strip still counts it, it still waves and glows, and hold MIDDLE still asks `leave the leaf?`.
  If somebody else has the last seat by then, its board goes back to the list at once with `the leaf is full`.
- A board that hears its host but gets no seat for 8 s goes back to the list with `lost sight of MOSS`.
- The last one left simply has a leaf of its own and may wait or go home.

### Quiet hours, naps, growing up, deep sleep
- From opening Friends until leaving, the pet **keeps company**: it does not go to bed at 19:00, does not doze off at
  Energy 0 (it shows its tired face) and its calls do not age. Strip once: `staying up for friends`. Alone this lasts
  3 minutes at most, because then the board goes Home.
- Afterwards it counts as woken, so it goes to bed after the usual 20 idle minutes, and naps on Home if it is worn
  out.
- A pet that grows up at the leaf changes form for everyone at once. The growing-up animation and its message wait
  and play on Home, after the goodbye toast has been read and before the message of a find; in deep sleep they wait
  until the pet has been revived, and a find does not wait for them. A power cut before that loses this celebration
  (accepted): the new form, the dew and the souvenir are saved when they come.
- A pet that falls into deep sleep at the leaf (Health 0) goes Home with a normal goodbye. No reward, and no tea
  from a friend can count as gentle care.

### Layouts (canvas pixels; rendered with the real sprites for 2, 3 and 4 pets)
| Pets | Own pet (2x) | Friends | Friend name plates | Leaf (centre, radii) |
|---|---|---|---|---|
| 1 | as on Home | - | - | (80,96), 46 x 10 |
| 2 | (0,40) | 2x mirrored (80,40) | centre x 120, y 28 | (80,96), 46 x 10 |
| 3 | (40,56) | 1x at x 20, 100; y 22 | centred over the friend, y 13 | (80,53), 58 x 8 |
| 4 | (40,56) | 1x at x 6, 60, 114; y 22 | centred over the friend, y 13 | (80,53), 68 x 8 |

- The **leaf** is drawn with `gfx::fillEllipse` in the moss colours of `drawLeaf()` (`scenes_games_river.cpp:22`).
  `leaf_blanket` is the deep-sleep blanket and is not used here.
- **Dishes on the leaf** (Bring, Look): 1x, standing on y 96 (2 pets) or y 54; dish *i* of *n* at x
  `80 + 24 i - 12 (n - 1)`.
- **Plates** (Serve to Finale), two flat ellipses 7 x 2 and 5 x 1: with 2 pets own (60,97) and friend (100,97). With 3
  or 4 a friend's plate is at its centre x, y 55; the own plate is at (80,103) on a small leaf (18 x 5) drawn
  **over** the own pet. The dish shown is the first serve that pet got: the server's dish, `teacup0` for tea, a berry
  from the river.
- **Favourite bubble**: ellipse 7 x 5 at the name plate's place, in Bring only. **Highlight**: a 1 px accent frame
  around the name plate.
- **Finale lights**: x `45 + 14 i`, starting at y 64, 52, 44, 44, 52, 64 and rising 1 px per frame.
- **Card**: dark background, title in the strip, cells of 80 x 37 from y 14 (2 members: one row at y 30), portrait 1x,
  name 27 px under its top, a 1 px line in the seat colour, gains line at y 95.
- Friends with x >= 60 are mirrored, so everyone faces the leaf. When the number of pets changes, pets glide to
  their new places in 400 ms.
- Background for 3 and 4: `riverbank` at y -16 clipped to y 12-57, plain water (index 25) y 58-69, `riverbank`
  at y 12 clipped to y 70-107. No weather and no calendar scenery here: the friends are the scenery.
- Draw order: background, friends, leaf, dishes, own pet, own plate, name plates, strip, keys.
- **One colour per seat**, the same on every board, clear of the four mood colours: teal (64,200,150), lime
  (178,216,84), blue (96,132,244), pink (228,100,190). It marks the name plate, the light, the card and the games
  strip. A friend's seam is the neutral amber. Check the four hues on the TN panel.
- Friend *k* (0-2) uses palette bank `4 + k` (entries 64-111) with Elder silver and mist fade (three steps towards
  the water colour). Entries 144-147 hold the glow colours, 148-151 the seats, 152-156 leaf and plate.

## Rules and rewards
| When | Pet | Notes |
|---|---|---|
| first supper of the pet's day | Joy +8, Bond +2, Dew +3 (`addDew`, inside the cap), Shy -1 | same for 2, 3 or 4 pets |
| any later supper that day | nothing | card says `happy all over again` |
| a supper with a new friend, also a later one that day | one of the 8 souvenirs that a pet can find | see "A new friend" |
| wave, glow, serving, being served | nothing | pure play |
| tea from a friend while sick | `mend()` | as the menu's tea |

**A new friend** (since 2027-01-02). The first supper with a board that this one has not met brings a keepsake: a
souvenir that the pet does not have yet, as from a Mystery Pebble (`Pet::awardSouvenir()`), no new art.
- Together for 15 s of a supper that counts, both eating (`kNewFriendMs`). Less than its 20 s, because a friend's word that
  it eats comes a little later. Each board counts that by itself (`supper_company`), so a friend that has gone home before
  the card counts too. A guest takes the word of its host for the other guests.
- One per supper. Of several new friends the others stay new, and the next supper is theirs.
- A board is known by its MAC and not by its pet: another pet on the same board is no new friend.
- A pet that has all 8 gets nothing, but the friend is named and counts as known.
- Eight friends are remembered and none is forgotten. From then on nobody is named as new any more, and nobody brings
  anything. So no more than 8 keepsakes ever come this
  way, also from a board that makes up addresses, and one supper of 20 s is needed for each.
- A dormant pet and a Dewstone get nothing, and the friend stays new. So it does when it cannot be stored.
- Virtual friends are named each time (as long as fewer than eight real ones are known), never stored, and bring nothing. `party pay off` turns keepsakes off too.

- **Paid locally.** Each board pays only its own pet, and no received frame can name an amount.
- **Earned by being there**: ate this supper, and spent 20 s of it with at least one friend whose frames were heard in
  the last 2.5 s. Whoever sits down before Serve has at least 22 s left, so eating always earns it.
- **Settled on any way out of the supper**: the card, leaving, a dead link, an emptied or changed table. A supper
  counts as eaten only when it was settled. A dormant pet earns nothing.
- **"Day" is the pet's own day** (every 1440 lived minutes), not the calendar day. MANUAL says so.
- **Once a day** is kept across reboots, because visiting means unplugging the board (see Persistence).
- **Why Joy +8.** It equals a lost game (`pet_care.cpp:322`). With one supper a day added to the harness, all
  11 balance contracts pass. Do not read more into that: `contract_weekend_only` runs a single seed and sits on
  a knife edge. Over 200 seeds a weekend-only pet stays a Cobble 200 times with nothing extra, but only 164
  times with **one extra nuzzle** a day, and 164 times with this supper (82 with Joy +5: the effect does
  not grow with the number). So a supper bends that contract as much as one nuzzle does, and only towards the
  nicer outcome. In 280 paired lives (7 play styles, 40 seeds) it caused no new sniffle, dormancy or unanswered
  call, and Dew peaked at 15 a day; 2 lives grew into another adult form.
- **What `contract_supper` plays** (8 play styles, 40 seeds): whole visits after each day's care, with waking the pet,
  5 minutes at the leaf, its need icon, the supper, Home, an answer to the calls that Home shows, and back to its bed.
  One style visits by day and one across 19:00. A pet that stays well without visits stays well with them: no sniffle,
  no deep sleep, no new unanswered call, and Dew stays within 16 a day. More than half of the twins without visits must
  stay well, or the check would mean nothing.
- **What it does not promise.** The visitor also answers what Home shows afterwards; its twin has no such extra look. A
  pet that falls ill anyway can do so once more: over 40 seeds 13 pets of the weekend player had one more deep sleep.
  A nuzzle instead of the supper, or only waking the pet and answering Home without any visit, gives the same 13, so
  the look does it and neither the friends nor the reward. A player who sees the calls on Home and ignores them does
  get unanswered calls, as after any look.
- **Long visits cost Joy**, which does not fall during a nap or at night. Up to 30 minutes harmed nobody, up to 2 hours
  at most 10 pets of 600, and after 2.5 hours without a single game 134 of 600 (fed 3 times, brushed once a day) had a
  sniffle or deep sleep that their twin never had.
- **A look just before the care** is not in the contract. A press breaks a nap, and during a nap Joy does not fall at
  all: of 600 pets fed 3 times and brushed once a day, 16 get a sniffle in their first week, 88 with one extra look
  5 minutes before the last care, and 57 if that look is a visit with a supper.

## Wire protocol
All frames are ESP-NOW broadcasts on **channel 1**. Integers are little-endian and written byte by byte, never
by copying a struct. A frame longer than expected is accepted and its tail ignored, so fields can be appended.

### Header, 16 bytes, both frame types. **Frozen forever**, in every later version too
| Offset | Size | Field |
|---|---|---|
| 0 | 3 | magic `PbG` |
| 3 | 1 | version = 1 |
| 4 | 1 | type: 1 TABLE, 2 SEAT |
| 5 | 1 | flags: bit 0 goodbye (TABLE only), bit 1 slow dance (TABLE only); others 0, ignored on receive |
| 6 | 2 | `seq`, +1 per frame sent |
| 8 | 4 | `table`, random, never 0 |
| 12 | 4 | `from`, the sender's session nonce, random per session, never 0 |

Of another version only this header is read, flags included, so its goodbye counts too. Only a TABLE is listed, as one
shared `needs the same version` entry.

### TABLE, host to all: 32 + 36 per seat
| Offset | Size | Field |
|---|---|---|
| 16 | 1 | `epoch`, +1 at each handover (compared wrap-safe as int8) |
| 17 | 1 | low 4 bits: host's seat; high 4 bits: guests the host has heard itself in the last 2.5 s |
| 18 | 1 | number of seats, 2-6 (this version sends 4) |
| 19 | 1 | phase: 0 Gather, 1 Supper, 2 Offer, 3 Countdown, 4 Playing, 5 Results |
| 20 | 2 | time left in 10 ms units, 0xFFFF = no limit (always in Gather) |
| 22 | 1 | game round number, skips 0 |
| 23 | 1 | low 4 bits: game 0-6 (`pet::Game` order); high 4 bits: seat that proposed it |
| 24 | 4 | game seed |
| 28 | 1 | course: 0 Hello, 1 Bring, 2 Look, 3 Serve, 4 Thanks, 5 Finale, 6 Card |
| 29 | 1 | supper number, skips 0; 0 = none yet |
| 30 | 1 | players of the current round, one bit per seat |
| 31 | 1 | games revision (`kGamesRev`) |
| 32 | 36 x n | seat records |

4 seats = **176 bytes**; 6 seats = 248, the most that fits under the 250 limit. There is no spare byte per seat, so
later per-seat facts must use the free bits below or raise the version.

### Seat record, 36 bytes
| Offset | Size | Field |
|---|---|---|
| 0 | 1 | 0 Empty (the rest is 0 and not read), 1 Here, 2 Away, 3 Held (gone, but its points count until Results ends) |
| 1 | 6 | MAC of the board |
| 7 | 4 | its nonce |
| 11 | 16 | Card |
| 27 | 9 | Live |

### Card, 16 bytes: who the pet is
| Offset | Size | Field |
|---|---|---|
| 0 | 8 | name: letters and spaces, trimmed, NUL-padded; all NUL = unnamed |
| 8 | 1 | stage 1-10 (`pet::Stage`); 0, a Dewstone, cannot visit and is an error |
| 9 | 1 | look: bit 0 favourite is raindrop (else cracker), bit 1 sick; others 0, ignored |
| 10 | 5 | motif steps: colour 0-3 in the low 4 bits, length 2-5 in the high 4 bits |
| 15 | 1 | games it can play, one bit per `pet::Game` |

### Live, 9 bytes: what the player is doing
| Offset | Size | Field |
|---|---|---|
| 0 | 1 | wave counter (low 4 bits), glow counter (high 4 bits) |
| 1 | 1 | number of the supper it is eating or ate last, 0 none |
| 2 | 1 | bits 0-1 brought (0 none, 1 cracker, 2 raindrop, 3 berry), bits 2-3 thanks (0 none, 1 splash, 2 glow, 3 hop); bits 4-7 are free: 0, ignored on receive |
| 3 | 1 | bits 0-4 serve counter, bits 5-7 seat served last |
| 4 | 1 | seats it has served this supper, one bit each |
| 5 | 1 | last game round it answered; while the state below is 0: the round at which it made its proposal |
| 6 | 1 | low 4 bits: 0 none, 1 watch, 2 ready, 3 playing, 4 done, 5 left; bit 4 new personal best; bit 5 choosing a game; bit 6 had its supper today; bit 7 is free: 0, ignored on receive |
| 7 | 1 | score |
| 8 | 1 | proposed game + 1, 0 none |

A counter plays its gesture only for a **forward** step: 1-7 for wave and glow (mod 16), 1-15 for serves (mod 32).
The first value after a seat's nonce changes is only the starting point. Plates are drawn from the served masks,
never from the counter, so an older copy from a new host replays nothing.

### SEAT, guest to host: 49 bytes
| Offset | Size | Field |
|---|---|---|
| 16 | 4 | `to`: nonce of the host it means. Without it two boards that both think they host never heal |
| 20 | 1 | 1 Knock, 2 Sit, 3 Leave (the only way a guest says goodbye) |
| 21 | 1 | epoch it last saw |
| 22 | 1 | **newest** game round it has ever seen at this table, not that of the current host's copy |
| 23 | 1 | games revision |
| 24 | 16 | Card |
| 40 | 9 | Live |

### Checks before anything is used
One bad field drops the whole frame. The decoder checks:
- length for the type, magic, version, type, non-zero `table`, `from` and `to`, and the nonce of every seat that is
  not Empty;
- seats 2-6; host seat inside the table, Here, its nonce equal to `from` and its MAC equal to the radio's source
  address; at most seats - 1 guests heard;
- phase, course, game and every enum and colour range; motif lengths; name characters by the same rule as the save;
- the proposer's seat inside the table. It may be Empty in any phase: a proposer can leave its own Offer, and a host
  that proposed can be unplugged mid-game. The others keep their table, and the texts then say `a friend`. While the
  Offer runs, a newcomer gets that seat last;
- `players` and every served mask name existing seats only, no seat has served itself, the seat served last is inside
  the table, a proposed game is 0-7. "Existing" means inside the table: a seat may be Empty again by now. A SEAT does
  not say how many seats its table has or which one is its own, so there only seats 0-5 are checked. Before the host
  copies a guest's Live into a seat it clears the guest's own bit in the served mask (the guest may have changed its
  seat since it served somebody) and asks `liveFits()`, or everybody would drop its table;
- no MAC twice among Here and Away seats, no nonce twice among all seats that are not Empty.

A stage or a game bit that this version does not know is **not** an error: it shows as Cobble, or is masked off.
So one friend with a newer form does not hide the whole table from older boards.

A table with more than `kPartyMax` seats is listed as `needs the same version`. Scores are clamped per game (Part B).
The UI reads seats only through `Party::seat(i)`, which checks the index. The rule for names moves from the
anonymous namespace in `pet_restore.cpp:17` to a shared function.

### Sending
Every 200 ms plus 0-39 ms of jitter, and at once after a change but never closer than 60 ms. A send refused
for lack of memory is counted and simply replaced by the next one. No send callback is registered.

## Session state machine
`pet::Party` is a pure class. The same object runs on the board, in the tests and as a virtual friend. It gets its
nonce, MAC and random seed from outside, **after** the radio is on, because only then is `esp_random()` truly random.

### Which frames count
Before any other rule, every valid frame passes the list of the last 8 senders (`kRecent`: MAC, nonce, last `seq`,
gone or not). It is dropped if
- `from` or the MAC is my own (another board's copy of my frame, or a replay);
- the nonce is known with another MAC;
- the nonce is **gone**: it said goodbye, or its board came back with a new nonce. A gone nonce is never seated again;
- `seq` is not newer (`int16(seq - last) > 0`). The list outlives seats and role changes. A sender that was
  silent for 10 minutes (`kSeqMemoryMs`) may start anywhere, or a friend back from a long walk would read as older;
- it is a new nonce of a MAC whose old nonce was heard less than 2.5 s ago.

When the list is full the sender heard longest ago is replaced, never one at my table.

### States
| State | Event | Next | Action |
|---|---|---|---|
| Off | `open()` | Looking | new nonce, clear both lists |
| Looking | Set leaf | Hosting | new table id, or my old one with epoch + 1 if no other host of it is audible (I may have taken it over from friends who still sit there); own seat 0, Gather |
| Looking, Hosting alone | Join | Joining | Knock at that host's nonce; an own leaf is remembered |
| Joining | table lists my nonce | Seated | draw the table |
| Joining | table full without me | Looking | event `LeafFull` |
| Joining | 5 s without a seat, or the target went home alone | Looking | event `NoAnswer` |
| Joining | target went home with guests, or its table has a higher epoch | Joining | knock at the new host, 5 s again |
| Joining | Back | Looking | |
| Joining from an own leaf | 1 s without a seat, and my nonce is lower than every knocker's at my leaf | Hosting (own leaf) | breaks rings of any length |
| Seated | newer TABLE from my host | Seated | adopt it |
| Seated | my host's table no longer lists me | Rejoining | knock again at the same table |
| Seated | host said goodbye, or silent 8 s | Hosting, if I am first in line | 100 ms or 8 s, + 1.5 s x rank; if another host of this table has room for all of us: Rejoining there; who would be alone also tries a full one (see "A half without room") |
| Seated | same table, higher epoch, my host gone or silent 5 s | Seated, or Rejoining if not listed | follow the new host, but not if a friend of mine finds no seat there |
| Seated | same table, same epoch, claimer with a lower seat lists me | Seated | follow it |
| Rejoining | host audible, 8 s without a seat | Looking | event `LostSight`; with a friend that is still where I come from: Hosting, as above |
| Rejoining | table full without me | Rejoining, Hosting or Looking | another half with room; else back to the friends that are still where I come from, epoch + 1; else event `LeafFull` |
| Rejoining | host silent 8 s, or 100 ms after its goodbye, + 1.5 s x pets I last saw there | Hosting | keep the table alive, epoch + 1, with the friends that are still where I come from; but if another host of it has room for us, or I am alone and any is audible: knock there |
| Hosting | Knock or Sit for my nonce | Hosting | lowest free seat; a full table ignores it, and a stranger waits while the seats are kept for the other half |
| Hosting | known MAC with a new nonce | Hosting | that board restarted: clear its seat, seat it anew |
| Hosting | guest silent 2.5 s / 8 s | Hosting | Away / Empty (Held during a round, see Part B) |
| Hosting | Leave from a guest | Hosting | Empty at once (Held during a round) |
| Hosting | another host of the **same** table id | see below | |
| any | own pet dormant | Parting | |
| any | `leave()` | Parting | 3 goodbyes 60 ms apart |
| Parting | 250 ms, and every goodbye is out | Off | radio may stop; an `open()` meanwhile is remembered and runs now with a new nonce |

- **Giving up a knock** (every way from Joining or Rejoining to Looking, and Back) sends three Leaves and takes a
  **new nonce**, so a seat that was given meanwhile can neither pull me in nor keep me out. A board that had its
  own leaf returns to it, with epoch + 1, instead of the list, and its round and supper numbers go on.
- *Rank* = number of seats below mine that are Here **or Away**, not counting the old host and gone nonces.
- **Takeover**: epoch + 1, the old host's seat and all gone seats empty (Held during a round, see Part B), course,
  supper number and time left kept, round number = the newest it ever saw. Every guest gets a fresh 8 s but is
  **unconfirmed** until its first Sit. Each guest counts the silence from the last frame it heard itself. At 30 %
  loss the second in line can be 1.5 s ahead of the first (simulated: 2 of 1000 host losses), and then both take over;
  the lower seat wins as soon as they hear each other.
- Unconfirmed seats turn Away after 2.5 s and Empty after 8 s. Only confirmed Here seats count as guests heard,
  for the reward clock and for `everyoneActed()`. For a guest the one confirmed friend is its host, while it is heard.
- A new host starts no supper and no offer until every Here seat was heard once, or 1 s has passed. It then raises
  the round and supper number to the newest any guest reports. From a guest or a rival host a number counts only when
  it is at most 16 ahead, so one broken frame cannot make everything that the others know look newer. My own host may
  be further ahead: I can come back after a long evening.

### Two hosts of one table
Checked in this order when a host hears a rival TABLE of its own table id, not a goodbye:
1. It has no seat for me and for each guest that I hear: ignore it. A seat there that is still ours counts.
2. The rival lists my nonce and has a higher epoch, or the same epoch and a lower seat: sit down there at once.
3. Same epoch, lists me, higher seat: ignore it, it will come to me.
4. I took over less than 2.5 s ago: ignore it, so my guests have time to follow.
5. Heard twice within 3 s, at least 150 ms apart, else ignore it. From here on its round and supper numbers count.
6. **More guests heard wins, then a game that runs (Countdown, Playing) over results, and results over any other phase,
   then the higher epoch, then the lower nonce.** A friend that was out of range has closed its own copy of the round
   by itself, with a newer epoch: it must not end the game of the one that still plays. (Two equal nonces never meet: a
   frame with my own is dropped.) If the winner still has my seat I sit down there with my nonce: with a new one my own
   old seat could fill the table and keep me out. Else I move to Rejoining there, and if I hear guests of my own I say
   goodbye first and take a new nonce, so they follow without waiting 8 s.

**A half without room for all of us is no place to go.** A guest whose host is gone takes no notice of another host that
has too few seats for it and for the other guests of its half that it hears: the first in line takes over as usual, and
the halves meet once there is room. So with five boards or more two halves can last until somebody goes home. An old seat
of mine there changes nothing when a friend of mine has none. A friend that the other host lists as Here is no reason to
stay: it was faster and sits there. But its own last Knock or Sit counts for more than that list, and a friend that keeps
the other half itself may still come to us. Who would be alone goes for the last seat, at a half with room first; if
there is none, or it has no seat to keep, it goes back to the list and reads `the leaf is full`. A *host* without guests
stays where it is, with an empty leaf that others can find, until the other half has room.

**On the way to the other half** our own table stays as it is, with its phase and its deadline, while a friend of mine is
still there. If the other half turns out full, falls silent or does not hear me, I keep our table with that friend, with an epoch newer
than both. I say no Leave then: it would end my nonce for that friend too. In the worst case a late Knock of mine holds a
seat there for 8 s.

**Free seats are kept for the other half.** The halves need some time to meet, and a stranger that knocks meanwhile could
take a seat of theirs. So while a host hears the other half, and 2.5 s after its last frame or its goodbye, a stranger
gets no seat if the boards that are Here in that half need all the free ones. It waits 4 s at most (`kHoldSeatsMs`) and
then gets its seat, while it still knocks. Strangers share that time: one that comes right after another waits less. A board that sat at this table before, in any half that
this host heard, is no stranger. All this is no promise: who sits down before the two hosts hear each other has its seat,
and the lists are up to one beacon old, more when frames are lost. Simulated with a fifth board that joins within 3 s
after the halves hear each other: at most 6 of 100 runs part an old friend, instead of up to 75. Two groups that go to
the same host at once (six boards) can also be too many.

A board that restarts during a round can have two seats until the results are over, one of them Held for its points. Who
finds no other seat gets that one, and the points are gone: a friend counts for more.

Two people who both press Set leaf get two tables. Each sees `MOSS has a leaf too` and can press Join while alone.

### The list of leaves
Up to 4 entries, keyed by table id **and** host nonce, dropped after 3 s of silence. Only TABLE frames are listed.
When it is full, a stronger signal replaces the weakest, but a host of my own table always finds a place, or a
split table might never be noticed. Order: most guests first, other versions last.

**Consent, tested as an invariant:** no received frame opens the radio, seats this board at a table its player
did not choose, or starts a game its player did not accept. Automatic knocks go only to the table id the player
joined or set.

### Timers (in `party.h`, those of Part B in `party_round.h`, all wrap-safe)
| Constant | Value | Meaning |
|---|---|---|
| `kSendMs`, `kSendGapMs` | 200, 60 | beacon, shortest gap |
| `kAwayMs` | 2500 | mist; also: a guest or host counts as audible |
| `kQuietMs` | 5000 | my host may be replaced by a claimer |
| `kLostMs` | 8000 | let go; also covers the console `shot`, which stalls a board about 3.7 s |
| `kClaimMs`, `kClaimGapMs`, `kConfirmMs` | 100, 1500, 1000 | after a goodbye; per rank; wait of a new host |
| `kRivalMs` | 150 | a second host counts when it was heard twice, that far apart |
| `kHoldSeatsMs` | 4000 | a stranger waits that long while the other half needs the seats; shorter than `kJoinMs` |
| `kLobbyExpiryMs` | 3000 | list of leaves |
| `kJoinMs`, `kRingMs` | 5000, 1000 | give up knocking; ring of Joins |
| `kStallMs` | 500 | a longer gap between two steps is my own deafness |
| `kPartMs` | 250 | from `leave()` until the radio may stop, longer only when the loop stood still or a goodbye to other friends is still due |
| `kLoneHostMs`, `kLookMs`, `kIdleMs` | 180000, 60000, 300000 | go home |
| `kAutoSupperMs`, `kChoosingMs` | 60000, 20000 | supper starts by itself; extra wait while somebody chooses a game |
| `kSharedSupperMs` | 20000 | earns the reward |
| `kOfferMs`, `kCountdownMs`, `kRoundMs`, `kResultsMs` | 15000, 3000, 90000, 8000 | the phases of a round |
| `kProposalMs` | 5000 | a Play! that no host took up is forgotten |
| `kCancelMs` | 500 | a new host cancels no start that is closer |
| `kOnTimeMs`, `kLateMs` | 250, 5000 | start at the time of all; later at its own time; later still only watch |
| `kRestMs` | 30000 | a waiting game without a press ends as if left |

**Elapsed time is never negative.** A last-heard time may lie after `now`; `elapsed(now, since)` in `time_math.h`
returns 0 then. Plain `now - heard` is forbidden here: it would read as 49 days of silence.

**Stalls.** Each loop first takes all waiting frames, then checks timers. The ring holds about 16 frames and drops the
newest, so it covers only short stalls. After a gap above `kStallMs` every last-heard time therefore moves forward by
the gap, and a host counts its guests as unconfirmed until it hears them again. The frames that waited in the ring
are as old as their stamps say: they never move a last-heard time back, and one older than 2.5 s confirms nobody.

**Deadlines.** `left` counts from the moment the callback received the frame (`rxMs + left x 10`). For the same
(host nonce, phase, course, round, supper) a board keeps the earliest deadline it has computed, because delay can only
make a deadline look later than it is. Gather has no deadline on the air: each host runs the 60 s itself and starts
them again after a takeover.

### Supper rules in code
`supper.{h,cpp}` holds the course table (minimum, maximum by number of pets), `everyoneActed()`, the automatic
acts, the settlement clock and `cardText()`. Counted are seats that are Here and confirmed, have this supper's
number, are not in a game, and sat down at least 4 s ago; after a takeover the 4 s count from the first Sit the
new host hears. Automatic acts: bring the own favourite, serve the next unserved seat clockwise, thank with Glow.
With everyone idle each pet then serves its neighbour, so all are served. Each board clears its own brought,
thanks and served bits when a new supper number starts at Hello. When a seat's nonce changes, every board drops
that seat's bit from every served mask, so a newcomer in an old seat gets its own plate. If the host's loop stands
still for more than about 5 s, its guests are no longer confirmed, and the course can end before all of them have
acted; their pets then act by themselves.

## HAL API and threading
New `src/hal/net_party.cpp`, declared in `net.h`:

```cpp
enum class PartyLink : uint8_t { Off, Starting, Ready, Failed };
struct PartyFrame { uint8_t mac[6]; uint8_t len; int8_t rssi; uint32_t rxMs; uint8_t data[250]; };
struct PartyStats { uint32_t sent, sendFailed, received, dropped, foreign; };

bool startParty();                      // CAS Idle -> Party; false: the radio is taken (a sync is told to stop)
PartyLink pollParty(uint32_t now);      // call every loop; finishes the start
bool partySend(const uint8_t* data, size_t len);
bool partyReceive(PartyFrame& out);     // false: nothing waiting
void stopParty();                       // no-op unless State::Party; radio off, then Idle
void partyMac(uint8_t out[6]);
PartyStats partyStats();                // a snapshot
bool startSync();                       // was void: true = a sync runs now; false = no network saved, or the radio is taken
bool syncOwed();                        // a sync was cancelled for a party and has not run since
```

**Start** (loop thread; `WiFi.mode()` blocks for the driver start, so the UI draws `listening...` one loop earlier):
1. CAS `Idle -> Party`.
2. Remember `WiFi.getSleep()`, then `WiFi.setSleep(WIFI_PS_NONE)`, then `WiFi.mode(WIFI_STA)`. No connect.
3. Poll `WiFi.STA.started()`, at most 2 s.
4. `esp_wifi_set_channel(1, WIFI_SECOND_CHAN_NONE)`, `esp_now_init()`, receive callback, broadcast peer with
   channel 0 ("current") and `encrypt = false`.
5. Empty the ring, then `g_accept = true` (release). State Ready. Only now does the UI draw the nonce and `open()`.

**Stop**, in reverse: `g_accept = false`, unregister, `esp_now_deinit()`, `radioOff()`, restore the sleep mode,
store `Idle` with release **last**. Any failed step on the way up runs the same stop and reports Failed. If the
WiFi start itself failed, `WiFi.mode(WIFI_STA)` is tried once more; if that fails too the driver keeps its memory
(see Facts) and the free and largest heap block are logged. `esp_wifi_deinit()` is not called behind the core's
back.

**Receive callback** (WiFi task, core 0): return unless `g_accept` (acquire); count and drop anything that is
too long or does not start with `PbG`; copy MAC, length, RSSI, `millis()` and data into the next free slot of a
static `SpscRing<PartyFrame, 16>` (about 4.2 KB); publish with a release store. Ring full: drop the new frame
and count it. No heap, no logging, no `volatile`. The producer index is never reset, so a callback that is
still running during `stopParty()` can only leave one stale frame, which step 5 of the next start throws away.

**Shared between the threads**: the ring (`spsc_ring.h`, in `pet_core`, native tests), `g_accept`, and the three
receive counters as relaxed `std::atomic<uint32_t>`. `sent` and `sendFailed` belong to the loop alone.

**Making a sync give way.** `startParty()` during `State::Syncing` sets `g_syncCancel` and returns false. The sync
task checks it in the scan (now started asynchronously and polled), in the join loop, between NTP hosts and while
waiting for an answer. Cancelled, it turns the radio off, wipes its password copy and stores `Idle` directly: no
`Failed`, so no error message. A hidden network gets the same 12 s as before, because the cancel ends that wait too.
One name lookup cannot be interrupted; it is the longest wait left and is not measured. With two dead DNS servers it
may take longer than the 25 s that a party waits. `netStep()` starts an owed sync after the party. While a party
asks for the radio no sync starts: each request holds it for another second. The name lookup test becomes `hostByName(...) != 1`.

**Flash writes.** The routine save every 10 minutes may fall into a party. It stalls the loop up to about 90 ms; a
frame or two is lost and the next snapshot repairs it.

## Radio ownership
- `net::State` gains **`Party`** at the end. It is entered and left only by `startParty()` / `stopParty()`.
  Sync and portal keep their CAS from Idle, so they simply fail while a party is up. Settings, Sync now sets
  `syncRequested` only when `startSync()` returned true, and shows `WiFi busy, try again` otherwise.
- `busy()` keeps its meaning. The console's `ntp` prints `ntp: busy` when `startSync()` returns false.
- **`partyStep()` is called in `netStep()` after the portal guard and before the Done / Failed / resync part, and
  does not return early.** A boot sync's result is still acknowledged, and a waiting party then takes the free
  radio before the daily resync can.
- **Scene guard**: an open session requires `Scene::Party`, or a game scene that this party started. Any other
  way out (console `go`, `do`, a send-off, a restore) runs a normal `leave()`. The radio goes off after 250 ms, or when the
  last goodbye is out.
  The list of games is therefore drawn **inside** `Scene::Party`, never as `Scene::PlayPick`.
- A rejected alternative: keeping the radio on to discover friends in the background. It would break "the radio
  is off except during ..." for a small gain.

## UI modules
| File | New? | Content | Lines (goal) |
|---|---|---|---|
| `lib/pet_core/src/party_wire.{h,cpp}` | new | structs, encode, decode, all checks | 300 |
| `lib/pet_core/src/spsc_ring.h` | new | ring | 50 |
| `lib/pet_core/src/party.{h,cpp}` | new | `Party`: which frames count, the clock, sending | 450 |
| `lib/pet_core/src/party_guest.cpp` | new | guest side: knocking, sitting, following a new host | 250 |
| `lib/pet_core/src/party_host.cpp` | new | host side: seats, takeover, two hosts, phases | 300 |
| `lib/pet_core/src/party_news.{h,cpp}` | new | the events, from what changed at the table | 150 |
| `lib/pet_core/src/party_lists.{h,cpp}` | new | recent senders with loss counters; list of leaves | 200 |
| `lib/pet_core/src/party_air.{h,cpp}` | new | `FakeAir` (loss, duplicates, delay, stalls, cut links) | 150 |
| `lib/pet_core/src/supper.{h,cpp}` | new | courses, automatic acts, settlement | 300 |
| `lib/pet_core/src/party_text.{h,cpp}` | new | every string above, so tests can measure them | 200 |
| `lib/pet_core/src/party_friend.{h,cpp}` | new | the scripted friend | 150 |
| `lib/pet_core/src/pals.{h,cpp}` | new | the stored day stamp | 40 |
| `lib/pet_core/src/known_friends.{h,cpp}`, `supper_company.{h,cpp}`, `keepsake.{h,cpp}` | new | the stored friends; who ate with my pet; what a new friend brings | 220 |
| `src/hal/net_party.cpp` | new | above | 200 |
| `src/hal/save.{h,cpp}` | | `loadPals()`, `storePals()` | +20 |
| `src/ui/scene_party.cpp` | new | open, `partyStep()`, passes the keys on, the picture (reward and leaving: `friend_visit`) | 400 |
| `src/ui/party_view.cpp` | new | layouts, palettes, pets around the leaf | 350 |
| `src/ui/party_supper_view.cpp` | new | dishes, bubbles, finale, card | 250 |
| `src/ui/console_party.cpp` | new | console family below | 200 |
| `ui_internal.h` | | `Scene::Party`, `kItFriends`, traits `{62, false, true}`, the text `grewUp` in `AppContext` (`party_ui.h` holds the two accessors `partyRadio()` and `friendVisit()`) | +25 |
| `scenes_care.cpp`, `motion_net.cpp`, `scenes_status.cpp`, `scenes_setup.cpp` | | menu item and quiet menu, the step call, sync row | +5 to +15 each |
| `app.cpp` | | dispatch; a party wakes a dark screen like the portal; `stepSimulation()` holds the growing-up animation back; LEFT fix | +20 |
| `pet.h`, `pet_life.cpp`, `pet_sim.cpp`, `time_math.h` | | `canVisit()`, `dayKey()`, `supper()`, `keepCompany()`, `elapsed()` | +40 |

- 62 ms per frame (16 fps): smooth enough for hops, at two thirds of a game's frame rate.
- `Pet::keepCompany(bool)` is a runtime flag, not saved. While set, `updateSleep()` starts neither Nap nor
  Bedtime, `updateCalls()` does not age calls. Clearing it sets `stayUp_`, which the next minute by day forgets.
  The UI sets it every loop from what is on screen, so it can never be left on.
- `grewUp`: when the pet grows up, its message ("grew into ...!") is written into this text. While a party is open that is all;
  after it, when no other message is on the screen, `Anim::Evolve` starts and this one is shown. `c.anim` is never started
  inside the party.
- **LEFT fix** (an existing bug, own commit): the swallow flag is gone. Home says that it used the hold as a nuzzle
  (`InputGestures::useHold()`), and only then its release is not a tap as well. In `Scene::Party` LEFT and RIGHT act on Down, MIDDLE on Short.
- Cosmetic randomness comes from `esp_random()` or the session's own generator, never from `PetState::rngState`.
- The UI reads one `PartyView` (seats in order, own seat, phase, course, time left) and a fixed queue of 8 session
  events, plus the one-slot supper news. It never touches frames.
- Static memory budget for ring, visit and session: 10 KB.

## Console commands
All refuse politely when they make no sense. `tools/drive.py` keeps working unchanged.

| Command | Effect |
|---|---|
| `party sim <1-3> [loss %] [air]` / `sim off` | arms 1-3 **virtual friends** for the next visit, the radio stays off / back to the real radio |
| ... with `air` | the same friends, but the real radio also runs and sends, for heat, heap and frame-time checks |
| `party open` / `set` / `join` / `supper` / `leave` | as the menu item and the keys; `open` wakes the screen |
| `party skip` | ends the current course of a supper, or the wait for one |
| `party friend <n> back` / `leave` / `mute <s>` | that friend returns / leaves / goes silent: mist, then lost, then back |
| `party friend <n> sick` / `grow` / `stage <1-10>` / `name <letters or ->` | changes its card (`-` = unnamed). A virtual Pebbling takes Echo Glow off the list, as a real one does |
| `party friend <n> old` / `rules` | it speaks another wire version / has other game rules |
| `party table full` / `two` / `four` | extra leaves that only beacon, to see the list and `the leaf is full` |
| `party radio busy` / `fail` / `ok` | the next start behaves as if the radio were taken / broken |
| `party hostgone` | the current host falls silent, to watch the handover |
| `party stamp clear`, `party pay off` / `on` | supper allowed again today / no reward, no stamp and no keepsake for a supper while testing. Games pay as always |
| `party friends clear` | every friend is new again. `party stat` says how many are known |
| `party stat` | mode, seat, epoch, phase, members with RSSI and loss %, the round with every player's points, frame counters, free and largest heap block, minutes until the pet's next day |
| `party offer <game>` / `yes` / `no` | asks for a game as the list does / answers the invitation of a friend. The names: `leaves`, `echo`, `lift`, `dance`, `drip`, `skip`, `lamb` |
| `party friend <n> offer <game>` / `play` / `watch` | that friend asks for a game / says Play! or Watch to the next invitations |
| `party skill <n> <0-100>` | how well that friend plays. At first 60, 40 and 75: with the same skill two friends would play alike |

**The virtual friend is not a mock-up.** Each one is a full `pet::Party` with its own card and a small script
(waits 1-3 s, then presses keys), connected through `FakeAir`. If the player sets no leaf, the first friend sets one after
3 to 6 s, so both ways in can be tried. As the host it starts its first supper by itself, 8 to 11 s after the last change
at its leaf (a friend that comes or goes, a new phase). The three are MOSS (Cobble), FERN (Pebblit) and WWWWWWWW
(Puddingstone, the widest name). They are allocated once by `party sim` and freed by `party sim off`; nothing is
allocated per frame.

**Loss** is counted per sender from gaps in `seq`: received and missed frames, in `party_lists`.

## Persistence
- **No save schema change.** `kSaveSchema` stays 14. An older firmware still reads the pet, and restoring a
  backup is unaffected. Nothing about the feature belongs in `PetState`.
- One new NVS blob, key `pals` in namespace `pebblit`: `{version u8 = 1, reserved u8 = 0, supperKey u32}`, 6
  bytes, through `bool save::loadPals(pet::Pals&)` and `bool save::storePals(const pet::Pals&)`. Append-only, as
  Feature 6 asks of every NVS format: a blob of up to 64 bytes is read and its tail ignored. A blob that does not
  decode counts as "no supper yet". An older firmware writes back 6 bytes, so anything larger gets a key of its own.
- A second one, key `friends`: `{version u8 = 1, count u8, 8 x MAC}`, 50 bytes, free places 0 (`known_friends`). Append-only
  too, up to 128 bytes are read. One that does not decode knows nobody. **Reset pet** and the console's `reset` erase it,
  and so does a start that finds no readable pet, since its souvenirs are gone; a Send-off keeps it, as the souvenirs stay, too. It is in no backup.
- `supperKey = dayKey() = (tick / 1440) ^ motifSeed`, with 0 mapped to 0xFFFFFFFF, which no neighbouring day has. It
  follows the pet's own day, so a wrong clock changes nothing, and a new pet starts fresh.
- Order: write the stamp, then pay, then write the new friend, then give the souvenir, then save the pet at once. If the
  stamp cannot be written there is no reward now and the next supper tries again. Power lost in between costs the rewards
  at worst, never pays twice; a keepsake that is lost that way does not come again.
- Restoring an old backup can bring an earlier day back and with it one more supper. Accepted; Dew's daily cap behaves the
  same way. It can also take a keepsake away while its friend stays known. Accepted.

---

# Part B — Games together
Built after Part A is finished. Part A sends the fields already (as zeros) and ignores them.

## How it plays
Everyone plays **the same round at the same time on their own board**, and the scores add up to a shared goal.
Only scores travel; a lost link can never disturb a running game. All seven games work this way with their rules
unchanged.

| Step | Strip or box | Keys |
|---|---|---|
| anybody presses Play | the list of games, drawn inside `Scene::Party` | Up / Play / Down |
| proposer waits | `asking friends...` | - |
| the others are asked, 15 s | `MOSS: Lamb Crossing?` | Watch / Play! / - |
| answered | `waiting for MOSS` | Wave / - / Glow |
| fewer than two players | `maybe later` | back to the leaf |
| my Play! reached the host too late | `next game is yours`, in the strip | as whoever watches: the countdown, then the live card |
| countdown, 3 s | `Lamb Crossing in 3` | - |
| the game | the game itself; the strip shows friends and the goal | the game's keys |
| finished or watching | live result card | Wave / - / Glow |
| result | see below, 8 s | Again / Leaf / - |

- Hold MIDDLE in the list of games goes back to the leaf, not Home.
- **No answer means Watch.** Nobody is ever pulled into a game. The 400 ms rule for changing keys applies.
- `canPlay()` is checked when proposing, when answering and again at the start. Too tired: the pet stays at the leaf
  with `too sleepy - will watch`.
- Echo is missing from the list while any Pebbling is present, as in solo play. If any player is a Pebbling, River
  Dance uses its slow tempo for all, so everyone has the same notes (flag bit 1).
- A game cannot be proposed during a supper, and a supper cannot start during a game.
- Boards with different game rules: `games need an update`. The supper still works.
- **A friend still playing after the 90 s cap is busy**: it is not asked again (counts as Watch), is not waited
  for at a supper, and no automatic supper starts until it is done.

**Goal** = the solo win line x number of players: 2 leaves, 5 glows, 12 lifts, 6 steps, 10 drips, 6 skips, 2
crossings each. It counts everyone in `players` who started and is still there. Whoever leaves or is lost keeps their
points in the sum (seat state Held) and no longer raises the goal, so leaving never hurts the others. If a lost
player returns before the results, its share counts again. For that a board keeps saying its own result until it hears
of another round, also when its own copy of the table is through with this one.

**Strip during a game**: one chip per player (160 / n px) with the seat colour, short name and score, and a 2 px goal
bar at y 10-11. It replaces `statusStrip()` through one hook at its top, so the seven draw functions stay
as they are.

**Result card**: title at y 14, one row per player from y 25 in table order, never sorted by score. A row says the
score, `...` (still playing), `rested` (left the game) or `in the mist`; a sparkle marks a personal best. Then the
goal bar, `together 31 skips`, and `what a team!` or `a lovely round!`. There is no loser's text. Whoever finishes when the
card is up already, or gone, reads `you made 12!`, or `you made 12! new best!`, in the strip, and a game that ended after 30 s without a press says `rested`. Units: leaves,
glows, lifts, steps, drips, skips, crossings, all in `party_text`.

## Round rules
| Phase | Ends when | Then |
|---|---|---|
| Gather | host accepts a proposal | new round number, seed and proposer; Offer |
| Offer | everyone who is Here and not busy answered, or 15 s | 2 or more ready: Countdown, `players` fixed; else Gather |
| Countdown | 3 s; fewer than two players left: Gather | Playing |
| Playing | no seat in `players` is ready or playing for **this** round, or 90 s after the start | Results |
| Results | 8 s, or Again | Gather, or a new Offer of the same game |

- **Who is waited for**: a player that only watches, is done, left, was lost (Away over 8 s, so Held) or never
  started is finished. It never holds the others until the cap.
- **Proposals**: the proposer writes game + 1 in Live byte 8 and the round number **at the moment of the press**
  in byte 5. The host accepts only if phase is Gather, that number is still the table's, the game is in every Here
  seat's mask and its state is 0. The proposer clears byte 8 when the phase leaves Gather, the round number
  changes, or after 5 s. So an old press never opens a game later, and never twice.
- **Start**: `gameRng` is seeded from the table's seed, then the existing `startGameScene()` runs with the common
  start time. For Three Leaves and Echo Glow each board mixes its seat number into the seed: same difficulty, own
  answers, so the fastest player cannot give the others the solution. A board that hears of the start late joins
  up to 5 s late with its own start time; later it watches. When the round is over `gameRng` is reseeded from
  `esp_random()`.
- A started round is remembered as (round, seed), so nothing that arrives can start it twice, and a new host that
  reuses a number still gets a real new round.
- **Paying** stays in the one existing `gameResult()` call, which pays every player exactly as in solo play, with
  Energy, bests, favourite and perks. No bonus for playing together, so there is nothing to farm.
  `finishGameOutcome()` is split into `payGame()` and `showSoloResult()` (Home, toast, animation); a party calls only
  the first and then shows its card. `startGameScene()` gets a `slowDance` parameter, by default the own stage's rule.
- Hold MIDDLE leaves the game as today, unpaid, back to the leaf. The host's board keeps hosting either way.
- Leaves, Echo and Skip can wait forever for a press. In a party, 30 s without one ends them as if left.
- **Held seats**: while a round runs (Countdown to Results), a player who says Leave or is lost becomes Held
  instead of Empty, with its last score. The seat is not given to a newcomer until Results ends. A board that
  restarts gets the lowest Empty seat, and only if there is none its own Held seat, whose points are then gone. A board
  that comes back with a new nonce but still speaks of this round (it kept the other half of a split table) gets its
  Held seat and stays a player.
  While it sits on another seat, an old frame of its last visit does not wake the Held one: the table would name one
  board twice, and everybody would drop it.
- **Host lost**: a new host decides by time. If the start time has passed, or any guest plays this round, it
  carries on in Playing with the remaining cap. Only a start that is still ahead by more than 0.5 s is cancelled
  (closer, some would not hear of it in time), and so is an Offer. It decides once, when it takes over, by what it has
  heard so far. **Known limit:** on a bad link the next in line can miss the whole countdown of a host that is unplugged
  just then. It cancels the offer that it knows, while others already play. They play to the end and are paid, but no
  card shows their points together.
- The link is lost mid-game: the game goes on, is paid, and then shows `lost sight of MOSS`.
- Still playing at 90 s: the card shows `...` and the player finishes and is paid normally.
- Received scores are clamped to 3, 9, 50, 12, 60, 15, 20 (Leaves, Echo, Lift, Dance, Drip, Skip, Lamb). They are
  only shown, never stored.
- Lamb, like Lift and Drip, swallows held buttons at its end, because a round can end while MIDDLE is down.

## Files and tests for Part B
`lib/pet_core/src/party_round.{h,cpp}` (rules above), `lib/pet_games/src/round_bot.{h,cpp}` (virtual friends that
really play, with a skill of 0-100), `friend_visit` (starts and ends my game), `kGamesRev` in
`pet_games.h` (raise it whenever a rule or the order of random draws changes), one hook in `chrome.cpp`, and in
`scenes_games.cpp` the split above plus `playItems(mask)` and the list drawing made available to the party.

Tests: one seed = one round for each of the seven games, with different start times (including 0xFFFFF000), frame
jitter and stalls; seat-mixed answers differ in Leaves and Echo; every phase ending; two guests proposing at once,
supper and Play at once, everyone declining, a lost clearing frame; a player that only watches never causes the
cap; leaver and lost player keep their points, a returning one its share; a newcomer in a Held or old seat is no
player; host lost 2.9, 1.0 and 0.1 s before the start and during it, by goodbye and by unplugging; no board loses the
table when a proposer leaves during its own Offer, or a host that proposed is unplugged in Playing; a claimer one
round behind; 4 s stall at the start; a board restarting mid-round; round number wrapping past 255; goal arithmetic;
"no frame starts a game without a local Play!" under random frames; each round paid exactly once or not at all.

---

## Threats and residual risks
Anyone nearby with an ESP32 can read these frames and send forged ones. The design makes that boring:
- **What can be read**: a name of up to 8 letters, the pet's form and glow, scores. No network names, passwords,
  owner data or save data. The MAC is visible from any WiFi device anyway.
- **What forged frames can do**: show a fake friend, fill seats, fake a goodbye, end or split a party, or give the pet
  **at most one supper reward a day and one cup of tea per supper** (a fake friend is enough company to earn
  the supper). Going home and setting a new leaf is always possible.
- **What they cannot do**: name an amount, pay anything a second time that day, wake a pet from deep sleep, start a
  game, open the radio, or write anything they chose to flash. Amounts, limits and timing of rewards are all local.
- **Damaged or hostile data**: every field is checked in one pure decoder that is fuzzed in the tests. The names
  pass the same letters-only rule as the save. There is no word filter.
- **Floods**: the ring drops when full and at most 16 frames are decoded per loop. A flood of new senders can push
  the oldest strangers out of the sender list, never the pets at the table.
- **Open invitation**: a stranger with a Pebblit in range can sit down. Range is a few rooms, and it is a pet
  toy; Assumption 3 covers this.
- **Measured since then** (bare ESP32-S3 boards on one desk, docs/hw_findings.md): loss, the time WiFi needs to start and to
  stop, the heap. **Still unmeasured**: range, behaviour next to busy WiFi on channel 1, frame time with four pets and the
  radio at the same time, heat with the receiver always on.

## Tests
New directory `firmware/test/test_party/`, run by `pio test -e native` on the PC only. The suite holds whole tables of boards
and needs 48 KB more RAM than the board has, so `platformio.ini` leaves it out of `pio test -e ttgo`.

| Suite | Must show |
|---|---|
| wire | golden bytes of one TABLE and one SEAT; sizes 176 / 248 / 49; every field at and beyond its limits; 1 million random and damaged frames, with **every** field of an accepted frame asserted in range; longer frames accepted; other versions recognised; unknown stage and game bits accepted; a name of spaces is unnamed |
| ring | order, full, empty, index wrap; a producer and a consumer thread on the PC, and on the board with the tasks pinned to core 0 and core 1 |
| senders | duplicates, wrap of `seq`, own echo, gone nonce, two MACs with one nonce, restarted board, list full; loss % counted |
| session | 2, 3, 4 boards seated at 0 / 30 / 60 % loss with duplicates, reordering and stamps up to 100 ms ahead; fifth guest at a full table; no answer; Back racing a seat; both press Set leaf; both press Join; a ring of three Joins; a third board joins one of two leaves; Join while the host goes home |
| leaving | guest leaves (never a ghost), guest cut, guest back, guest restarted; host goodbye, host cut and back, host back as a guest, host leaves while the lowest guest is Away (one takeover); two losses in a row; everybody but one gone; `open()` during Parting |
| links | guest deaf, host deaf, guest never heard: at most one takeover and the right end state; a displaced guest at a full table goes to the list; 4 s and 10 s stalls of guest and host, nobody shown in mist by the stalled board after 4 s; replayed frames; clock starting at 0xFFFFF000 |
| consent | random valid frames never seat an idle board or start a game |
| supper | every course ends at minimum, maximum and by automatic acts, for 2, 3 and 4 pets; nobody unserved; arrival in each course and each second of Serve; friends vanishing in each course down to one pet; handover in each course; a claimer one supper behind; a new friend in an old seat gets a plate; 6-7.9 s deaf over every course boundary; automatic start; second supper |
| reward | paid once at the card, on leaving, on loss, on a table change; not under 20 s, not alone, not dormant, not when the stamp fails; once per day across a restart; Dew cap; stamp written first |
| rules | `keepCompany()` across 19:00 in each phase and after; no nap at Energy 0; calls do not age; tea only when sick, not dormant and without tea; `canVisit()` for a Dewstone; `dayKey()` never 0; `elapsed()` never negative |
| text | every string fits its place with 8-letter names; keys at most 8 characters; every string has a console command that shows it (table in the test) |
| contracts | the existing 11 stay green unchanged; new `contract_supper`: a pet that stays well without visits stays well with one supper a day, and gets no new unanswered call (8 play styles, 40 seeds, whole visits after the day's care), and Dew stays within 16 a day |

The simulated link must drop, duplicate, delay, stall one board **and** cut single directions, with a seed printed on
failure. The prototype's cases above are the first native tests.

**On one board** (screenshots with `drive.py`): each screen with 1, 2 and 3 virtual friends and each command
above; `perf` in the supper at most 85 % busy with `party sim 3 air`; heap with that at most 15 KB under the heap
with the phone portal open; 20 x open and leave with the real radio, free heap back within 2 KB; the longest loop
at open and leave noted in docs/hw_findings.md; `ntp`, `portal`, `go home` and `do bed` during a party; opening
Friends during the boot sync with a saved network that is out of range; `party open` with the screen off; Play,
then the list open for 40 s: the party is still there; growing up at the leaf plays on Home; a supper across 19:00
(`time`); 30 minutes as host with `temp` logged and compared with the one-hour log.

**On two boards** (docs/smoke_test.md, continuing after the last row):

| Check | Expect |
|---|---|
| both open Friends, one sets a leaf | the other lists it within 1 s; Join seats it; both see both pets |
| a whole supper | same course on both, picks and serves visible within about half a second |
| `save` ten times during a supper | nobody in the mist |
| unplug the guest | mist, then `lost sight of ...`; back at the leaf after power-up and Join, no second reward |
| unplug the host | about 8 s later the guest keeps the leaf |
| **three boards**: the host goes home | within about a second one guest keeps the leaf, the third stays |
| second supper the same day | `happy all over again`, `stat` unchanged |
| walk away with one board | note RSSI and loss from `party stat` in docs/hw_findings.md |
| `party stat` after 60 s | fewer than 1 % dropped by the ring |

**A plain ESP32 can stand in for a second Pebblit.** A sketch, `peer_test/`, next to `board_test/`, runs `pet_core`,
`net.cpp`, `net_creds.cpp` and `net_party.cpp` (not `net_portal.cpp`) with one scripted friend, no display, and the
`party` commands on its serial port. One build per chip: `esp32dev`, and `esp32-s3-devkitc-1` with 4 MB flash and USB
serial for small ESP32-S3 boards. It proves the radio, not the screens.
Flashing any board stays a separate step that needs the user's go-ahead.

## Phases
1. **Pure core**: wire, ring, session, pet rules, supper, texts, `FakeAir`, all native tests. Test first, no hardware.
2. **Radio**: `net_party.cpp`, the sync that gives way, the stamp, `peer_test/`.
3. **Dinner on the board**: screens, console, virtual friends, one-board checks, manual. *The dinner ships here.*
   If stand-in boards are at hand, the two-board table (three boards for the handover) belongs to this phase;
   otherwise it is marked "radio untested between boards" in HANDOFF.md until that table has been done.
4. **Games together** (Part B), limits in Lift and Dance: at least 24 fps and at most 90 % busy with
   `party sim 3 air`. If they fail, the CPU runs at 160 MHz while a party game is open (the bus clocks do not
   change).

## Docs to update
- `MANUAL.md` and its twin `docs/manual/manual.html`, then the PDF, which must stay at 16 pages: Friends in the
  menu, the supper, games together, "nobody leaves home", the pet's own day.
- `HANDOFF.md`: spec link, files, console family, `pals` key, test count, radio states.
- `docs/clean_code.md`: `net_party` in the list of HAL modules. `PLAN.md`: lines 1081 and 1152, the shelved visits.
- `docs/smoke_test.md`, `docs/hw_findings.md` (range, loss, heap, block times, heat), `docs/world_bible.md` (the leaf
  supper).
- `docs/originality.md`: a comparison, not only a log row. What others do: visiting pets, gift exchange, linked
  battles and races, marriage and breeding, friend lists. What the leaf supper does: 2-4 pets at one host-kept
  table, nobody can feed themselves, no gifts or stock change hands, one shared goal in games, no meeting history,
  no connector pictures.
- `README`/help text of the console, and the comment at the top of `net.h` ("the radio is on only during ...").

## Assumptions for the user to confirm
Each can be overturned without rebuilding the rest. Answered on 2026-12-25: 3 stays for now, 11 was turned down.
1. **At most 4 pets.** 5 and 6 need a constant, two finished layouts and a different games strip.
2. **If the host leaves, the party goes on** under another board.
3. **Anyone in range may join** a leaf without the host's approval. *Confirmed for now.*
4. **One reward per day of the pet's own life** (1440 lived minutes), the same for any number of friends.
5. **The supper does not fill the pet** and uses nothing from the pantry.
6. **Games are co-operative**, without a winner, and pay exactly what solo play pays.
7. **The pet keeps company**: it stays up past bedtime, does not doze off and does not collect missed calls while the
   Friends screen is open.
8. **The supper starts by itself after 60 s** and pets act by themselves after 7 s.
9. **All boards need the same party version**; an older one is told so.
10. **Names are visible** to anyone nearby with an ESP32 while Friends is open.
11. ~~A sleeping pet may be woken for a visit: the quiet menu shows Friends and asks first.~~ *Turned down: a sleeping pet has
    no Friends in its menu.*
12. **Opening Friends cancels a running time sync**; it runs again after the party.
13. **In Three Leaves and Echo Glow everyone has their own answers**, so a fast friend cannot give them away.

## Later
- 5 and 6 pets. The layouts are rendered: 5 = sides at x 0 and 120 (y 82), far row x 20, 100; 6 = the same sides, far
  row x 6, 60, 114. The wire format already allows it.
- A friend book: who came, how often, their glow, as a Status page. It needs an NVS key of its own.
- ~~A small keepsake for the first supper with a new friend.~~ *Built on 2027-01-02 with the souvenirs there are.* One of its
  own would need art; six souvenir bits are free.
- The mood light: breathing while a leaf waits, the finale's lights in turn.
- Longer v2 frames, if a table ever needs more than 250 bytes.

## As built (2026-12-24)
### Different from the plan, or decided on the way
**Session and radio**
- **Rule 6 of "Two hosts of one table" is new.** A friend that finished a round out of range came back with a newer epoch and
  ended the round of the friend that still played. Now a running game counts before results, results before any other
  phase, and only then the epoch.
- **Whoever was out of range brings its points back.** A board says its result until it hears of another round. A player that
  kept the other half of a split table gets its Held seat back and stays a player.
- **A new host does not cancel a start that is closer than 0.5 s**, because some boards would not hear of it in time.
- A number of a round or a supper counts only when it is at most 16 ahead, and that of a rival host only after it was heard
  twice. Before, one wrong frame could keep a whole table from eating. The own host may be further ahead.
- The round and supper numbers of an own leaf go on after a Join that came to nothing: a friend may have seen them already.
- A guest whose host said goodbye waits 100 ms and its turn before it keeps the table, not 8 s.
- At most 16 frames are taken out of the ring per loop, so a flood cannot hold up the screen.
- An owed or daily time sync is held off while Friends asks for the radio or uses it.

**Screen**
- The two counts for going home by itself begin when the board can listen, and the three minutes of a host at its Set leaf.
  A board that never gets the radio goes Home after 60 s and says why.
- The strip of the pages of a round (invitation, countdown, card) is the usual status strip.
- **Again is hidden** when nobody else is free to play, and a newcomer on the seat of the friend that asked is not named as the
  one who asks.
- The messages of a knock keep line 2 of the page and give way as soon as a key means something else.
- Growing up is celebrated on Home in this order: goodbye, growing up, a found souvenir. Only the last souvenir of a visit is
  told: one for growing up and a keepsake are both there, but one of them without a word.

**Files.** More and smaller ones than the table under "UI modules". New besides it, in `pet_core`: `party_page` (words and keys
around the leaf), `party_life` (when a press counts, going home by itself), `party_moves`, `party_layout`, `party_command`,
`party_crowd` (the virtual friends as a group), `party_round`, `supper_show`, `supper_pay`, `round_show`, `name_rules.h`,
`glow_motif.h` (which colour of its glow pattern a pet shows at a given time); in `pet_games`: `round_bot`, `round_player`,
`crowd_player`, `points.h`, `result_text`; in `src/ui`: `party_board` (what a visit asks of the board), `party_radio` (radio
or virtual friends), `party_round_view`, `party_ui.h`, `party_view_parts.h`. All that joins these is `friend_visit` in
`pet_core`: one visit from the menu item until the way home. The tests play whole evenings with it (`friends_scene.h`). No new source file is above 380 lines. `app.cpp` grew from
395 to 435 lines and `scenes_setup.cpp` from 362 to 388. The longest new test file is `test_page.cpp` with 466: one flat list of pages.

**Console and benches**
- `party sim <1-3>` takes a loss and `air` in one command. The commands for games came with Part B: `party offer`, `yes`, `no`,
  `skill`, `party friend <n> offer|play|watch`.
- `peer_test/` is a friend that comes to the leaf, eats and plays, and a bench for the radio. **`headless/` was not in the plan:** the
  whole firmware on a bare ESP32-S3, where the console presses the keys and sends the screens. The pictures of the supper and
  the games come from it.
- No new art was drawn.

### Measured
On bare ESP32-S3 boards on one desk; all figures and how they were taken are in docs/hw_findings.md.
- Radio on 15 ms (the first time after a boot up to 62 ms), off 9 ms, about 42 KB of heap while it is on.
- A new host 100 ms after a goodbye, 7.9 s after the old one fell silent. The courses of a supper began on three boards within
  45 ms.
- Shared games at 80 MHz: 25.0 fps. Lift and Dance are 84 to 86 % busy with three boards, and 88 to 89 % with
  `party sim 3 air`, four pets and the radio together. The limits of phase 4 (24 fps, 90 % busy) are kept, Dance only just.
  The 160 MHz fallback was not built.
- The supper with `party sim 3 air`: at most 84.5 % busy. The limit is 85 %.
- The checks of "On one board" and "On two boards" under "Tests" were done on the bench boards, but for those listed under
  "Not tested". Their results are in docs/hw_findings.md, "Checks of the friend visits".

### Known limits
- **R-4, a round can lose its common card.** On a bad link the next in line can miss the whole countdown of a host that is
  unplugged just then, and cancels the offer that it knows, while others already play. They play to the end and are paid, but
  see no card together (see "Host lost" under "Round rules").
- **Bursts of heavy loss happen** and their cause is not known. The session survives them as mist, or as `lost sight of ...`.
- Two boards can show different dishes on the same plate after a lost frame.
- A celebration of growing up that waits for Home is lost in a power cut. The form, the dew and the souvenir are saved.
- When the day stamp cannot be stored, the card says `what a lovely evening` and nothing is paid.
- Anyone in range may sit down, and forged frames can do what "Threats and residual risks" lists. Besides the name, form, glow
  and scores named there, the frames also tell the favourite food, the Sniffles, and what the pet does at the leaf.
- **One bare S3 board restarted four times** in two nights (interrupt watchdog of core 1, twice seen waiting for the chip's system
  timer). It looks like a fault of that board; docs/hw_findings.md has the traces. The Pebblit's ESP32 has no such timer.

### Not tested
- ESP-NOW on the Pebblit's own ESP32, and any screen of a visit on its display. So the four seat colours were never seen on
  the panel, and the frame time is that of another chip.
- Range and walls: "a few rooms" under "Threats" is an assumption.
- Four real boards. Four pets were only seen with virtual friends and in the tests.
- Heat with the receiver always on.
- A time sync that has reached its network when a visit cancels it, and how long the lookup of a time server can block. Only a
  sync that was still looking for its network was cancelled.
- `temp` during a visit: the bench boards have no sensor for it. Walking away with a board, to see the signal fade.
- How the celebration of a growth looks at Home after a visit. The pet did grow at the leaf, and went Home in its new form.
- The assumptions above are still the user's to confirm.

## Review amendments
78 findings, all checked against the source, the installed core or the prototype. "Applied" means the text above
now says so; "in part" names what was not taken over. Lens: P = protocol and security, H = ESP32 and radio, U =
player rules.

| # | Lens | Severity | Finding | Result | What was done |
|---|---|---|---|---|---|
| 1 | P | major | Automatic rejoin has no way out (full table, one-way link) | applied | own state Rejoining: host audible but no seat for 8 s, or a full table, goes to the list. Prototype: 0 takeovers in 2 min. A 60 s ban on that host was not needed, because the list never joins by itself |
| 2 | P | major | "Has guests" is undefined, so phantom seats, goodbyes, old epochs and echoed frames decide who hosts | in part | guests heard are counted and sent (byte 17), own echoes and goodbyes dropped, sender list outlives roles, sit down at once if listed. **Not taken: ignoring a rival with a lower epoch.** In the prototype a split table then never healed (1000 of 1000) |
| 3 | P | major | Two boards take over at once when the lowest guest is in mist | applied | rank counts Away seats; equal epoch is decided at once by the lower seat. Prototype: 0 of 1000 |
| 4 | P | major | A goodbye is not final: ghosts, and old frames evict a restarted board | applied | list of 8 recent senders, gone nonces are never seated again |
| 5 | P | major | Frame timestamps can be newer than the loop's `now` | applied | `elapsed()` never negative; the simulated link stamps up to 100 ms ahead |
| 6 | P | major | A lone host cannot join a leaf that already has guests | applied | `MOSS has a leaf too` with Join for any leaf with room; `a leaf is near...` when only a guest is heard |
| 7 | P | major | A new host reuses a round or supper number | applied | guests report the newest number they ever saw, a new host waits up to 1 s, rounds are remembered with their seed. The prototype showed that copying the current host's number is not enough |
| 8 | P | major | The decoder leaves out values used as array indexes | applied | proposer, masks, duplicates, source MAC, proposed game; seats only through a checked accessor |
| 9 | P | major | Part B: points of a friend who leaves have no place on the wire | applied | new seat state 3 Held; served bits are dropped when a seat's nonce changes |
| 10 | P | major | Part B: one player who only watches makes everybody wait 90 s | applied | a round ends when nobody in `players` is ready or playing for this round |
| 11 | P | major | Part B: a guest's proposal has no round tag and no clearing rule | applied | round at the press in Live byte 5, cleared on phase change, round change or 5 s |
| 12 | P | minor | Three hosts who each press Join on the next one all lose their leaf | applied | 1 s ring rule; own leaf is kept after a failed Join. Prototype: a host remained in every run |
| 13 | P | minor | Joining has no rows for a host that leaves, a table that changes hands, or a cancel | applied | rows added; giving up sends Leaves and takes a new nonce |
| 14 | P | minor | The reward can be earned and never settled; a supper with one pet has no end | applied | settled on every way out; ends 8 s after fewer than two are Here |
| 15 | P | minor | Part B: "a lost Countdown is cancelled" contradicts boards that start by their own clock | applied | the new host decides by time |
| 16 | P | minor | A silent host never fades, and taken-over seats look present for 8 s | applied | host fades too; seats are unconfirmed until their first Sit |
| 17 | P | minor | "Keep the earliest deadline" is wrong when it really moves later | applied | no deadline on the air in Gather; key has host nonce and supper number |
| 18 | P | minor | Gesture and serve counters replay with an older copy | applied | forward steps only, first value is a starting point, plates from the masks |
| 19 | P | minor | The ring drops the newest frames, so the stall claim is only partly true | applied | gaps over 500 ms move all last-heard times; claim corrected |
| 20 | P | minor | The threat section promises more than the design delivers | applied | one reward a day and one tea per supper named; tea guard; stronger leaf replaces the weakest |
| 21 | P | minor | Part B: nothing on a friend still in a game after the cap | applied | "busy" defined |
| 22 | P | minor | A pet with a newer form makes older boards drop the table | applied | unknown stage shows as Cobble, unknown game bits are masked |
| 23 | P | minor | The list of nearby tables needs a key, and too little is frozen | applied | key table id + host nonce; the whole 16-byte header is frozen |
| 24 | P | minor | Say when nonce and table id are drawn; break ties on more than the nonce | applied | after the radio is on; ties by (nonce, MAC); one nonce with two MACs is dropped |
| 25 | P | minor | The simulation section claims more than was simulated | applied | new prototype with the amended rules, one-way links, chaos figures and a "never simulated" list |
| 26 | P | nit | A guest's goodbye is encoded twice | applied | flag only in TABLE, kind 3 only in SEAT |
| 27 | P | nit | A name of spaces passes and shows as nothing | applied | trimmed; all spaces = unnamed |
| 28 | P | nit | `open()` during Parting is undefined | applied | remembered, runs when Parting ends |
| 29 | H | major | A boot sync holds the radio for about 15 s and can outlast the 25 s wait | applied | the sync is cancelled and owed; shorter join; own text for "still busy". Also found: `hostByName()` failures are never noticed today |
| 30 | H | major | Frames stamped later than `now` drop a live friend | applied | same as P: `elapsed()` |
| 31 | H | major | The scene guard throws a player out when they press Play | applied | list of games drawn inside `Scene::Party` |
| 32 | H | minor | After a stall the ring holds the oldest 16 frames | applied | same as P: stall rule; 4 s and 10 s tests |
| 33 | H | minor | `PartyStats` counters are shared across cores | applied | relaxed atomics, snapshot, no send callback; `g_accept` named as shared |
| 34 | H | minor | Frame time and heap are never checked with radio and screen together | applied | `party sim n air`; Part B limits and the 160 MHz fallback |
| 35 | H | minor | The growing-up animation is used up at the table | applied | the text `grewUp` waits for Home |
| 36 | H | minor | The `pals` stamp has no HAL owner | applied | `save::loadPals()`, `storePals()`; no stamp, no reward |
| 37 | H | minor | `party open` with the screen off runs on a black screen | applied | a party wakes the screen like the portal |
| 38 | H | minor | The stand-in is described for a plain ESP32 and leaves out files | applied | files listed, one build per chip including ESP32-S3 |
| 39 | H | nit | A failed WiFi start does not free the driver | applied | one retry, heap logged, limit stated, no direct deinit |
| 40 | H | nit | "Never blocks for long" is not measured | applied | claim removed; both times are measured on the board |
| 41 | H | nit | Flash writes during a party are not mentioned | applied | one paragraph and a two-board check |
| 42 | H | nit | `party stat` cannot give the loss figure | applied | gaps in `seq` per sender |
| 43 | H | nit | The memory limits are too loose and have no baseline | applied | 15 KB under the portal's heap; 10 KB static budget |
| 44 | H | nit | The ring's thread test cannot prove memory ordering; some suites do not suit the board | applied | two-core test on the board, long suites on the PC only |
| 45 | H | nit | The nonce is drawn before the radio is on | applied | same as P |
| 46 | H | nit | Settings time sync does not say `WiFi busy, try again` | applied | `startSync()` returns bool; also for `ntp` |
| 47 | H | nit | Heat with the receiver always on is not in the plan | applied | 30 minutes as host with `temp` logged |
| 48 | H | nit | clean_code.md is missing from the docs list, two files start too big | applied | added; `party_lists` and `party_supper_view` split off |
| 49 | U | major | A pet at the leaf at 19:00 falls into a sleep no key can end | applied | `keepCompany()` for the whole visit, not only from the first friend on: simpler, and alone it lasts 3 minutes at most |
| 50 | U | major | A dinner feature is invisible at dinner time | turned down by the user, 2026-12-25 | was: Friends in the quiet menu, asks before waking (Assumption 11) |
| 51 | U | major | The evolution animation will not play on Home as promised | applied | same as H |
| 52 | U | major | A late guest eats along but gets no reward and no second supper | applied | eats along only before Serve, which always leaves 22 s; "had its supper today" bit drives the automatic supper |
| 53 | U | major | News lines cannot keep up with Serve | applied | one-slot supper news, first serve of each pair or own pet only |
| 54 | U | major | The pet can go dormant at the leaf, and tea then revives it | applied | goes Home; tea guard; no reward |
| 55 | U | major | Part B leaves or breaks the party through the game list and `startGameScene()` | applied | list inside the party, `slowDance` parameter, too tired stays at the leaf |
| 56 | U | major | One-board friends cannot reach several screens | applied | stage, name, old, rules, table, radio, stamp and pay commands; a test maps every string to one |
| 57 | U | major | Key parts of the supper picture have no layout; the card does not fit | applied | layout table and card re-rendered with 2, 3 and 4 pets |
| 58 | U | minor | A supper that shrinks to one pet is undefined; the finale reads a sixth motif step | applied | 8 s rule; `% 5` |
| 59 | U | minor | Key labels change under the player's finger | applied | one 400 ms rule for any label change; Lamb swallows too |
| 60 | U | minor | LEFT presses over 300 ms are lost or eat the next tap | applied | existing bug, own commit; party acts on Down |
| 61 | U | minor | Two hooks in `finishGameOutcome()` are not enough | applied | split into `payGame()` and `showSoloResult()` |
| 62 | U | minor | A player lost by the radio still raises the goal | applied | share drops with Held, returns with the player |
| 63 | U | minor | The automatic supper collides with games | applied | 60 s restart in Gather and on Play; waits up to 20 s for a chooser |
| 64 | U | minor | Need calls during a visit are unspecified | applied | need icon at the leaf, no ageing, `still a little hungry` |
| 65 | U | minor | An Energy 0 pet dozes off again every minute | applied | no nap while keeping company |
| 66 | U | minor | There is no visible way out at the leaf | applied | Home key when alone, `hold MIDDLE: home` for guests, and since 2027-01-02 for a host with friends |
| 67 | U | minor | An unnamed own pet is asked "what will a friend bring?" | applied | `what will you bring?`; unnamed friends show their form |
| 68 | U | minor | Friend colours clash with the mood colours | applied | four seat colours, seams amber, check on the panel |
| 69 | U | minor | The toast covers the first line of Finding | applied | messages take line 1; no toasts in the party |
| 70 | U | minor | With two pets Serve is 14 s for one press | applied | 6-12 s, +4 / +6 s per further pet |
| 71 | U | minor | A shared seed gives away the answers in Leaves and Echo | applied | seat number mixed in (Assumption 13) |
| 72 | U | minor | The entry check lets a Dewstone in | applied | `canVisit()` |
| 73 | U | nit | The wording says pets travel | applied | texts reworded |
| 74 | U | nit | The table is the hibernation blanket, the icon the sick-tea cup | applied | drawn leaf; `leaf_note` icon |
| 75 | U | nit | A berry can never be a favourite | applied | `ooh, a berry!` for everybody |
| 76 | U | nit | Small gaps in texts and keys (six) | applied | Retry, set-own-leaf row, `n at the leaf`, `what a lovely evening`, leaving toast with gains, unit words |
| 77 | U | nit | "Same day" is the pet's own day | applied | said in MANUAL, Assumption 4 and `party stat` |
| 78 | U | nit | The originality entry is one log row without a comparison | applied | comparison listed under Docs |
