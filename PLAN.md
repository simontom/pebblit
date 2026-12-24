# Pebblit: project plan for an original virtual pet on the LilyGO TTGO TS v1.4 (revision 2)

> **Status (2026-12-19):** this is the original design plan. Most of it is built: the as-built feature list is [HANDOFF.md](HANDOFF.md) §4, and the milestone table in section 6 has a Status column. Sections 4.2/4.3 and the sound/battery details are kept as the historical plan; the real files are `firmware/platformio.ini` and `firmware/include/board_pins.h`.

This revision answers every issue from the latest critic round. Blockers and majors are fixed. Minor issues are fixed where it was cheap; the rest are now M0 hardware checks or open questions. Appendix A maps each issue to the place where it is handled.

- **Workspace:** `D:\Work\Coding\pebblit`. The new firmware project goes in `firmware/`, next to the existing `board_test/`.
- **Internal name only:** the word "tamagotchi" never appears on screen, in firmware strings or in a repo name.
- **Toolchain baseline:** an unpinned `platform = espressif32` currently resolves to **platform 9.0.0**, which ships **Arduino-ESP32 4.0.0 on ESP-IDF 6.1.1**. Every API note in this plan refers to that core. Both `board_test` and `firmware` pin `espressif32@9.0.0`.
- **Pins:** verified on the board on 2026-12-11: display, all 3 buttons, MPU9250 + AK8963, LED, **speaker on GPIO25** (since removed by the user; GPIO26 is silent, so it is free) and the **microSD slot** (a card was detected and its size shown). Still unknown: MPU INT, the VBAT ADC pin and LED polarity. The **backlight is wired always-on** (check 7, 2026-12-12; see 4.9). Every pin-dependent decision goes through `include/board_pins.h`. M0a and M0 can start now.

## Decisions from the user (2026-12-12)

- **No speaker (user, 2026-12-12): the beeper has been removed from the board.** There is no sound anywhere in v1:
  - Every cue that was a chirp or motif becomes **light**: the green LED (soft fades) plus a **mood dot**, a coloured dot in the status strip that shows the seam colour and pulse (amber content, coral hungry, lavender sleepy, pale blue bored, flicker sick). (An RGB LED to mirror it was considered; not planned, 2026-12-19.)
  - The pet's 5-note **motif becomes a 5-step glow motif** (colour + duration pattern from the pet seed), shown on the seam and the mood dot at greetings and hatching.
  - **Echo Song (M3b) becomes "Echo Glow":** repeat growing sequences of left/middle/right glows.
  - `ISound` is dropped from the core boundary; `MoodLight` carries all signalling. GPIO25 is a free pin (kept as `INPUT_PULLDOWN`). Checks 1 and 8 (speaker parts) and the sound pipeline (5.2) no longer apply; the mute chord is dropped.

- **Quiet menu while asleep (user, 2026-12-13):** the Menu button must not ask to wake the pet. While Pebblit sleeps (bed, nap or night), **Menu opens a quiet menu with only Status and Settings**; feeding, brushing, games, bed and tea are hidden because they need it awake. Waking stays on the middle button ("Wake"), which still asks "Wake it up?". Holding Left (nuzzle) while it sleeps still asks too. Deep sleep (Dormant) keeps its own keys (Nuzzle / Tea / Brush). *Since 2026-12-24 the quiet menu also has **Friends**: supper time is night time for the pet, and only this entry asks "Wake it up?" (Feature 7, for the user to confirm).*
- **Other user decisions, 2026-12-12/13:** no biological sex and no pronoun setting (it stays "it"); the Dewstone waits for Nudge / Listen / Wait before it warms up, and holding Wait opens the menu; dates are shown as dd.mm. on top (today) and dd.mm.yyyy for the hatch date.

- **No clock question after a reset (user, 2026-12-13):** the time is kept in RTC memory (software restarts, exact) and written to NVS key `clk/e` every 10 minutes (user: spare the flash); at boot it continues from the newest of these and the save, marked Approx ("~") after a power-on reset. The clock screen appears only when the time is truly unknown (new board). Settings → Clock and WiFi sync correct it.

- **Buttons and date (user, 2026-12-13, as built):** LEFT click = Look (4 s peek), LEFT hold = nuzzle. Today's date (dd.mm.) always sits in the top strip beside the mood dot; the hatch date keeps dd.mm.yyyy on Status → Life. Settings → Clock sets hour, minute, day, month and year. RIGHT hold blanks the screen immediately (it used to freeze the last frame).

These override anything below that disagrees.

- **Names:** Pebblit, Dewstone, Pebbling, Brightstone, Cobble, Skimmer, Driftle, Shingle, Glint and Puddingstone are accepted. **Pebblit** is also the game's title.
- **Art:** the user will not draw. **Claude creates all art** (sprites, backgrounds, icons) as indexed PNGs plus the JSON sidecars from 5.1. The style is **soft, fluffy and cute** (see 5.1, "Art direction"). The user reviews it on the device.
- **Quiet hours:** they start at **19:00**. The end is assumed to be **07:00** until the user says otherwise. Every balancing number and worked example in 2.9 that assumed 21:30 gets re-tuned in M1a, when the contract tests are written.
- **Use mode:** **USB desk pet first.** A battery will probably be added later, so v0.9 targets USB and the battery work in M4 stays planned but not urgent.
- **Platform pin:** kept as `espressif32@9.0.0`. Pinning is not strictly required, but it stops a silent PlatformIO update from changing the Arduino core under the project (see the answer to Q3).
- **Mood light:** the user once planned an **RGB LED (WS2812B / SK6812)** to replace the green LED as the mood light (**no longer planned**, user 2026-12-19). From M1a, all LED output goes through a `MoodLight` interface (section 4.4), with the green LED as the first backend. See "RGB mood LED" in section 8.
- **Display edges:** the user saw coloured dots along the bottom and right edges. The cause is the ST7735's 132x162 RAM being larger than the 128x160 panel: the unused RAM keeps random power-on content, and the panel may also sit at an offset. `board_test` now clears the whole RAM and has an interactive offset test. **Result (2026-12-12, verified on hardware): offset col=2 row=1** (native portrait, before `setRotation(1)`) gives a clean white frame on all 4 edges with no dots. The firmware display init must clear the whole 132x162 RAM first, then use this offset.

---

## Progress (2026-12-12, updated 2026-12-19)
- **Done:** M0a, M0, Art A (`tools/gen_art.py`, preview `firmware/art/preview.png`), M1a core + 100 native tests (all 8 contracts pass), and most of M1c/M1b/M2: scenes (Home with bubble and mood dot, carousel, Pantry, Brush, Bed, Mend, Status, Settings), Three Leaves, Dewstone hatch, name picker, clock-set screen with rebase, NVS A/B saves, screen sleep after 30 s, LED call patterns, serial console.
- **Rule decisions made while implementing (2026-12-12):** Joy does not fall while asleep (needed by contract 3); nuzzle Joy only counts for the first 5 nuzzles a day; bedtime (19:00-07:00) decays at 3/8 rate so a 12 h night costs what the planned 9.5 h night did; bed rest lasts at least 30 min; Energy 0 naps in the same minute.
- **Also done:** Art B (Pebblit child, Brightstone, Cobble: 12 frames each on the shared 40x26 canvas, evolution flash), M3 growth with evolution animation, child dream bubble of its leaning form, Send-off ("head downriver", not-yet retry after 3 days, `past` record, the next Dewstone inherits the first two glow-motif steps), routine histogram, glow motif greeting on wake (replaces the sound motif), Bond greeting hop.
- **Also done:** M5 motion (MPU9250 driver, on-device Motion setup learns the axes into `imucal`, tilt to roll, shake = dizzy (Joy -5, never below 30), face-down 2 s (now 4 s) = bed, 150 ms button lockout, 8 native motion tests), M3b Echo Glow (from the child stage on), labelled need meters, Settings edit mode, Home MIDDLE = "Hi!" when nothing is needed.
- **Also done (later 2026-12-12):** WiFi time sync (M7 part): setup page on a temporary access point "Pebblit-setup" (random password shown on screen, captive page), NTP over UDP in a background task, radio off afterwards, rebase on sync, at boot and daily; time zone + EU summer time; scrolling Settings; huge_app partitions (3 MB app, NVS unchanged) with save schema 2 migration; Art C (chew frames, teacup, leaf brush, splash, warmth puff, sweat drop, bigger sparkle/zz, redrawn icons) and longer action animations; face-down bed after 4 s; screen "off" = painted black (no white sleeping panel).
- **Also done:** M6 personality (traits, favourites, ±10 % decay shift, trait idle moments, chronotype, Personality + Journal status pages); save schema 3.
- **Also done (2026-12-13 to 2026-12-19):** M5b (Rock-to-sleep, Drip Catch), Stone Skip, Lamb Crossing, River Dance and Pebble Lift (timed 30 s round since 2026-12-19), Teen "Shingle", M8a-d (Elder + graduation with trait inheritance, Skimmer/Driftle, wandering off + souvenirs, Dew Shop with themes, beds and Mystery Pebbles), seasons and weather, riverbank visitors and the souvenir shelf, IMU toys (pat-pat, toss & catch), Rotate 180 (auto), the original 5x7 font, the sealed phone portal (Feature 4/5/5b: Field Journal, saved WiFi networks, backup/restore); six adult forms with perks (Glint and Puddingstone added and the branching re-tuned 2026-12-19); the Forms collection and six calendar moments (2026-12-20); save schema 14. Details: HANDOFF.md §4.
- **Built, not yet tried on a Pebblit with its display (2026-12-24):** Feature 7, **Friends**: 2-4 boards meet over ESP-NOW for a leaf supper and play the seven games together. Tried on bare ESP32-S3 boards and with virtual friends; ESP-NOW on the Pebblit's own ESP32, range, walls and four boards were never tested. No change of the save schema. Spec, "As built" and limits: [docs/superpowers/FEATURE7_FRIEND_VISITS_SPEC.md](docs/superpowers/FEATURE7_FRIEND_VISITS_SPEC.md), state: [docs/superpowers/FEATURE7_PROGRESS.md](docs/superpowers/FEATURE7_PROGRESS.md).
- **Not yet:** asset packer from PNG (the generator emits C directly instead), light/deep sleep (USB desk pet), recorded walking traces for the M5 false-trigger criterion, battery (M7 part).
- **Save format note:** the field list grew during development; old dev saves are detected as corrupt and set aside. From the first real pet on, any field change must bump `pet::kSaveSchema` (`lib/pet_core/src/pet_save.h`) and add a migration.

## 1. Vision and original creature concept

### 1.1 Pitch
Pebblit is a small, stoic river stone that came alive. It rests half in the shallows of a mossy riverbank, on a full-colour landscape screen. A thin crystal seam runs across its flank, and that seam glows with its mood.

You raise it in short check-ins: feed it, brush moss off it, play, tuck it into its moss bed, nuzzle it. It grows into an adult whose form reflects how you cared for it. It never dies. The game should feel warm, a little funny and physical: it rolls when you tilt the board, gets dizzy when you shake it, and goes to bed when you lay the board face-down.

### 1.2 Look and world
- **Body:** a flat river stone, **wider than tall**. It has a 3-step grey-blue stone ramp, faint **strata bands**, and a **wet highlight band** along the top edge. It often sits **half-submerged at the waterline** of the riverbank, which no round mascot blob does. Outlines are deep blue-violet rather than black, because this TN panel shows black as grey.
- **Signature traits that every form keeps (all stone-specific):**
  - the flat, wider-than-tall river-stone silhouette with strata bands;
  - **crack-eyes**: two short horizontal cracks that glint (one bright pixel) when content and narrow when tired. These replace dot eyes, and there are no blush cheeks;
  - the **glow-seam**: a thin diagonal crystal seam on the flank. This is the mood light (section 1.4);
  - the wet highlight band.
- **Nothing on the head.** There is no stalk, sprout, bud, floating ornament or centred head feature. This is deliberate, to stay clear of Sega's Chao (floating emote ball) and Pikmin (head leaf and bud). If a form needs extra detail, it gets an asymmetric side feature such as a lichen fleck low on one flank or a barnacle-like speckle cluster. That feature never carries mood.
- **World:** a riverbank nook. It is dusk during the day, and indigo night with drifting glow-specks over the water after bedtime. The scene is framed by a plain rectangle, never an egg shape.
- **Foods:** **mineral crackers** (a meal) and **rain drops** (a snack).
- **Hygiene:** cosy **moss patches** grow on its back and you brush them off. There are no droppings.
- **Personality:** slow, stubborn, food-motivated and secretly affectionate.

### 1.3 Life line
Stage timers count **lived time** (section 4.7), not wall-clock time. Lived time is frozen while the pet is Dormant, hibernated or paused.

| Stage | Lived duration | Sprite size (logical px, drawn 2x) | Milestone |
|---|---|---|---|
| **Dewstone** (start of life; not an egg) | **3-5 min for the first pet**; later generations optional 45 min | 20x12 | M1b |
| **Pebbling** (baby) | 24 h | 40x26 canvas (all forms share it) | Art A, M1c |
| **Pebblit** (child) | 48 h, then 48 h as the Teen **Shingle** (originally 96 h) | 24x16 | Art B, M3 |
| Adult **Brightstone** (attentive care; its seam branches into a fan of crystal veins across its back) | 10 days, then Elder (graduation offered after 5 Elder days) | 28x20 | Art B, M3 |
| Adult **Cobble** (uneven care; chunky, speckled, sleepy smile, **no moss in its design**) | 10 days, then Elder (graduation offered after 5 Elder days) | 28x20 | Art B, M3 |
| Teen look; adults **Skimmer** (play-heavy, a thin skipping stone), **Driftle** (calm, routine-heavy), and since 2026-12-19 **Glint** (curious, a quartz window) and **Puddingstone** (foodie, pebble raisins); Elder | | 28x20 | M8a/M8b |

A typical v1 life is Dewstone, then 1 day as Pebbling, 4 days as child, then about 10 or more days as an adult. That gives the **2-3 week** life promised in 2.1. v1 has a kind ending (section 1.5, Send-off).

**Dewstone start.** A smooth stone sits half-sunk at the waterline and its seam is dark. The first time you touch it, ripples spread and the seam flickers. Over 3-5 minutes the seam brightens; that brightness is the progress indicator. Then the stone rises out of the water, shakes off droplets and opens its crack-eyes. Nothing cracks open and nothing hatches out of a shell.

While you wait:
- any press makes it wobble and send out a ripple, with a soft tick;
- from M5, a shake makes droplets jump off it;
- the soft keys say "Nudge", "Listen" and "Wait".

No form is "bad", and every form has a friendly journal blurb. All names are working names until the name search (1.6) is done.
- "Flintkit" was renamed **Skimmer**, because Pebblit plus Flintkit echoed "Pebbles Flintstone".
- "Seedstone" became **Dewstone**, because the sprout is gone.
- "Geode" and "Mossback" stay dropped.

### 1.4 Signature systems that give each part of the hardware a job
- **Mood glow (screen).** The pet's posture and the glow-seam show mood. The cues are listed by reliability:
  1. **Posture and eyes.** This is the primary cue, because TN panels shift colour with viewing angle.
     - Content: perched high on the bank, eyes glinting.
     - Hungry or tired: sunk low into the water, eyes narrowed.
     - Sick: drawn up tight with a shiver and a damp-dark LUT tint.
     - Bored: rocking slowly from side to side.
  2. **Seam pulse rate.** This works for colour-blind players. A slow steady pulse means content, a faster pulse means a need, and an irregular flicker means sick.
  3. **Seam colour.** This is secondary: warm amber means content, pale blue lonely or bored, coral hungry, lavender sleepy.
- **Green LED (GPIO22).** It is framed as the seam glow seen "through the shell of the device", not as a notification. It uses soft fades and never blinks harshly, except for sickness (section 3.6).
- **Speaker.** Each pet gets its own 5-note pentatonic **motif** at hatch, and every emotional cue is a variation of it. Echo Song (M3b) asks you to learn it.
- **IMU (M5):** tilting makes it roll, shaking makes it dizzy (never harmful), and laying the board face-down tucks it into bed. Rock-to-sleep is in M5b (post-v1). Wake-on-motion ("you carried me") is in the parking lot.

### 1.5 Kindness rules (non-negotiable)
- **Sniffles:**
  - **Trigger:** Clean below 20 for **4 h** without a break, **or** Health below 30. Both triggers apply only if the pet is *armed* and not immune.
  - **Arming (hysteresis):** after any sickness ends, Sniffles cannot trigger again until Health has risen above 45.
  - **Effect:** the pet sneezes and decay runs 25% faster.
  - **Cure:** warm tea (Mend) plus one completed rest of at least 30 min. A cure also gives **Health +15** and **immunity for 18 h of lived time**.
- **Dormant:**
  - **Trigger:** Health reaches 0. All decay and aging freeze.
  - **Look:** a **deep hibernating sleep**, never "dead". The stone is half under a leaf blanket. The seam keeps a slow, faint glow pulse every 4 s, the body makes a tiny breathing bob, and "zz" drifts up. The bubble says "sleeping deeply - wake me gently".
  - **Revive:** any **3 gentle actions within 60 min**. Nuzzle, Brush and Mend each count, the Nuzzle daily cap does not apply here, and food is politely refused.
  - **After revive:** Health 50, Fullness 60, Joy 50, Energy 60, Clean at least 60, and 18 h of immunity.
  - There is no cocoon or chrysalis imagery anywhere. Evolution uses sparkles and a shrink-and-grow flash.
- **Hibernation:** the slide switch is a hard pause, with no decay and no aging. Because check 11 may show that USB bypasses the switch, the documented pause is the **software Pause** in Settings ("nap in the moss bed"). Pause freezes all stats, calls and aging until you resume. It has no time limit and replaces the old "vacation mode".
- **Send-off (v1 ending):**
  - After 10 lived days as an adult, the pet may ask to "head downriver" (as built since M8a: it becomes an Elder after 10 adult days and asks after 5 Elder days). You can accept or say "not yet", and it asks again after 3 days.
  - Settings also has **"Start a new Dewstone"**, for adults only, with a two-step confirmation.
  - Either way the pet leaves a Dewstone that inherits the first two notes of its motif, and one line is added to a small `past` record (name, form, days lived).
  - No Elder art is needed: the adult sprite rolls off the stage edge into the water.
- **Wandering off (M8c):** a pet that has been **Dormant for more than 48 h while powered** wanders off and leaves a note. Two check-ins on 2 different days bring it back **with a souvenir**. Hibernation and Pause never count toward this. Before M8c, Dormant is the worst outcome.
- **Graduation (M8a):** the full Elder version of Send-off, with trait inheritance.

### 1.6 Originality rules (`docs/originality.md`)
- **Never use:**
  - an egg start or an egg-shaped frame;
  - the classic fixed 8-icon pictogram row;
  - fork-and-knife, light-bulb, syringe, duck or scale pictograms;
  - heart meters;
  - droppings;
  - "left or right guess" luck games;
  - head stalks, head sprouts, buds or floating head ornaments as a mood cue;
  - round dot-eyed blob babies with blush cheeks;
  - existing character names, sprites or melodies, including "approximations";
  - the trademark on screen or in a repo name.
- **Terminology:**
  - Never show "care miss", "mistake" or "care mistake" on screen or in public docs. The term is **unanswered call**.
  - Branching uses a **positive** attentiveness ratio, not a mistake count (2.6).
  - Rest is "**tuck into the moss bed**", never "lights out".
- **Interface emphasis:** the one-press thought bubble and the physical IMU verbs are the primary interface. The carousel is secondary.
- **Use instead:**
  - Dewstone start, moss hygiene, and a carousel menu with thought bubbles;
  - original icons: pantry jar, bristle leaf, kite, moss bed, stitched leaf, open book with a pebble, pebble cog;
  - 5-pip meters with cracker, spark, droplet and moon glyphs;
  - a "warmth" glyph for Bond, never a heart.
- **Named comparison list.** At each silhouette check, write a result for each name:
  - Bandai's virtual-pet baby and toddler roster, compared directly against the 16-20 px baby sprite;
  - Sega's Chao;
  - Pikmin;
  - Geodude, Roggenrola and Nosepass;
  - Sumikko Gurashi;
  - Pet Rock;
  - generic kawaii mascots.
- **Silhouette checks** happen at M0 (Pebbling frozen), at Art B (child and adults) and at M8b. Each check has three parts:
  1. The user's own written comparison against the named list.
  2. **One friend who has not seen the design** looks at the black silhouette sheet and is asked "what does this remind you of?"
  3. A **reverse-image search** (Google Lens and TinEye) on the silhouette and the coloured sprite.

  **Pass:** nobody names a specific existing character, and the first 2 pages of results show no close match. Every result is written into `originality.md`.
- **Name search** (web, app stores, trademark databases) for Pebblit, Dewstone, Pebbling, Brightstone, Cobble, Skimmer and Driftle, **plus "Flintstones/Pebbles"** as a known echo to rule out. It happens before anything goes public.
- **Public game title:** chosen separately from the creature name. It must be distinctive and searchable, because "Cobble" and "Pebbling" are common words and searching for them returns noise.
- **Provenance:** one line per art sheet in `art/PROVENANCE.txt` (author, date, "drawn from scratch"). No downloaded sprite or sound packs.
- **Melodies:** every melody is generated from the per-pet seed or composed from scratch in `sound/*.txt`.

---

## 2. Core loop and stats

### 2.1 Loops
- **Check-in (10-60 s):**
  1. Wake the screen. Pebblit greets you according to Bond (2.8).
  2. Read the bubble and the posture.
  3. Press MIDDLE once to act on the bubble, or open the carousel.
  4. Pebblit reacts with an animation and a motif chirp.
  5. Put the board down. It dims, then sleeps.
- **Daily:** 3-5 check-ins, one or two mini-games, and bedtime at quiet hours or with face-down (M5). The LED calls you when it needs something.
- **Life (2-3 weeks):** Dewstone, Pebbling, then the child stage with dream hints of the form it leans toward, then an adult shaped by your care, then the Send-off and a new Dewstone. M8 adds the teen stage, the Elder and full graduation.

### 2.2 Stats (integer maths; `uint8_t` 0-100 unless noted)
The balancing contract (2.9) is the real specification. These numbers are tuned until it passes.

| Stat | Shown as | Awake | Asleep (bed, auto-nap, bedtime) | Raised by |
|---|---|---|---|---|
| Fullness | 5 pips (cracker glyph) | baby -1/10 min, child -1/11, adult -1/12 | half rate | Cracker +30, Rain drop +8 |
| Joy | 5 pips (spark glyph) | -1/11 min; -1/9 while Clean < 40; **half rate while "daydreaming"** (awake, screen off, no input for 30 min or more) | half rate | Rain drop +10, Nuzzle +3, game win +15, loss +8 |
| Clean | moss patches plus pips (droplet glyph) | **moss events only**: each meal schedules one event 2-3 h later at -20; at most 2 pending | same | each brush sweep +10 |
| Energy | 5 pips (moon glyph) | -1/8 min; each mini-game -10 | +1/2 min | sleep |
| Health (hidden) | sneezes, sick tint | -1/15 min while Fullness, Joy or Clean is below 20 | same | +1/30 min while all visible stats are at least 50; cure +15; revive sets 50 |
| Bond (hidden, 0-255) | behaviour (2.8), warmth glyph | never decays (wandering off in M8c costs 20%, never below half the peak) | | answered call +2, Nuzzle +1 (max 5/day), mini-game +2; daily cap +15 |

Further rules:
- A full pet (Fullness 95 or more) refuses food. After 3 snacks within 4 h it refuses more snacks, with no harm.
- Brush: alternate LEFT and RIGHT presses to sweep, with a particle puff.
- **Energy edge cases:**
  - Energy is clamped at 0. Reaching 0 forces an auto-nap immediately.
  - **Mini-games are refused below 15 Energy**, with a "too sleepy" yawn.

### 2.3 Needs, calls and unanswered calls
- **Need call:**
  - fires when Fullness, Joy or Clean drops below 25, or when the pet becomes sick;
  - Energy below 20 only shows a "tired" bubble and never becomes an unanswered call.
- **Priority:** when several needs are pending, only the highest one is shown, as one bubble and one LED pattern:
  1. sick
  2. hungry
  3. tired
  4. mossy
  5. bored

  A small "+" dot on the bubble means more needs are waiting.
- **Seen signals only.** A call counts as *seen* when:
  - the call is on screen while the screen is on, either because the call started during a check-in or because a button woke the screen while it was pending; and
  - it was seen on **two separate screen-on occasions**, or seen once and left for 90 minutes in total.

  LED pulses on heartbeat or light-sleep ticks **never** count as seen. An unwatched board therefore cannot start the clock on itself while the owner is at work.
- **Unanswered call:** a seen call that is still unanswered **90 minutes** after it was first seen. The clock pauses while the pet is asleep, in quiet hours, or paused. At most one is counted per call. Unanswered calls go into the per-stage ledger.

### 2.4 Care actions
| Action (carousel item) | Icon | Effect | Milestone |
|---|---|---|---|
| Pantry | pantry jar | Cracker or Rain drop (2.2) | M1a/M1c |
| Brush | bristle leaf | alternate L and R sweeps, +10 Clean each, a small Joy bonus at 100 | M1a/M1c |
| Bed | moss bed | tucks it into its moss bed; it sleeps until Energy is at least 90 or you wake it (face-down gesture in M5) | M1a/M1c |
| Mend | stitched leaf | warm tea; the first one is free; cures Sniffles after one rest | M1a/M1c |
| Play | kite | mini-game picker, filtered by stage | M1b (Three Leaves), M3b (Echo Song), M5b (Drip Catch) |
| Status | open book with a pebble | meters, lived age, stage, warmth glyph | M1c |
| Settings | pebble cog | volume, clock, quiet hours, **Pause**, Start a new Dewstone (adults only), about | M1c / M2 / M3 |
| Nuzzle | not in the carousel: hold LEFT on Home | Joy +3, Bond +1 (max 5/day) | M1b |

### 2.5 Sleep, bedtime, auto-nap and clock states
- **Auto-nap:**
  - **Starts** when Energy is below 30 and there has been no input for 20 min (and no game is running), or at once when Energy reaches 0.
  - **Ends** when Energy reaches 70 or on any input. Input wakes it a little groggy.
  - **Effects:** decay runs at half rate. Auto-nap earns nothing toward attentiveness (2.6), so absence is never rewarded.
- **Bedtime (clock known or approximate):** at the start of quiet hours (default 19:00-07:00, user decision) the pet goes to bed by itself. Decay runs at half rate, calls are suppressed, there are no chirps, and the LED glows only for sickness.
- **Clock states:**

  | State | When | Behaviour |
  |---|---|---|
  | **Known** | set by the user, by `settime`, or by NTP | everything on |
  | **Approximate** (`~` in the status strip) | after a cold boot where the clock-set screen was skipped | runs from the last saved time plus the time since boot; **the remembered TZ and quiet hours stay active**; chirps off (LED only); a nudge to set the clock once a day |
  | **No clock** | first boot, set screen skipped, nothing remembered | no automatic bedtime; decay halves only while actually asleep; timer wakes never chirp; own native tests |

### 2.6 Growth and branching (v1)
- **Attentiveness axis, using positive metrics.** Across the Pebbling and child stages the pet is **Brightstone** if both of these hold, and **Cobble** otherwise:
  - the **answered ratio**, answered seen calls / (answered + unanswered), is at least 0.75. A life with no calls counts as 1.0;
  - the hourly-sampled average of the visible stats is at least 55 (as built since 2026-12-19: at least 45, and at most 1 sampled hour in 10 sick or with the mean below 25).
- During child-stage sleep, Pebblit **dreams** of the silhouette of the form it is currently leaning toward, so branching never feels random.
- M8b adds the second axis (play-heavy vs routine-heavy) for Skimmer and Driftle. As built since 2026-12-19: the leading trait of Playful / Calm / Curious / Foodie at 70+ and 6 ahead picks Skimmer / Driftle / Glint / Puddingstone, else Brightstone; each adult has a small perk (HANDOFF.md §4).

### 2.7 Mini-games
| Game | Milestone | Controls | Notes |
|---|---|---|---|
| **Three Leaves** | M1b | L/M/R pick a leaf | A **trackable shuffle, a skill game, not a 50/50 guess**: a glinting pebble is seen going under one leaf, the leaves swap in visible arcs, and the speed rises each round. No reaction-time pressure. |
| **Echo Glow** (was Echo Song) | M3b | L/M/R glows | Repeat growing light sequences. Almost no art needed. |
| Pebble Lift, River Dance, Stone Skip, Lamb Crossing | added later | see MANUAL.md section 4 | 7 games in total as built. |
| **Drip Catch** | M5b (post-v1) | tilt or L/R | 30 s rounds: catch drips, dodge grit. |

### 2.8 Bond made visible (no meter)
- **Greeting on wake:**
  - Bond below 60: a shy peek from behind a reed.
  - 60-150: a happy hop that makes a splash.
  - Above 150: it rushes to the glass and its seam flares.
- **Routine score:** a 24-bin histogram of your check-in hours, kept in the save. Within ±30 min of one of your usual times, Pebblit idles at the front edge of the stage, "waiting for you" (M3).
- **Nuzzle:** hold LEFT on Home. It presses against the glass and the seam warms.

### 2.9 Balancing contract (named native tests, section 7)
1. **Attentive** (check-ins at 07:30, 12:30, 17:30, 21:00): every visible stat is at least 40 at every check-in; zero unanswered calls; never sick; ends as Brightstone.
2. **Busy worker** (weekdays at 07:30, 17:30, 21:00 with a 10 h gap; weekends with 4 check-ins; each check-in includes a meal, a brush and a snack or game): zero unanswered calls; never Sniffles; ends as Brightstone.
3. **Fed 3 times a day and brushed once a day:** never Sniffles.
4. **72 h or more of powered neglect:** never permanent. It ends Dormant and is revived by 3 gentle actions.
5. **Weekend-only** and **away a week** (powered, not paused): no permanent outcome. Weekend-only ends as Cobble. Away a week ends Dormant, and after the revive **the pet is not sick and has Health of at least 45 by the end of the first normal check-in day, and is not sick again within 24 h with 3 check-ins a day.** Away a week with the switch off, or with Pause on: unchanged.
6. **No-clock night:** a 10 h night without the bed gives zero unanswered calls.
7. **Clock integrity:**
   - cold boot, then the clock is set 5 days later: zero decay and zero aging;
   - clock stepped back 1 h: no change;
   - an NTP-style +90 s correction: no extra ticks.
8. **Energy edges:** Energy at 0 forces an auto-nap; games are refused below 15; auto-nap ends at 70.

**Worked check: busy worker, adult, weekday.** The pet starts at 07:30 with Fullness 90 and Clean 100 after a brush.
- **Fullness:** -1/12 min over 10 h is -50, so it is 40 at 17:30 and no call fires. A baby at -1/10 min goes from 90 to 30, so no call fires either.
- **Energy:** from about 95 it reaches 30 at about 16:10. An auto-nap from 16:10 at +1/2 min reaches 70 at about 17:30. No call fires.
- **Clean:** the 07:30 meal schedules one moss event around 10:00 (-20), so Clean is 80 at 17:30. Joy never speeds up, because Clean stays at 40 or more.
- **Joy:** the night from 21:30 to 07:00 at half rate costs about -26, from about 85 at 21:00 to about 57 at 07:30. The 07:30 snack and game bring it to about 82. Then the first 30 min at -1/11 cost -3, and 9.5 h of daydreaming at -1/22 cost -26, so Joy is about 53 at 17:30. No call fires.
- **Evening:** the 17:30 meal causes a moss event around 20:00, and it is brushed at 21:00.

The contract holds on paper before any code is written.

---

## 3. Controls and screens

### 3.1 Layout (landscape 160x128; the rotation puts the long edge directly above the buttons)
```
y   0-11   status strip 160x12   clock ("12:30", "~12:30" or "--:--") | need flag | battery glyph (M7)
y  12-107  stage        160x96   = 80x48 logical chunky pixels; the only place art is drawn
y 108-127  soft-key bar 160x20   cells x 0-52 | 53-106 | 107-159, each directly above L | M | R
```
There is a 2 px safe margin on every edge. The soft-key bar always shows what each button does.

### 3.2 Button grammar
| Input | Meaning |
|---|---|
| LEFT / RIGHT short | previous / next, or decrease / increase; holding repeats after 400 ms at 8 Hz |
| MIDDLE short | confirm |
| MIDDLE long (600 ms) | back, with a fill animation in the middle cell |
| L+R held 1 s | mute toggle (not inside mini-games; use the pause menu there) |
| Any press while the screen is off | only wakes the screen; never acts |
| Deep sleep | **hold MIDDLE or LEFT for ~0.5 s**; RIGHT cannot wake from deep sleep |
| MIDDLE+RIGHT held at boot | developer menu (`PET_DEBUG` builds only) |

- **Chord window:** the gesture layer waits 80 ms after the first press before deciding between a single press and a chord.
- **Nuzzle:** a hold of LEFT alone for more than 300 ms.
- **IMU lockout:** every button edge starts a 150 ms lockout for IMU gestures.

### 3.3 Navigation map
```
[Screen off] --any press (light sleep) or hold M/L 0.5 s (deep sleep)--> [Home]

[Home]  soft keys:  L "Look" / hold "Nuzzle" |  M "<bubble action>" or "Menu"  |  R "Menu"
  L short ......... Status peek overlay (2 s)
  L hold .......... Nuzzle (up to 3 s)
  M short ......... act on the bubble (Feed / Brush / Tea / Bed / Play); no bubble -> Carousel
  M long .......... put down now (screen off)
  R short ......... Carousel
  └─ [Carousel]  L/R browse, M select, M long = back
       ├─ Pantry ..... [Cracker | Rain drop]
       ├─ Brush ...... alternate L and R to sweep, M long = done
       ├─ Play ....... [Three Leaves | Echo Song* | Drip Catch*]  in game: M long = pause menu
       ├─ Bed ........ tuck in; any press -> "Wake Pebblit?" (L no / M yes)
       ├─ Mend ....... warm tea
       ├─ Status ..... Needs | Life (lived age, stage, warmth) | Traits (M6) | Journal (M8c)
       └─ Settings ... Volume | Clock | Quiet hours | Pause | New Dewstone (adult) |
                       WiFi/NTP (M7) | About
[Hatch]  touch the Dewstone -> it surfaces -> Name picker (one big letter slot, L/R cycle, M accept, M long delete)
[Clock set]  first boot and after a cold boot: PRE-FILLED with the last saved time.
             Fields: Hour (L/R ±1 h) -> Minute (L/R ±1, hold ±10) -> Day (+N days, default "same day").
             A typical resume takes 2-4 presses. "Skip" -> approximate clock (2.5).
[Developer menu]  warp x60/x600, stat editor, "3 days of neglect", overlay, save dump, crash test
```

### 3.4 Wake behaviour and feedback
- **Light sleep (screen off, first 3 min):**
  - any of the 3 buttons wakes the device and the panel keeps its RAM;
  - the wake press is swallowed;
  - the wake is accepted only after the debounce integrator confirms the press.
- **Deep sleep (press and hold MIDDLE or LEFT):**
  - The firmware starts the **panel reset and init straight away**, with the backlight still held off, *while* it checks that the button is still held 0.5 s after the wake.
  - If the hold is confirmed, the first frame is drawn at once and then the backlight fades in.
  - If the press was too short, the device shows **one short LED blink** ("hold longer"), sends the panel SLPIN and sleeps again.
- **Metric:** **from hold confirmation to first lit pixel, 300 ms or less** (M4). Wake-to-confirm is logged separately and is informational only.
- The "going to sleep" animation shows "hold ● to wake".

### 3.5 Render rates
- About **8 fps** while the screen is on and idle.
- 25-30 fps in mini-games.
- 0 fps with the screen off.
- A push is skipped when the frame did not change.

### 3.6 LED patterns
| Situation | Pattern |
|---|---|
| Content, screen on | off |
| Need pending (heartbeat or light-sleep tick) | 2 soft fade pulses (~300 ms) |
| Sick | 3 quick pulses |
| Rejected deep-sleep wake | 1 short blink |
| Quiet hours | sick pattern only |
| Chirps | at most 5 per call, only with the clock known, outside quiet hours and not muted; after that LED only |

---

## 4. Architecture

### 4.1 Repository layout
```
pebblit/                            (git root)
  board_test/                       Adafruit known-good reference (platform pinned to 9.0.0 too)
  firmware/
    platformio.ini                  env:ttgo, env:native
    include/board_pins.h            single source of truth for pins, levels, LEDC channels
    lib/pet_core/                   pure C++17, no Arduino headers: PetState, rules, ticks, ledger,
                                    evolution, need priority, PCG32, motif generator, serializer+CRC32,
                                    InputGestures, MotionGestures, routine score, console parser
    src/hal/                        buttons, display backend, backlight, audio sequencer, led, power,
                                    nvs_store, rtc_mirror, clock, imu, net (M7)
    src/ui/                         scenes, own 8bpp framebuffer, 4bpp->8bpp blitter, carousel, font
    src/gen/                        GENERATED assets.{h,cpp} (committed)
    src/main.cpp
    test/test_core/                 Unity tests, IMU CSV traces
    art/                            indexed PNG sheets, palette.gpl (3 banks), *.json, PROVENANCE.txt
    sound/                          cue and motif text files
    tools/pack_assets.py            (M1c)
    tools/settime.py                (M2b)
  docs/  hw_findings.md  originality.md        (others added when first needed:
                                                world_bible.md at Art A, smoke_test.md at M2,
                                                ram_budget.md once WiFi is stubbed in M1b)
```

### 4.2 `platformio.ini` essentials
_Historical plan; the real file is `firmware/platformio.ini` (80 MHz since 2026-12-21, `huge_app.csv`)._
```ini
[platformio]
workspace_dir = ${sysenv.USERPROFILE}/.pio-ws/pebblit
default_envs = ttgo

[env:ttgo]
platform = espressif32@9.0.0          ; = Arduino-ESP32 4.0.0 on ESP-IDF 6.1.1. Same pin in board_test.
board = esp32dev
framework = arduino
board_build.flash_mode = dio          ; TFT RST is on GPIO9
board_build.f_cpu = 80000000L         ; headless wakes boot at 80 MHz; mini-games raise to 240
; board_build.partitions = partitions_pebblit.csv   ; decided at the end of M1b (4.11)
monitor_speed = 115200
monitor_dtr = 0
monitor_rts = 0
build_flags = -DPET_DEBUG=1
lib_deps = lovyan03/LovyanGFX@1.3.1   ; check 0 passed 2026-12-12
; extra_scripts = pre:tools/pack_assets.py   (from M1c)

[env:native]
platform = native
test_framework = unity
build_flags = -DPET_NATIVE
lib_compat_mode = strict
lib_ldf_mode = chain
```
- **Staying on Arduino 3.x instead:** only as a deliberate fallback. Pin an older espressif32 platform and rebuild `board_test` on it first.
- **API rule:** every core API used in this plan (LEDC, sleep, GPIO hold, reset reason) is checked against the 4.0.0 / IDF 6.1.1 headers when it is first written. Any surprise goes into `hw_findings.md`.

### 4.3 `include/board_pins.h` (written in M0a)
_Historical plan; the real file is `firmware/include/board_pins.h` (the speaker is removed)._
```cpp
// Status per line: CONFIRMED / PENDING. -1 = not available or not yet known.
// WARNING: this core's variants/esp32/pins_arduino.h defaults are SDA=21, SCL=22 (=our LED!),
// SCK=18, MISO=19 (=our I2C bus!). NEVER call Wire.begin(), SPI.begin() or SD.begin() without
// explicit pins. Use Wire.begin(pins::I2C_SDA, pins::I2C_SCL, 400000).
namespace pins {
constexpr int TFT_SCLK = 5, TFT_MOSI = 23, TFT_CS = 16, TFT_DC = 17;  // CONFIRMED; no MISO (-1)
constexpr int TFT_RST  = 9;    // CONFIRMED (flash pin -> DIO)
constexpr int TFT_BL   = -1;   // CONFIRMED 2026-12-12: backlight wired ALWAYS-ON (27 and 4/14/21/26/32/33 have no effect)
constexpr int TFT_BL_ON_LEVEL = 1;  // only for a hardware mod (transistor driven from GPIO27)
constexpr int BTN_LEFT = 35, BTN_MID = 34, BTN_RIGHT = 39; // CONFIRMED, active-low, input-only
constexpr int I2C_SDA = 19, I2C_SCL = 18; constexpr int MPU_ADDR = 0x68; // CONFIRMED
constexpr int MPU_INT  = -1;   // PENDING (check 18)
constexpr int SPEAKER  = 25;   // CONFIRMED 2026-12-11 (GPIO26 silent -> free header pin)
constexpr int AMP_EN   = -1;   // PENDING
constexpr int LED      = 22;   // CONFIRMED pin; NOT an RTC pin
constexpr int LED_ON_LEVEL = 1;     // PENDING check 9
constexpr int VBAT_ADC = -1;   // PENDING check 19: prefer GPIO36 if free (keeps 32/33 for a crystal mod)
constexpr int SD_CS = 13, SD_MOSI = 15, SD_SCK = 14, SD_MISO = 2; // CONFIRMED (card detected); unused in v1
// Never use as probe or mod pins: 0, 2, 12 (strapping), 6-11 (flash).
}
namespace ledc {
// Arduino 4.0 picks timers by matching (freq, bits) or by taking a free timer. Channel numbers
// alone do NOT guarantee independent timers. Rules: unique (freq, bits) per channel in group 0;
// the speaker sits ALONE in group 1 (channels 8-15) because its frequency changes per note.
constexpr int CH_BACKLIGHT = 0;  constexpr int BL_FREQ = 20000, BL_BITS = 10;  // 2^10*20k <= 80 MHz
constexpr int CH_LED       = 2;  constexpr int LED_FREQ = 5000, LED_BITS = 12;
constexpr int CH_SPEAKER   = 8;  constexpr int SPK_BITS = 10;                  // group 1, alone
}
```
- **Speaker idle state:** until the audio driver attaches, `setup()` sets **GPIO25 to `INPUT_PULLDOWN`** so the amplifier input does not float. GPIO26 is not the speaker and is left alone as a free header pin.
- **Attaching:** always `ledcAttachChannel(pin, freq, bits, channel)`. M0a logs the timer each channel was given.
- **Notes:** played with `ledcChangeFrequency(pin, f, SPK_BITS)` then `ledcWrite(pin, duty)`. **`ledcWriteTone()` is never used,** because it forces 10 bits and 50% duty, which would break volume control.

### 4.4 Core and HAL boundary
- `pet_core` sees hardware only through these interfaces:
  - `IClock` (epoch seconds and monotonic ms)
  - `IStore`
  - `IRng`
  - `ISound`
  - `MoodLight` (`setMood(colour, pulsePeriodMs)`, `off()`): backend 1 is the green LED on GPIO22 (colour ignored, brightness and pulse only); an RGB LED backend on GPIO26 was considered (section 8; not planned, 2026-12-19)
  - the `InputEvent` and `MotionEvent` streams
- **API:** `advance(seconds)`, `apply(Command)` and `onClockStepped(oldNow, newNow)`. One deterministic 1-minute tick path serves live play, catch-up, time-warp and tests.
- Scenes only present state and issue commands. No game rule lives in UI code.

```cpp
struct PetState {               // serialised field by field, little-endian; never memcpy'd
  uint8_t  stage, form, full, joy, clean, energy, health, bond;
  uint16_t flags;               // asleep, sick, dormant, napping, paused, healthArmed, clockState(2 bits)...
  uint8_t  mossPending, snacksRecent, nuzzleToday, bondToday, reviveActions;
  uint16_t immunityMin;         // lived minutes of Sniffles immunity left
  uint8_t  traits[5];           // M6
  uint8_t  routine[24];
  char     name[9];
  uint32_t lastSimEpoch;        // wall epoch up to which the sim has run
  uint32_t stageLivedSec;       // LIVED seconds in the current stage (no wall-clock age)
  uint32_t totalLivedSec;
  uint32_t callSeenLivedSec;    // when the current call was first seen (lived time)
  uint64_t rngState;            // PCG32
  uint32_t motifSeed;
  CareLedger ledger;            // answered / unanswered seen calls, stat samples
  Settings settings;            // incl. last good TZ and quiet hours (kept across cold boots)
};
```

### 4.5 Runtime model
- **`loop()` on core 1 owns everything stateful:**
  - input polling every 5 ms (20 ms integrator);
  - IMU at 50 Hz while the screen is on (M5);
  - a fixed 33 ms logic step;
  - rendering;
  - the **sound sequencer, ticked from `loop()`**. There is no audio task.
- **NetTask (M7, or the optional M2b NTP stub):** core 0, on demand, 8 KB stack. It connects, syncs, posts the result, turns WiFi fully off and deletes itself. RIGHT is ignored during the connect.
- **Scene stack:** static, at most 4 entries. There is no `String` anywhere.
- **CPU clock:**
  - boots at 80 MHz (`board_build.f_cpu`);
  - Home, menus and headless wakes stay at 80 MHz (or 160 MHz on Home if check 4 shows that 80 misses the push budget);
  - mini-games run at 240 MHz.
  - APB stays at 80 MHz.
- **Watchdog:** stays on. Catch-up is bounded (72 h = 4,320 ticks) and timed once on the device with a `bench catchup` console command in M2b.

### 4.6 Rendering
- **Library decision gate (check 0, the first step of M0a, before any HAL code):**
  1. Make a throwaway build of the **latest LovyanGFX release, pinned exactly**, with a minimal `Panel_ST7735S` class on this exact platform (IDF 6.1 removed legacy drivers, and LovyanGFX reaches into IDF internals).
  2. It must compile, draw a swatch screen and do a DMA push.
  3. **If it fails:**
     - **Fallback A:** our own framebuffer pushed line by line through `Adafruit_ST7735` (known to build on this core; no DMA).
     - **Fallback B:** raw IDF `spi_master` DMA with Adafruit's BLACKTAB init sequence ported.
     - **Fallback C:** pin an older Arduino 3.x platform and rebuild `board_test` first.
  4. Record the decision in `hw_findings.md`.
- **Backend-independent frame path:**
  - The framebuffer is **our own `uint8_t fb[160*128]` (20 KB)**, allocated first at boot.
  - The display backend converts lines through a 256-entry RGB565 LUT into two small line buffers (160x8 px, 2.5 KB each) and pushes them.
  - Swapping backends only touches `src/hal/display*`.
- **Bus config (LovyanGFX):** `spi_host` set explicitly, `pin_sclk = 5`, `pin_mosi = 23`, **`pin_miso = -1`**, `pin_dc = 17`, CS 16, RST 9. The library's default pins are never used.
- **Panel config:**
  - **Verified:** memory 132x162, offset col 2 / row 1 in portrait (LovyanGFX `memory_width=132, memory_height=162, offset_x=2, offset_y=1`, then rotation for landscape). Clear the whole RAM at init. Re-check the frame once after porting to LovyanGFX, since its offset handling under rotation differs from Adafruit's.
  - **Verified (M0a):** `rgb_order = true` (BGR), `invert = false`; check 0 passed, LovyanGFX 1.3.1 kept.
- **Palette:** three 16-colour banks (UI and effects / environment / creature). Assets are 4bpp in flash. A custom blitter draws at 2x with a bank offset, transparency (local index 0) and horizontal flip. Night, dusk, sick tint and the evolution flash are **LUT rewrites of banks 1 and 2 only**.
- **Frame budget:**
  - A full push is 40,960 bytes. At **26.67 MHz (80/3)** that is about **12.3 ms** of wire time. At 40 MHz it is about 8.2 ms. TFT SCLK on GPIO5 goes through the GPIO matrix, so 40 MHz is the ceiling.
  - Target: **15 ms or less per full push at the verified SPI clock, measured at both 80 MHz and 240 MHz CPU** (check 4).
  - If 80 MHz misses the target, run Home at 160 MHz or push only dirty rectangles.

### 4.7 Timekeeping (game time is separate from wall time)
- **Wall clock:**
  - UNIX epoch (UTC) via `settimeofday`; never `millis()`.
  - A POSIX TZ string and the quiet hours are kept in the settings, and **survive cold boots**.
- **Game time:**
  - The sim runs from `lastSimEpoch` to `now` in 1-minute ticks, **capped at 72 h**.
  - Elapsed time is clamped at 0, so a negative gap never runs.
  - Ticks add to `stageLivedSec` and `totalLivedSec` **only while the pet is not Dormant and not paused**. Hibernation never runs ticks at all.
  - Stage timers, immunity and the "seen" clock all use lived time.
- **Rebase rule:** whenever the wall clock is set or stepped (clock-set screen, `time` console command, `settime.py`, NTP), call `onClockStepped(oldNow, newNow)`. It does `lastSimEpoch += (newNow − oldNow)`, so **the correction itself is never simulated**. Only time that the device measured with its own RTC timer (deep sleep, light sleep, awake) is simulated.
  - After a cold boot the clock starts at the last saved epoch. Setting it to the real time rebases, so zero time passes and contract 5 holds.
  - Setting the clock back 1 h changes nothing.
- **Validity on boot (simple path in v1):**

  | Reset reason | Path |
  |---|---|
  | `ESP_RST_DEEPSLEEP` with a valid RTC mirror (magic, CRC) | fast path from the `RTC_DATA_ATTR` mirror; the gap is real and is simulated |
  | **anything else**, including POWERON, EXT, SW, PANIC, the WDTs, BROWNOUT, the newer IDF 6 reasons and unknown values | load NVS; clock = last saved epoch; **approximate** clock state; yawn; clock-set screen pre-filled (2.5, 3.3) |

  Every boot logs its reason and path. The `RTC_NOINIT` panic marker is deferred to the parking lot.
- **Wake cause:** read with `esp_sleep_get_wakeup_causes()` (a bitmask; `esp_sleep_get_wakeup_cause()` is deprecated in IDF 6.1). If the TIMER and EXT bits are both set, **the button path wins**.
- **Development friction:**
  - `monitor_dtr/rts = 0` (verified in check 10).
  - Every flash resets the board. The `time <epoch>` command and `tools/settime.py` (optionally as a post-upload hook) restore the clock without simulating the gap.
- **Drift:**
  - The RTC slow clock is the **internal ~150 kHz RC** (`CONFIG_RTC_CLK_SRC_INT_RC`). Its error varies from boot to boot and with temperature.
  - Accuracy is **to be measured** (check 15), and is not promised. The acceptance fallback is the ±5% the game rules tolerate.
  - M7 adds NTP and a learned drift factor, and reports the measured result.
  - An optional time-only NTP sync can move to M2b if the user agrees to WiFi (question 11).

### 4.8 Persistence
- **Record:**
  - Header: magic `'PBLT'`, `schemaVersion`, `seq`, length.
  - Body: explicitly serialised little-endian fields.
  - Trailer: CRC32.
- **Separate NVS blobs:**

  | Key | Content | Milestone |
  |---|---|---|
  | `petA` / `petB` | pet record incl. settings, alternated (A/B) | M2 |
  | `past` | send-off lines (name, form, days) | M3 |
  | `imucal` | accelerometer offsets, neutral pose | M5 |
  | `wifi` | credentials | M7 (or M2b stub) |
  | `jrnl` | Field Journal, souvenirs | M6/M8c |
  | `corrupt` | the last bad pet blob | M2 |

- **Load:**
  1. Read both slots and drop any with a bad CRC, magic or length.
  2. Take the highest valid `seq`.
  3. Migrate if needed.
  4. If both are bad, offer a new Dewstone and keep the bad blob in `corrupt`.
- **When to write:**
  - at once: care reactions, game results, purchases, a new souvenir, calendar gifts, Send-off; a stage, sick, dormant or wandering-off change; hatch, naming, a clock or settings change; and when the screen turns off;
  - after 10 s: small gestures (pat, brush, toss, shake, snow puff), tilt Dew, check-ins, a visitor's hello, a logged unanswered call, a nap ended by a button, a first-seen season or weather;
  - ordinary minute ticks: every 10 min (user, 2026-12-22; `save_timer.h`), both this and the 10 s kind are held while a game runs (at most 2 min);
  - before deep sleep if anything changed.
- **Heartbeats** update only the RTC mirror, plus NVS when a meaningful event happened. A lost newest state restarts the pet from an older save with a rebased clock, which errs in the player's favour.
- **Migrations:** `schemaVersion` exists from day one. The golden-blob migration tests wait until a v2 schema actually exists (parking lot until then).
- **Safety habits:** `save dump` / `save load` (base64). **Never** erase flash or change the partition table without a dump.

### 4.9 Power
> **Always-on backlight (check 7, 2026-12-12).** The MCU cannot dim or switch off the backlight on this board. Consequences:
> - Brightness is fixed. The Settings "Brightness" entry and "dim at 15 s" are dropped; LEDC ch0 stays free.
> - "Screen off" = **the whole panel painted black and left driven**. `DISPOFF`/`SLPIN` were tried: a sleeping TN panel shows plain **white** with the always-on light behind it (user, 2026-12-12), so they are never used.
> - Everything in this section that holds GPIO27 off, fades the backlight in, or avoids a "backlight flash" no longer applies; it stays only for the optional mod below.
> - **Battery (M4) is hit hard:** the backlight LED keeps drawing current in deep sleep, likely tens of mA, so days of battery become hours. Before M4: measure the backlight current (check 13), then decide between (a) accepting it, (b) a hardware mod: a small transistor/MOSFET in the backlight path driven from GPIO27, or (c) staying a USB desk pet. This is a user decision; it does not block v0.9 (USB).

| State | Entered | CPU | Display / LED | Wake |
|---|---|---|---|---|
| Active | any input | 80 / (160) / 240 MHz | backlight ch0 20 kHz/10-bit, default 40% | n/a |
| Dim | 15 s idle | 80 MHz | ~15% | any press (swallowed) |
| Screen-off light sleep | 30 s idle | light sleep, 2 s timer tick | DISPOFF; **backlight and LED stay LEDC-attached at duty 0** (check 12 verifies the pins read low during light sleep; if not, they are driven by GPIO and **re-attached with `ledcAttachChannel` after each wake**) | GPIO low-level wake on 34/35/39, confirmed by the integrator; unconfirmed wakes are counted |
| Deep sleep | 3 min screen-off (in `PET_DEBUG`, not within 10 min of console use) | off | sequence below | ext0 GPIO34 low (MIDDLE), ext1 ALL_LOW {GPIO35} (LEFT; valid on the classic ESP32), timer |
| Hibernation / Pause | slide switch / Settings | n/a / normal | n/a | switch on / any press |

**Before deep sleep:**
1. Wait until all buttons are released.
2. Save if anything changed, and write the RTC mirror.
3. Send ST7735 SLPIN.
4. Detach the backlight from LEDC, write `!TFT_BL_ON_LEVEL`, then `gpio_hold_en(27)`.
5. MPU9250 sleep. AK8963 power-down: done **while the I2C bypass is enabled**, using read-modify-write on INT_PIN_CFG.
6. Speaker pin (GPIO25) written LOW and held. Amp enable off, if there is one.
7. **LED (GPIO22, digital pad):** write `!LED_ON_LEVEL`, then `gpio_hold_en(22)` and `gpio_deep_sleep_hold_en()` (or the IDF 6.1 equivalent; verified in check 13).
8. Arm ext0, ext1 and the timer.

**Wake path:**
1. `rtc_gpio_deinit(34/35)`. Read the wake-cause bitmask and the reset reason, and log them.
2. **Timer wake (headless; never runs the UI path):**
   1. Leave GPIO27 and the speaker pin **held**.
   2. The v1 heartbeat does not touch I2C at all.
   3. Restore from the RTC mirror and catch up. Update the mirror; write NVS only on a meaningful change.
   4. If a need is pending: `pinMode(22, OUTPUT); digitalWrite(22, !LED_ON_LEVEL); gpio_hold_dis(22)`, attach LEDC, pulse, then hold off again.
   5. Chirp only if the gates allow it. A chirp releases the speaker pin in the same safe order.
   6. Go back to sleep.
3. **Button wake:**
   1. Start the panel reset and init with the backlight **still held off**, while sampling the button.
   2. If the button is still held 0.5 s after the wake: draw the first frame, then `pinMode(27, OUTPUT); digitalWrite(27, !TFT_BL_ON_LEVEL); gpio_hold_dis(27)`, attach LEDC and fade in. Release the speaker pin the same way.
   3. If not: SLPIN, 1 LED blink, back to sleep.
- **Rule:** a pin is always **set to output at its off level before its hold is released**. This avoids a floating backlight glow or a speaker pop on the 96 heartbeats a day.

**Headless heartbeat budget (measured, not assumed):**
| Phase | Budget |
|---|---|
| ROM, bootloader, core init | **measure** (check 12). This core's sdkconfig already has `CONFIG_BOOTLOADER_SKIP_VALIDATE_IN_DEEP_SLEEP=y`. It also has `CONFIG_SPIRAM=y` with the PSRAM CS/CLK probe on **GPIO16/17 = TFT_CS/TFT_DC**; check 12 measures the probe time and whether it toggles the panel lines at boot. |
| `setup()` to sleep, no NVS write | 60 ms or less |
| NVS write (only on change) | about 30 ms more |
| LED pulses (only if a need is pending) | ~300 ms |
| Chirp (only if allowed) | 150 ms |

- **Heartbeat interval:** 15 min with a need pending, 60 min when content or in quiet hours, 2-4 h on low battery (M7).
- **Energy estimate:** about 0.7 mAh/day for heartbeats. The **sleep floor dominates**.

**Wake-source trade-offs:**
- RIGHT (GPIO39) cannot wake from deep sleep. A ULP poller is in the parking lot.
- ext0 keeps RTC_PERIPH on. M4 compares ext0+ext1 with ext1-only.
- If the MPU INT pin reaches GPIO32/33, motion wake would need an ext1 redesign (parking lot).

**GPIO36/39 erratum (triggered by powering the SAR ADC, not only by WiFi):**
- No edge interrupts on 39.
- RIGHT is **flushed and ignored for 20 ms around every ADC read** (battery, M7), around the hatch entropy call (5.2) and during WiFi connects.
- Light-sleep wakes are confirmed by the integrator. Spurious wakes are counted in the 24 h soak, and their cause is recorded as **unconfirmed** until measured (the ADC is off in light sleep).

### 4.10 IMU (MPU9250 / AK8963)
- Own register-level driver, about 150 lines, reused from `board_test`.
- I2C always uses `Wire.begin(pins::I2C_SDA, pins::I2C_SCL, 400000)`.
- **v1 (M5):**
  - accelerometer at 50 Hz while the screen is on;
  - gyro off (rock-to-sleep is in M5b);
  - AK8963 powered down at init, through the bypass;
  - die temperature read on demand (console `temp`; section 8, Room temperature);
  - MPU sleep before deep sleep.
- **Wake-on-motion flag (parking lot), with its fixes recorded now:**
  - Configure INT_PIN_CFG by **read-modify-write**, so that BYPASS_EN survives (or power the AK8963 down first). Set LATCH_INT_EN = 1 and INT_ANYRD_2CLEAR = 0.
  - After arming, **wait until the board has been still for 2-3 s, then read INT_STATUS once** to clear any latch from being put down.
  - The heartbeat reads INT_STATUS first. Register retention and I2C bus recovery are part of check 17.
- **INT pin:** probed read-only (check 18). v1 never depends on it.

### 4.11 Budgets
| RAM (~300 KB free at boot) | Budget |
|---|---|
| own 8bpp framebuffer | 20 KB (allocated first) |
| line buffers and DMA | ~5-8 KB (measure) |
| PetState, scenes, sequencer | < 6 KB static |
| NetTask (transient) | 8 KB stack; WiFi 50-70 KB |
| **Targets** | free heap ≥ 200 KB after boot without WiFi; with WiFi: free > 80 KB and largest block > 40 KB; back to baseline within 2 KB after WiFi off |

| Flash (size from check 2) | Budget |
|---|---|
| Art: ~10 frames per form at 4bpp (20x14 = 140 B, 28x20 = 280 B), 5 v1 forms, plus Dewstone, the 8-frame evolution, icons, 2-3 backgrounds | < 60 KB |
| Font and sound tables | < 10 KB |
| App slot | `default.csv` gives 2 x 0x140000 (1.25 MB) plus a 64 KB coredump partition. **At the end of M1b a throwaway WiFi+SNTP stub build measures the real app size.** If it is above ~85% of the slot, switch to a custom table (fewer or larger app slots) **that keeps NVS at 0x9000 / 0x5000**, so the pet survives the switch. The table is frozen after that. |

---

## 5. Asset and sound pipeline

### 5.1 Art
- **Ownership: decided.** Claude creates all art. The user reviews it on the device. Art has its own milestone lines (Art A and Art B in section 6).
- **Art direction: soft, fluffy and cute.**
  - Plump, rounded pebble shapes instead of hard angular stone. The silhouette stays wider than tall.
  - The body is covered in a soft, felt-like lichen fuzz, shown with a dithered, fluffy edge, so it reads like a plush toy. It covers the whole body, so it is not a head ornament (1.2).
  - Pastel ramps with warm highlights; outlines in soft blue-violet, never black.
  - The crack-eyes become happy glinting crescents when content, so the face reads cute without dot eyes or blush cheeks.
  - Big, squashy animations: squash-and-stretch on hops and a slow "breathing" puff of the fuzz.
  - The cleaning mechanic stays separate from the fuzz: grit and dry leaves stick to the fluff and are brushed off. Moss patches are renamed to **burrs**, so "fluffy" and "dirty" never look the same.
  - Every sheet still passes the originality checks in 1.6.
- **Tools:** LibreSprite, Piskel or Aseprite (the CLI path comes from the `ASEPRITE` environment variable if installed).
- **Template:** 160x128, with zone guides and 2 px margins on a locked layer. 2x chunky grid, so the stage is 80x48 logical pixels.
- **Source format:** indexed PNG sheets plus a JSON sidecar with frame size, tags (`idle`, `blink`, `eat`, `happy`, `sad`, `sleep`, `refuse`), durations and hotspot.
- **Frame plan per form (v1): about 10 frames.**
  - idle 2, blink 1, eat 2, happy 2, sad 1, sleep 1, refuse 1 (= 10).
  - sick = the idle frames plus a LUT tint and a shiver offset.
  - dizzy = an overlay (spiral cracks) on idle.
  - nuzzle = the happy frames shifted toward the glass.
  - Moss patches and crystals are small overlay sprites. The shared evolution is 8 frames. Dormant reuses the sleep frame plus the leaf-blanket overlay.
- **Palette:** `art/palette.gpl`, 3 banks of 16; index 0 is transparent.
  - **Creature bank:** 2 blue-violet outline darks, a 3-step stone ramp, strata tone, wet highlight, eye glint, seam colours (amber, pale blue, coral, lavender), crystal accent.
  - **Environment bank:** dusk and night ramps, moss teal, water, waterline foam, glow-specks.
  - **UI bank:** text, soft-key fill, warning red, highlight white, particles.
- **M0 shortcut:** the first Pebbling frames are hand-written C arrays (2 idle frames plus a blink).
- **`tools/pack_assets.py` (M1c).** It uses Pillow in PlatformIO's penv (`%USERPROFILE%\.platformio\penv\Scripts\python -m pip install pillow`), runs as `extra_scripts = pre:`, and:
  1. rebuilds only when a source hash changes;
  2. fails the build with the x,y of any off-bank pixel;
  3. crops each frame and stores its offset;
  4. packs to 4bpp and tags each asset with its bank;
  5. emits `src/gen/assets.{h,cpp}`;
  6. writes `build/preview.png`.

### 5.2 Sound
- **Output:** LEDC square wave on **channel 8 (group 1, alone)**, from a non-blocking sequencer ticked in `loop()`.
- **Per note:** `ledcChangeFrequency(pin, f, 10)` then `ledcWrite(pin, duty)`. `ledcWriteTone` is not used.
- **Notation:** `sound/*.txt` (`T150 O5 L8 C E G >C4`), packed into `{freq, ms}` arrays.
- **Cues (M1b, ~8):** UI tick, confirm (rising major 3rd), back (falling), refuse (low buzz), eat (3 crunch bursts), happy (motif up), hungry call (first two motif notes), sneeze (noise sweep).
- **Motif:**
  - 5 notes from a pentatonic scale over 2 octaves, generated from the pet's PCG seed;
  - starts on the tonic, largest leap a 5th, ends on the tonic or the 5th;
  - cues are variations of it.
- **Signature interval:** a rising perfect 4th then a major 2nd, used in the boot sound, the hatch and the evolution.
- **Range:** 800-3500 Hz.
- **Volume:** Loud = 50% duty (512/1024), Soft ≈ 12% (~128/1024), Mute. DAC volume is in the parking lot.
- **Pop and hiss:** candidate pins on `INPUT_PULLDOWN` until check 1. Then the speaker pin uses the safe output-then-release order, is held in sleep, and stays at duty 0 while silent.
- **Hatch entropy:**
  1. With radios off and no ADC or I2S in use: `bootloader_random_enable()`, `esp_fill_random()`, `bootloader_random_disable()`. If that header is not exposed on this core, use `esp_fill_random()` alone.
  2. Flush RIGHT for 20 ms afterwards (erratum, 4.9).
  3. Mix in `micros()` from the hatch-touch press and the boot time.
  4. Seed PCG32.

---

## 6. Milestones

An "evening" is about 2-3 focused hours. Every milestone ends with something charming on the desk.

| Milestone | Name | Evenings | Status (2026-12-19) |
|---|---|---|---|
| M0a | Foundation (incl. LovyanGFX gate) | 1-2 | done |
| M0 | It breathes | 3-4 | done |
| Art A | Pebbling and Dewstone art set (~10 frames plus Dewstone) | 2-3 | done |
| M1a | Core and tests | 4-5 | done |
| M1c | Scenes and packer | 4-5 | done, except the PNG packer (the generator emits C) |
| M1b | Knows its name | 4 | done (no sound: speaker removed) |
| M2 | Remembers me (save and clock) | 4-5 | done |
| M2b | Survives resets (dev tools, life runs) | 3-4 | mostly done |
| Art B | Child, Brightstone, Cobble (~10 frames each) plus 8-frame evolution | 5-7 | done |
| M3 | Grows up (incl. Send-off) | 3-4 | done |
| **v0.9 "desk pet on USB"** | release after M3: fully playable, saved and kind on USB power | **~33-43** | reached |
| M3b | Echo Glow (was Echo Song) | 2 | done |
| M4 | Lives in my pocket | 5-6 | not started (battery blocked by the always-on backlight) |
| M5 | Reacts to me (tilt, shake, face-down) | 5-6 | done, except recorded walking traces |
| **v1 (through M5)** | | **45-57; plan ~55-60 with slack** (about 6-8 months at 2 evenings a week) | |
| M5b | Rock-to-sleep and Drip Catch | 4-5 | done |
| M6 | Has a personality | 4-5 | done |
| M7 | Knows the time and its battery | 3-4 | time done (WiFi NTP); battery not started |
| M8a | Elder and graduation | 6-8 | done |
| M8b | Second axis: teen, Skimmer, Driftle | 6-8 | done (silhouette check: user task) |
| M8c | Journal, souvenirs, wandering off | 5-6 | done (16 h, 3 gentle actions) |
| M8d | Dew and shop | 3-4 | done |

**Parking-lot rule:** nothing from section 8 starts until **v1 has been in daily use for 1 week**, in the use mode the user chose (USB desk or battery). After that, take one item at a time.

### Hardware checks
| # | Check | How | Needed by |
|---|---|---|---|
| 0 | **LovyanGFX on platform 9.0.0 / IDF 6.1.1**: compiles, swatch, DMA push; or choose a fallback (4.6) | throwaway build | M0a |
| 1 | ~~Speaker pin~~ **n/a: speaker removed 2026-12-12** (was GPIO25) | `board_test` beep | M1b |
| 2 | Flash size and mode, **chip revision and package** as esptool reports them | `pio pkg exec -p tool-esptool -- esptool --port COM4 flash-id` (and `chip-id`) | M0a |
| 3 | Orientation: long edge above the buttons | arrow test | M0 |
| 4 | Panel 128x160 vs 132x162, offsets (**done: 132x162 RAM, col 2 row 1**), RGB order (**BGR**), invert (**off**); full push **12.5-13.1 ms** (SPI-bound); **40 MHz SPI glitches, 26.67 MHz is final**; CPU 80 MHz by default (240 MHz from 2026-12-12 to 2026-12-21; `perf` sweep in docs/hw_findings.md); 26.67 vs 40 MHz; **push time at 80 and 240 MHz CPU** | swatch and border test, timed push | M0 |
| 5 | Free heap and largest block after the framebuffer | log | M0 |
| 6 | Button bounce; external pull-ups on 34/35/39 | edge log | M0 |
| 7 | ~~Backlight level and polarity~~ **Done 2026-12-12: the backlight is wired always-on.** LEDC on GPIO27 (2-100 %) and plain GPIO27 low/high change nothing; free pins 4, 14, 21, 26, 32, 33 driven low change nothing. See "Always-on backlight" in 4.9 | LEDC sweep, GPIO toggle, pin probe | M0 |
| 8 | ~~LEDC isolation and tone sweep~~ **n/a: speaker removed 2026-12-12** | look, listen, log | M1b |
| 9 | LED: **`LED_ON_LEVEL`**, PWM range | quick test | M1a |
| 10 | Reset behaviour: monitor reset with dtr/rts = 0; reasons reported (flash, monitor, switch, crash, WDT, any new IDF 6 values) | boot log | M2b |
| 11 | Slide switch: does USB bypass it? does it charge while off? | observe | M2b |
| 12 | Deep sleep: ext0 34 and ext1 {35}; wake-cause bitmask; **no visible backlight flash and no speaker pop on timer heartbeats**; panel state after wake (RST on GPIO9); **wake→hold confirm and hold confirm→first pixel (target ≤ 300 ms)**; boot-to-setup on timer wake; **PSRAM probe time and any toggling of TFT CS/DC at boot**; LEDC pins at duty 0 read low during light sleep | power-lab sketch | M4 |
| 13 | Sleep-current floor, step by step: defaults → MPU asleep → panel SLPIN + backlight held → speaker held / amp off → **GPIO22 held off** → SD in vs out → ext0+ext1 vs ext1-only. Read the LDO marking. **Fallback if there is no µA meter:** estimate from a full-battery run-down time | multimeter in series, or run-down | M4 |
| 14 | GPIO39 spurious light-sleep wakes over 24 h (cause: unconfirmed) | counter | M4 |
| 15 | RTC drift over 8-24 h of deep sleep vs PC time; repeated over several boots and a warm/cool case | `time` log | M4 |
| 16 | IMU axis signs vs screen; noise floor | `imu rec` | M5 |
| 17 | WOM latch (post-v1): INT_PIN_CFG read-modify-write keeps BYPASS_EN; settle-and-clear before sleep; registers survive; I2C OK on wake | readback, carry test | parking lot |
| 18 | MPU INT wiring: reads GPIO 21, 32, 33, 36 (and 26 if not the speaker). Never 0/2/12; never drive outputs. Also notes whether **GPIO36 is free** for VBAT | probe sketch | M5 |
| 19 | VBAT divider pin: **GPIO36 preferred**; GPIO33 only if the 32 kHz crystal mod is dropped (that mod needs 32/33). Recorded in `hw_findings.md` | probe | M7 |
| 20 | GPIO39 phantom lows during a WiFi connect **and around ADC reads** | count | M7 |

### M0a "Foundation" (1-2 evenings)
- **Features:**
  - `git init` with a `.gitignore`.
  - **Pin `espressif32@9.0.0` in `board_test`, rebuild it and flash it once** to confirm the baseline.
  - **Check 0 (LovyanGFX gate) first; decide the display backend.**
  - `firmware/` with both envs (4.2).
  - Host gcc (MSYS2 UCRT64 or `winget install BrechtSanders.WinLibs.POSIX.UCRT`) on PATH.
  - `board_pins.h` with its warnings and levels.
  - `pet_core` interfaces plus one Unity test.
  - `setup()` puts the speaker pin (25) on `INPUT_PULLDOWN` and blinks the LED.
  - Check 2.
  - `hw_findings.md` and `originality.md` only.
- **Done when:**
  - The backend decision is recorded.
  - `pio test -e native` is green.
  - The board prints "hello" with the free heap and the LEDC timer map.
  - The monitor-reset behaviour is noted.
  - Everything is committed.

### M0 "It breathes" (3-4 evenings)
- **Features:**
  - Display backend, own framebuffer, 3 palette banks, blitter.
  - Checks 3-7.
  - Hand-written Pebbling (flat river stone, crack-eyes, glow-seam): a breathing bob and a random blink at ~8 fps on the riverbank.
  - Three-zone layout; soft-key cells light while a button is held.
  - ~~Backlight on ch0~~ (not possible: always-on backlight, check 7).
  - Serial log of fps, push time, heap and largest block.
  - **Silhouette freeze and the first silhouette check** against the named list (1.6).
  - Art ownership decided.
- **Done when:**
  - There is no flicker.
  - **A side-by-side photo of the 16-swatch screen, viewed head-on next to the palette file, is committed** and every swatch is distinguishable.
  - Buttons light the correct cells.
  - Full push ≤ 15 ms at the verified clock, at 80 and 240 MHz (or the 160 MHz / dirty-rect decision is recorded).
  - About 8 fps idle.
  - The silhouette check is written up per name.

### Art A (2-3 evenings)
- Pebbling (~10 frames per 5.1) and the Dewstone (3-4 frames: dark, flicker, rising, eyes open).
- `world_bible.md` (one page) is started.
- Provenance lines written.

### M1a "Core and tests" (4-5 evenings)
- **`pet_core` features:**
  - stats and decay including daydreaming;
  - moss events;
  - auto-nap with its start and end rules;
  - Energy clamp;
  - need calls with priority;
  - seen-signal unanswered calls;
  - actions Pantry, Brush, Bed and Mend;
  - Sniffles with arming and immunity;
  - Dormant and revive (gentle actions; revive values);
  - lived-time stage clock;
  - `onClockStepped`.
- **Native tests:**
  - decay and clamping, catch-up equivalence, priority;
  - gesture layer (click, long, repeat, chord window, Nuzzle vs mute chord);
  - **contracts 3, 6, 7 and 8**.
- **Serial console:** `stat`, `set`, `warp`, `ff`, `heap`, `time`, `led`.
- **Done when:** all native tests pass, and `warp 60` on the device shows calls in priority order (log only, minimal debug screen).

### M1c "Scenes and packer" (4-5 evenings)
- **Features:**
  - `pack_assets.py` with the Art A frames moved to PNG.
  - Scenes: Home (bubble, one-press MIDDLE, L peek, R menu), Carousel, Pantry, Brush, Bed, Mend, Status, Settings (volume placeholder).
  - Mood cues: posture and eyes, then seam pulse, then seam colour.
  - Animations from the 10-frame set plus overlays (sick tint, Dormant blanket).
  - Screen off (black + DISPOFF/SLPIN) at 30 s; no dimming (always-on backlight, 4.9).
- **Done when**, in 20 minutes of real play, all of these are observed:
  - eat, refuse when full, a moss event, a brush clear;
  - a hungry call and a bored call in priority order;
  - Sniffles appears and is cured by tea plus a rest;
  - Dormant (forced via `set`) revives after 3 gentle actions;
  - the Bed scene;
  - the packer rejects an off-palette pixel with its x,y.

### M1b "Knows its name" (4 evenings)
- **Features:**
  - Dewstone hatch (3-5 min, with nudge interactions) and entropy mixing.
  - Name picker.
  - **Three Leaves.**
  - Sound v0 on ch8 (once check 1 is done): ~8 cues, motif, Loud/Soft/Mute, the mute chord.
  - Nuzzle with the Bond cap; Bond greeting.
  - Routine histogram (data only).
  - LED patterns on ch2.
  - **WiFi+SNTP stub build to measure app size; partition table frozen (4.11).**
  - `ram_budget.md` started.
- **Done when:**
  - Two pets hatched on identical cold boots have **different motifs and different RNG states** (logged).
  - Three Leaves can be won by tracking.
  - Check 8 passes.
  - The partition decision is recorded.

### M2 "Remembers me" (4-5 evenings)
- **Features:**
  - Epoch clock with the **pre-filled clock-set screen** (Hour → Minute → Day; Skip leads to the approximate clock).
  - Remembered TZ and quiet hours.
  - Rebase rule.
  - Hibernation path.
  - **Settings → Pause.**
  - Catch-up capped at 72 h.
  - Quiet hours and bedtime.
  - NVS A/B with the save policy.
  - RTC mirror.
  - PCG32 state saved.
  - `save dump` / `save load` / `save stress`.
  - `smoke_test.md` started.
- **Done when:**
  - Pulling USB mid-play and replugging resumes the pet with zero stat loss after the clock is set.
  - Reflashing keeps the pet.
  - A resume after a cold boot takes 4 button presses or fewer on the clock screen.
  - Pause for 1 h gives no change.
  - The quiet-hours tests across midnight pass in all three clock states.

### M2b "Survives resets" (3-4 evenings)
- **Features:**
  - Reset-reason logging on the simple path (4.7).
  - Developer menu.
  - `tools/settime.py`.
  - `bench catchup`.
  - **Player-profile life runs (contracts 1, 2, 4 and 5 with the extended revive assertion).**
  - Checks 10-11.
  - **Optional (1 evening, if question 11 is yes):** a time-only NTP sync on button wakes, at most once a day.
- **Done when:**
  - **Pulling the power during `save stress` 20 times never loses the pet.**
  - Every reset path logs its branch.
  - All contract tests pass.

### Art B (5-7 evenings)
- Child, Brightstone and Cobble (~10 frames each) and the 8-frame evolution.
- Dream-hint silhouettes (reuse the black silhouettes).
- **Second silhouette check** and the name search for the adult forms, written up per name.

### M3 "Grows up" (3-4 evenings) → v0.9 release
- **Features:**
  - Child stage (96 h lived) and the adults chosen by the answered ratio and stat average.
  - Per-stage ledger.
  - Evolution sequence.
  - Night, dusk and sick LUT swaps on banks 1 and 2 only.
  - Dream hints.
  - Routine "waiting at the edge".
  - **Send-off and "Start a new Dewstone"**, with the `past` blob.
  - Dev commands `evolve` and `age`.
- **Done when:**
  - Native life tests end in the expected forms.
  - Using `warp` and `age`, a device life from Dewstone to Send-off runs in under 15 minutes, and both adults can be reached on purpose.
  - UI colours never change during LUT swaps.
  - **v0.9 is tagged:** the user lives with it on USB.

### M3b "Echo Song" (2 evenings), built as Echo Glow
- Echo Song from the motif (built as light sequences: Echo Glow, no sound).
- **Done when:** a 3-note phrase can be repeated and 5 notes are reachable, and the cue sound always matches the motif generator test.

### M4 "Lives in my pocket" (5-6 evenings)
- **Features:**
  - Power manager (4.9): light sleep with confirmed wakes and the counter; deep sleep on ext0+ext1.
  - Wake-causes bitmask.
  - **Safe hold-release order.**
  - Parallel panel init during the hold check.
  - Headless heartbeat.
  - LED calls; gated chirps.
  - GPIO22 held in deep sleep.
  - `PET_DEBUG` keep-awake.
  - Checks 12-15.
- **Done when:**
  - 24 h on battery (or on USB if that is the chosen use mode, with the sleep current from the check 13 fallback): the pet is intact, LED calls were seen, and no spurious wake was ever acted on (the count is logged).
  - **Hold confirmation to first pixel ≤ 300 ms** (wake-to-confirm also logged).
  - No visible backlight flash and no audible pop over 10 observed heartbeats.
  - Sleep currents (or the run-down estimate) and the measured drift are in `hw_findings.md`.

### M5 "Reacts to me" (5-6 evenings)
- **Features:**
  - Motion service (accelerometer 50 Hz; `MotionGestures` in `pet_core`).
  - **Tilt to roll, shake to dizzy (Joy -5, never harmful), face-down for 2 s = Bed.**
  - `imu rec` CSV recording with replay in native tests.
  - `imucal` blob.
  - 150 ms lockout.
  - Checks 16 and 18.
- **Done when:**
  - **0 false triggers across 10 recorded walking traces and 10 button-pressing traces.**
  - **At least 9 of 10 intended performances of each gesture are recognised.**
  - **v1 is complete:** one full day of normal use in the chosen use mode with all v1 features on.

### M5b "Rock-to-sleep and Drip Catch" (post-v1, 4-5 evenings)
- Rock-to-sleep: a 0.4-1.5 Hz swing scored for consistency, the eyelid drowsiness meter, gyro on only while rocking.
- Drip Catch.
- **Done when:** the same false-trigger and recognition targets as M5 are met, and Drip Catch is completable with both tilt and buttons.

### M6 "Has a personality" (4-5 evenings)
- Traits (Curious, Playful, Shy, Hungry-hearted, Calm), each with an idle animation, a favourite food and a favourite game, and up to ±15% on decay (built: ±10 %).
- Chronotype.
- Original 5x7 font (done 2026-12-16, `src/hal/font5x7.h`).
- Journal v0.
- **Done when:** two fresh pets with different traits show **at least 2 different idle animations and different favourite foods** within 5 minutes, and their motifs differ.

### M7 "Knows the time and its battery" (3-4 evenings)
- NTP via NetTask with the drift factor.
- Battery gauge on the check 19 pin, with RIGHT flushed around reads.
- Low-battery rules: below 3.6 V no radio or sound; below 3.45 V save and enter button-only sleep.
- Checks 19-20.
- **Done when:**
  - Measured drift between syncs is reported, and the clock is within ±5% of real elapsed time.
  - Heap targets are met with WiFi.
  - No phantom RIGHT presses during a sync or ADC reads.
  - The battery glyph tracks a discharge.

### M8a "Elder and graduation" (6-8 evenings)
- Elder form; graduation with trait inheritance; replaces the v1 Send-off.
- **Done when:** a warped life reaches the Elder, graduates, and the new Dewstone shows the inherited trait.

### M8b "Second axis" (6-8 evenings)
- Teen look, Skimmer and Driftle, third silhouette check.
- **Done when:** the profile life runs reach all 4 adults on purpose, and the silhouette check passes. (Now 6 adults: `contract_all_six_adults`.)

### M8c "Journal, souvenirs, wandering off" (5-6 evenings)
- Field Journal, souvenirs.
- **Wandering off = Dormant for more than 48 h while powered.** Two check-ins on 2 different days bring it back with a souvenir. (As built: 16 h, and 3 gentle actions bring it home.)
- **Done when:** a native test covers the Dormant → wandered → return path, and the journal survives a reflash.

### M8d "Dew and shop" (3-4 evenings)
- Dew collected by carrying the board around (needs the WOM flag from the parking lot) or by daily routine. Small shop (foods, toys, room palettes).
- **Done when:** dew is earned through 2 original routes and spent in the shop, and the purchases persist.

### What is next (2026-12-19)
1. Battery (M4/M7): blocked by the always-on backlight (a transistor on the backlight from GPIO27, or accept the drain).
2. Originality: the friend silhouette test and reverse image search (user task).
3. Recorded walking traces for the M5 false-trigger criterion.

---

## 7. Testing strategy

### 7.1 Native unit tests (`pio test -e native`, before every commit)
They use a FakeClock and a seeded PCG32. Coverage:
- **Stats:** decay including daydreaming and half rate; clamping; moss cap; snack refusal; auto-nap start and end; Energy 0; games refused below 15.
- **Catch-up:** `advance(10h)` equals 600 steps; the 72 h cap; negative elapsed time clamped; a tick-count bound.
- **Clock:** rebase on set and step; cold boot plus set 5 days later gives no decay or aging; stepped back 1 h gives no change; lived time frozen while Dormant or paused.
- **Needs:** thresholds; priority; **LED-only signals never count as seen**; unanswered after 90 min seen; paused while asleep, in quiet hours or paused.
- **Time of day:** quiet hours across midnight and DST, in all three clock states.
- **States:** Sniffles arming, hysteresis and immunity; Dormant and revive values; branching on the answered ratio; routine histogram; Bond caps; Send-off.
- **Persistence:** round-trip; CRC fallback; both slots bad leads to a new Dewstone plus `corrupt`; separate blobs never touch the pet keys.
- **Input:** gesture layer from scripted bounce patterns.
- **Motion:** recorded traces (M5).
- **Sound:** motif constraints and determinism.

### 7.2 Balancing contract and life runs
- The 8 contract items in 2.9 are named tests (`contract_attentive`, `contract_busy_worker`, `contract_revive_recovers`, `contract_clock_rebase`, ...).
- **Profile life runs** script whole lives: attentive, busy worker, weekend-only, away a week (powered), switched off, paused, no-clock owner.
- No profile ever reaches a permanent bad outcome or a sick loop.
- Change the numbers until the tests pass, never the other way round.

### 7.3 PC tools
- `sim_cli` (optional, only if tuning drags): a headless `pet_core` runner with CSV output.
- The SDL simulator is shelved.
- A `save dump` (including the RNG state) replays exactly in tests.

### 7.4 On-device checks
- **Console, developer menu and overlay:** `PET_DEBUG` only.
- **`docs/smoke_test.md`, from M2 on:** wake paths, push time and fps, heap, reset paths, the 20x power pull, spurious-wake count, the 24 h soak (M4), WiFi heap (M7).
- **Living test:** from v0.9 the user raises a real pet. Every bug gets a native regression test from the dumped save.
- **Hardware regression:** `board_test`, pinned to the same platform, stays the known-good reference.

---

## 8. Out of scope for v1 / later ideas (the parking lot)

Nothing here starts until v1 has been in daily use for 1 week.

- **Life and content:** M5b-M8d content (done); extra species; more than 3 mini-games (done: 7).
- **Deferred from v1 to cut scope:**
  - the WOM "carried around" flag (with the check 17 fixes already specified in 4.10);
  - golden-blob migration tests (once a v2 schema exists);
  - the `RTC_NOINIT_ATTR` panic marker and counter (v1 uses the simple "any non-deep-sleep reset → NVS + approximate clock" path);
  - the host/device timing-factor test (v1 times catch-up once with `bench`).
- **Connectivity:** ESP-NOW visits (built 2026-12-24: Friends, Feature 7; not yet tried between two Pebblits), a WiFi sync web page and backup (done: the phone portal), OTA (specified: Feature 6). **BLE is never used.**
- **Hardware features:**
  - ULP poller so RIGHT can wake from deep sleep;
  - MPU INT motion wake (ext1 redesign);
  - 32 kHz crystal mod: **needs GPIO32/33 (XTAL_32K_P/N), which conflicts with a VBAT divider on 33 and with 32 as a probe or mod pin**; only viable if VBAT is on GPIO36;
  - DAC synth and DAC volume;
  - magnetometer games; pedometer; auto-rotate (done: Rotate 180 auto); tap-Nuzzle (done: pat-pat); free-fall startle (done as toss & catch).
- **Toolchain:**
  - the SDL simulator;
  - a pioarduino `custom_sdkconfig` build to **disable the PSRAM probe** (only if check 12 shows it glitches TFT CS/DC or costs real boot time);
  - a deep-sleep wake stub.
- **RGB mood LED (not planned, user 2026-12-19; kept for reference):**
  - Part: one WS2812B or SK6812 (a "mini" or 2020 size fits best). It replaces the green LED as the mood light; the seam colours in 1.4 map directly to it.
  - Data pin: **GPIO26** (free, not a strapping pin). Driven by the ESP32's RMT peripheral, with the Adafruit NeoPixel library or FastLED (FastLED already works in the user's `esp32-rgb-ring` project).
  - Power: from 3.3V for a single LED at low brightness is usually fine. WS2812B is specified from 3.5V, so SK6812 is the safer choice at 3.3V. From 5V/VBAT, 3.3V data can be marginal and may need a level shifter or a series diode on the supply.
  - Battery: a WS2812 draws about 0.5-1 mA even when dark. On battery, its power must be switched off in deep sleep (a small P-MOSFET on a free GPIO such as 32 or 33).
  - Code: a second `MoodLight` backend; no game-logic change.
- **Room temperature (idea, 2026-12-22; only the console command `temp` is built; first readings 2026-12-23):**
  - Sensor: the **MPU9250's own die sensor**, not the ESP32's. The classic ESP32's `temperatureRead()` is uncalibrated, follows the chip's own heat, and on many chips is stuck at 53.3 °C.
  - Read: `imu::readTemp()` reads `TEMP_OUT` (0x41-0x42) on demand, so the 50 Hz accel read stays as it was. °C = raw / 333.87 + 21. Our `PWR_MGMT_1` value (0x01) leaves the sensor on.
  - Limits: it reads the inside of the case, so warmer than the room (ESP32, WiFi, always-on backlight); it needs an offset (about 15.6 °C, give or take 0.3 °C, from two pairs of readings at 22.2 and 23.0 °C). No readings while the IMU sleeps (screen off).
  - First readings: 37.5-38.1 °C in the case, about the same after 30 s of WiFi. Over an hour with the screen on: level at 38.1 °C from minute 20, single readings within about 0.4 °C of that (docs/hw_findings.md).
  - Next step: check that the offset holds in a clearly colder or warmer room (a few °C away from 22-23 °C), then log `temp` over longer runs: WiFi on, and held in a hand (does `raw` rise?). The screen turns off 30 s after the last input and `temp` does not count as input: send `btn l` once if it is off, wait a second, then `go settings` before each `temp`, at least every 25 s (on Home, handling the case plays with the pet). For WiFi on, send only `portal open` and `temp`: the portal holds the screen on until it closes (5 idle min), and any `go` closes it. The readings decide which ideas below are realistic.
  - Ideas: basks or gets sleepy in a warm room, huddles or puffs frost breath in a cold one; a warm-hand cuddle moment (least certain: slow, and through the case); "Riverbank: 22 °C" on Status → Life; Journal firsts such as "the coldest night we shared". **Never a penalty** for a cold or hot room.
- **Never:** microSD as a dependency; permanent death; network-required play.

---

## 9. Risks and mitigations

| Risk | Impact | Mitigation |
|---|---|---|
| Core/library mismatch (platform 9.0.0 = Arduino 4.0.0 / IDF 6.1.1; LovyanGFX untested there) | High | Platform pinned in both projects; check 0 decides the backend before the HAL is written; own framebuffer makes the backend swappable; 3 documented fallbacks |
| Originality: design drifts toward Chao, Pikmin, rock monsters or Bandai babies | High (ethical, legal) | No head ornaments; stone-specific signature traits (flat silhouette, crack-eyes, seam, waterline); named comparison list with written results; friend plus reverse-image search at each silhouette check; Flintkit renamed; trademark never shown |
| A save bug, brown-out or erase kills the pet | High | A/B slots, CRC, seq; explicit serialiser; separate blobs; `save dump`; 20x power-pull test; Dormant instead of death; rebase keeps errors in the player's favour |
| Schedule slip kills motivation | High | Re-estimated at 45-57 evenings; **v0.9 desk pet after M3**; M1 and M2 split; scope cut to post-v1 items; something on the desk every milestone |
| Art has no owner or is too big | High | Ownership decided in M0; ~10 frames per form; Art A and Art B lines with estimates; overlays and LUT tints; 2 adults in v1 |
| Time model punishes the player (cold boot, clock set, NTP step) | High (trust) | Game time separate from wall time; rebase rule; lived-time aging; negative gaps clamped; contract 7 |
| Neglect recovery turns into a sick loop | Medium | Revive values; hysteresis at 45; 18 h immunity; cure gives Health +15; extended contract 5 |
| Absent player gets unanswered calls from LED-only signals | Medium | Only seen signals count; Joy daydreaming; worked check covers Fullness, Energy, Clean and Joy |
| Pause via the slide switch is annoying or bypassed by USB | Medium | Pre-filled clock screen (2-4 presses); remembered TZ and quiet hours; approximate clock state; software Pause; optional early NTP |
| LEDC timer sharing or forced tone resolution | Medium | Unique freq+bits in group 0; speaker alone on ch8; `ledcChangeFrequency` + `ledcWrite`; check 8 logs the timers |
| Backlight flash or speaker pop on heartbeats | Medium | Output-at-off-level before releasing a hold; timer wakes keep 27 and the speaker held; check 12 |
| Default Arduino pins grab the LED or the I2C bus | Medium | Explicit pins everywhere; warning in `board_pins.h`; `pin_miso = -1` |
| Wake latency target unrealistic | Low-Medium | Metric is hold-confirm → first pixel ≤ 300 ms; panel init runs during the hold check |
| PSRAM probe toggles TFT CS/DC at boot | Low-Medium | Measured in check 12; `custom_sdkconfig` to disable it is in the parking lot |
| GPIO36/39 erratum (ADC, WiFi) | Medium | Polled integrator; RIGHT flushed around ADC reads, entropy and WiFi; wake confirmation; spurious-wake cause recorded as unconfirmed |
| Deep-sleep floor dominated by board parts | Medium | Step-by-step check 13 including GPIO22 hold; run-down fallback without a µA meter; "desk pet on USB" mode accepted |
| Frame push too slow at 80 MHz | Low | Measured at 80 and 240 MHz; 160 MHz on Home or dirty rectangles |
| RC slow-clock drift | Low-Medium | Measured (check 15), not promised; ±5% rule tolerance; NTP in M7 (or the M2b stub) |
| App outgrows the 1.25 MB slot with WiFi | Low-Medium | WiFi stub size measured in M1b; partition chosen with NVS fixed at 0x9000/0x5000 |
| Process overhead for a solo hobbyist | Medium | 2 docs at start, others when needed; M0a at 1-2 evenings; deferred migration and panic tests |
| Heap pressure with WiFi | Low | Framebuffer first; static scenes; targets checked by `heap` |
| Windows toolchain friction | Medium | gcc and a green test in M0a; Pillow command documented |

---

## 10. Open questions for the user

1. ~~Speaker~~ **Obsolete:** the speaker was removed. (Was: the pin is confirmed as GPIO25. Do you hear a pop at boot or an idle hiss? (This only matters for M1b sound.))
2. **Other pin findings:** MPU INT, a VBAT divider, LED polarity, backlight polarity, and whether GPIO36 is free on the header.
3. ~~Platform~~ **Answered:** keep the pin (see Decisions).
4. ~~Flash and chip~~ **Answered:** esptool was run (hw_findings check 2). (Was: may I run `esptool ... flash-id` / `chip-id` on COM4 at the start of M0a?)
5. **Slide switch:** with USB plugged in, does the board stay on when the switch is off, and does it charge?
6. ~~Names~~ **Answered:** all accepted; the game is called Pebblit.
7. **Daily rhythm:** quiet hours start at 19:00 (answered). **Still open:** when should they end (07:00 assumed), and what check-in pattern do you expect?
8. **Use mode:** USB first, battery probably later (answered). **Still open for M4:** do you have a multimeter that can measure µA? (Without one, check 13 uses a run-down estimate.)
9. ~~Art~~ **Answered:** Claude creates all art in a soft, fluffy, cute style.
10. ~~Sound~~ **Obsolete:** no speaker. (Was: default Soft or Loud? Should it ever chirp from a sleeping board outside quiet hours, or use the LED only?)
11. ~~WiFi~~ **Answered:** NTP over home WiFi is built and verified. (Was: is NTP over your home WiFi acceptable? If yes, a time-only sync can move up to M2b and make cold-boot resumes automatic.)
12. **Silhouette second opinion:** who is the friend who hasn't seen the design?
13. **Second board:** the visits (Friends, Feature 7) were built and tried with bare ESP32-S3 boards. **Still open:** a second Pebblit, or another board as the friend, for the last two rows of the smoke test, and for range and walls.
14. ~~Go-ahead~~ **Answered:** done. (Was: shall I start M0a (platform pin, LovyanGFX gate, git, `firmware/`, gcc, `board_pins.h`, 2 docs)?)

---

## Appendix A: how this round's critic issues are handled

| Issue | Where |
|---|---|
| Unpinned platform resolves to Arduino 4.0.0 / IDF 6.1.1 | header, 4.2, M0a, Q3 |
| LovyanGFX untested on IDF 6.1 | 4.6 (check 0 gate, fallbacks, own framebuffer), M0a, risks |
| LEDC timer selection, `ledcWriteTone` 10-bit/50%, 20 kHz bits | 4.3, 5.2, check 7, check 8 |
| `gpio_hold_dis` before driving pins; timer wakes keep holds | 4.9 wake path, check 12 |
| Wake-to-pixel contradiction | 3.4, 4.9, M4, check 12 |
| Default SDA/SCL/SCK/MISO pins collide | 4.3 warning, 4.6 bus config, 4.10 |
| Validation-skip claim; PSRAM probe on CS/DC; f_cpu | 4.9 budget, 4.2 `f_cpu`, check 12, section 8 |
| `esp_sleep_get_wakeup_causes`; unknown reset reasons | 4.7 |
| esptool command; chip revision | check 2 |
| INT_PIN_CFG clears BYPASS_EN; WOM settle and clear | 4.9 step 5, 4.10, check 17 |
| GPIO39 erratum from the ADC; spurious-wake cause unconfirmed | 4.9, 5.2, checks 14 and 20, M7 |
| GPIO22 deep-sleep hold; LEDC detach on re-drive | 4.9 table and steps, check 13 |
| Frame budget at 80 MHz; 26.67 MHz; 40 MHz cap | 4.5, 4.6, check 4, M0 |
| Drift unverified; GPIO32/33 crystal conflict with VBAT | 4.7, checks 15 and 19, 4.3, section 8 |
| GPIO26 driven LOW; unverified polarities | 4.3 (`INPUT_PULLDOWN`, `*_ON_LEVEL`), checks 7 and 9 |
| Partition decided before WiFi size is known | 4.11, M1b |
| **Blocker:** head stalk and glow-bud too close to Chao and Pikmin | 1.2, 1.4, 1.6 (no head ornaments, glow-seam, named list, silhouette check at M0) |
| Generic round dot-eyed blob baby | 1.2 (flat stone, crack-eyes, strata, waterline), 1.3 sizes, 1.6 |
| Time model breaks hibernation; aging tied to the wall clock | 4.4, 4.7 (lived time, rebase, clamp), contract 7 |
| Slide-switch pause UX | 2.5, 3.3 (pre-filled clock), 1.5 (software Pause), M2/M2b, Q11 |
| Sick loop after revive | 1.5, 2.2, contract 5 |
| LED signals counted as seen; Joy and Clean not checked | 2.3, 2.2 (daydream), 2.9 worked check |
| No v1 endgame; durations inconsistent | 1.3, 1.5 (Send-off), 2.1, M3 |
| Unrealistic v1 estimate | section 6 (splits, 45-57 evenings, v0.9 release, deferrals to section 8) |
| Art has no owner; frame count wrong | 5.1, Art A/B lines, M0, M3b, 4.11 flash |
| M5 overloaded; untestable criteria | M5 / M5b split, measurable targets |
| M8 unbounded; wandering off undefined | M8a-d with estimates and done-criteria; 1.5 (Dormant > 48 h) |
| M4 wake criterion | M4, 3.4 |
| Subjective done-criteria | M0 (swatch photo), M1b (motifs and RNG states), M1c (observed checklist), M6 (concrete differences) |
| Auto-nap end and Energy edges | 2.2, 2.5, contract 8 |
| 45-minute first hatch | 1.3 (3-5 min with interactions) |
| Dormant looks dead | 1.5 |
| Bandai-like terminology and action set; currency | 1.6, 2.3, 2.4, 2.6, M8d |
| Pebbles Flintstone echo; unsearchable names | 1.3 (Skimmer), 1.6, Q6 |
| Parking-lot gate tied to battery; meter assumption | section 6 rule, section 8, check 13 fallback, Q8 |
| Process overhead | 4.1 (2 docs), 1.6 (named second opinion and pass rule), M0a 1-2 evenings, section 8 deferrals |

Earlier judge findings stay handled in the same sections as before, except where this revision deliberately replaced them (RTC_NOINIT marker → simple path; sprout and glow-bud → glow-seam; vacation → Pause).