# Feature 7 (friend visits) - build plan (2026-12-23)

Spec: [../FEATURE7_FRIEND_VISITS_SPEC.md](../FEATURE7_FRIEND_VISITS_SPEC.md). Where this plan and the spec differ, the spec wins.

**How it is built:** spec first, then test first (one failing test, the code for it, the next test), under
[docs/clean_code.md](../../clean_code.md). Every task is one or two commits with the whole gate green, followed by an
independent review. Tests go through the public interfaces only: wire encode/decode, `Party` with several simulated
boards on a bad link, the `Pet` functions, `Supper`, `PartyRound` and the existing game classes. The radio is tested on
real boards: the Pebblit and two ESP32-S3 Super Minis running `peer_test/`.

**Flashing:** the user approved flashing the Pebblit (after a full flash backup, made 2026-12-23) and the two S3 boards.

## T1 Party wire format, frame ring and shared name rule (pure)
Depends on: nothing

Files: `firmware/lib/pet_core/src/party_wire.h`, `firmware/lib/pet_core/src/party_wire.cpp`, `firmware/lib/pet_core/src/spsc_ring.h`, `firmware/lib/pet_core/src/name_rules.h`, `firmware/lib/pet_core/src/pet_restore.cpp`, `firmware/lib/pet_core/src/time_math.h`, `firmware/test/test_party/test_main.cpp`, `firmware/test/test_party/party_suites.h`, `firmware/test/test_party/test_wire.cpp`, `firmware/test/test_party/test_ring.cpp`

Test first. Follow the spec sections 'Wire protocol' and 'Checks before anything is used' byte for byte.

Signatures (namespace pet):
- `constexpr uint8_t kPartyMax = 4, kWireSeats = 6, kWireVersion = 1; constexpr size_t kFrameMax = 249, kSeatFrameLen = 49;`
- `enum class PartyPhase : uint8_t { Gather, Supper, Offer, Countdown, Playing, Results };`
- `enum class Course : uint8_t { Hello, Bring, Look, Serve, Thanks, Finale, Card };`
- `enum class SeatState : uint8_t { Empty, Here, Away, Held };`
- `enum class SeatWant : uint8_t { Knock = 1, Sit, Leave };`
- `enum class RoundState : uint8_t { None, Watch, Ready, Playing, Done, Left };`
- Structs `PartyCard`, `PartyLive`, `SeatRecord`, `FrameHeader`, `TableFrame`, `SeatFrame` with named fields. Live accessors cover the packed bits: wave, glow, brought, thanks, serve counter, served seat, round state, best, choosing, fedToday.
- `size_t encode(const TableFrame&, uint8_t* out, size_t cap); size_t encode(const SeatFrame&, uint8_t* out, size_t cap);` (0 = does not fit)
- `enum class FrameKind : uint8_t { Bad, Table, Seat, OtherVersionTable };`
- `FrameKind decode(const uint8_t* data, size_t len, const uint8_t srcMac[6], TableFrame& table, SeatFrame& seat);`
- `template <class T, size_t N> class SpscRing { bool push(const T&); bool pop(T&); void clear(); };` where clear is consumer side only. std::atomic acquire/release, N a power of two, the producer index is never reset, and a full ring drops the new item.
- `name_rules.h`: `bool nameCharOk(char)`, moved out of the anonymous namespace in pet_restore.cpp with behaviour unchanged.
- `time_math.h`: `constexpr uint32_t elapsed(uint32_t now, uint32_t since)`, which returns 0 when `since` is after `now`.

Behaviour:
- Write little-endian byte by byte, never by struct copy.
- One bad field drops the frame. The exceptions are an unknown stage (reads as Cobble) and unknown game bits (masked off).
- The tail of a longer frame is ignored.
- TABLE byte 17 is host seat in the low nibble and guests heard in the high nibble.
- The duplicate-MAC check covers Here and Away seats only. The duplicate-nonce check covers all seats that are not Empty.
- Names are trimmed; all spaces means unnamed.

Tests:
- wire: golden bytes for one TABLE and one SEAT; sizes 176 / 248 / 49; each field at and beyond its limits; 1 million random and damaged frames with every field of an accepted frame asserted in range (PET_NATIVE, short version on the board).
- ring: order, full, empty, index wrap, two threads on the PC, two tasks pinned to core 0 and core 1 on the board.
- elapsed() for stamps ahead of now and across the wrap.

**Done when:** The new test_party suites pass and all existing native tests stay green; `pio test -e native`, `pio run -e ttgo`, `pio check -e ttgo --fail-on-defect=medium --fail-on-defect=high` and both node portal tests pass. No Arduino or ESP header in the new files; files at most 450 lines, functions at most 60.

## T2 Party session: join, leave, lost links, host takeover, simulated air (pure)
Depends on: T1

Files: `firmware/lib/pet_core/src/party.h`, `firmware/lib/pet_core/src/party.cpp`, `firmware/lib/pet_core/src/party_host.cpp`, `firmware/lib/pet_core/src/party_lists.h`, `firmware/lib/pet_core/src/party_lists.cpp`, `firmware/lib/pet_core/src/party_air.h`, `firmware/lib/pet_core/src/party_air.cpp`, `firmware/test/test_party/party_world.h`, `firmware/test/test_party/test_senders.cpp`, `firmware/test/test_party/test_session.cpp`, `firmware/test/test_party/test_leaving.cpp`, `firmware/test/test_party/test_links.cpp`, `firmware/test/test_party/test_consent.cpp`, `firmware/test/test_party/party_suites.h`, `firmware/test/test_party/test_main.cpp`

Implement the spec section 'Session state machine' in full: which frames count, states, two hosts of one table, list of leaves, timers, stalls, deadlines.

Signatures (namespace pet):
- `class IPartyAir { public: virtual ~IPartyAir() = default; virtual void send(const uint8_t* data, size_t len) = 0; };`
- `enum class PartyState : uint8_t { Off, Looking, Joining, Seated, Rejoining, Hosting, Parting };`
- `struct PartyIdentity { uint8_t mac[6]; uint32_t nonce; uint32_t seed; };`
- `struct PartyEvent { PartyEventKind kind; uint8_t seat; char name[9]; };` with kinds Joined, Left, Mist, Back, Lost, Grew, NewHost, YouHost, LeafFull, NoAnswer, LostSight.
- `class Party { public: explicit Party(IPartyAir&);`
  `void open(uint32_t now, const PartyIdentity&, const PartyCard&); void setCard(const PartyCard&); PartyLive& live(); void touch();`
  `void setLeaf(uint32_t now); bool join(uint32_t now, uint8_t listIndex); void cancelJoin(uint32_t now); void leave(uint32_t now);`
  `void onFrame(uint32_t now, uint32_t rxMs, const uint8_t mac[6], int8_t rssi, const uint8_t* data, size_t len); void step(uint32_t now);`
  `PartyState state() const; bool hosting() const; uint8_t mySeat() const; const SeatRecord* seat(uint8_t i) const;` (nullptr when out of range or Empty)
  `uint8_t hereCount(uint32_t now) const; uint8_t confirmedFriends(uint32_t now) const; const TableFrame& table() const; bool deadline(uint32_t& at) const;`
  `bool setPhase(uint32_t now, PartyPhase, uint32_t lengthMs);` (host only) `bool readyToStart(uint32_t now) const; bool pollEvent(PartyEvent&); };`
- `party_lists`: `class SenderList` (8 entries: MAC, nonce, last seq, gone, received, missed) with `bool accept(...)`, `void markGone(uint32_t nonce)`, `uint8_t lossPercent(uint32_t nonce) const`. `class LeafList` (4 entries keyed by table id and host nonce, 3 s expiry, most guests first, a stronger signal replaces the weakest, one shared entry for other versions).
- `party_air`: `class FakeAir` with loss, duplicates, delay, stamps up to 100 ms ahead, single directions cut, a stalled board, and a seed. No allocation per frame, because virtual friends use it on the board.

Rules that are easy to get wrong:
- Never use plain `now - heard`; use elapsed().
- Rank counts Here and Away seats.
- Giving up a knock sends three Leaves and takes a new nonce.
- Rival hosts are ordered by guests heard, then epoch, then (nonce, MAC). Do NOT ignore a rival with a lower epoch: the prototype never healed then.
- A losing host with guests says goodbye, takes a new nonce and then rejoins.
- A gap above 500 ms between steps moves all last-heard times forward and clears the host's confirmations.
- A guest reports the newest round it ever saw (kept locally, not copied from the host's table).
- open() during Parting is remembered.

The first native tests are the failure cases listed in the spec under "Session, simulated on a PC".

Tests: the suites senders, session, leaving, links and consent from the spec's Tests table, each printing its seed on failure.

**Done when:** Every case in the spec's rows senders, session, leaving, links and consent has a test and passes at 0 and 30 % loss (seating also at 60 %). Never more than one takeover per host loss, no ghost after a goodbye, and 4 s and 10 s stalls heal. Whole gate green; every file at most 450 lines.

## T3 Pet rules for a visit: keep company, supper reward, day stamp (pure)
Depends on: T1

Files: `firmware/lib/pet_core/src/pet.h`, `firmware/lib/pet_core/src/pet_life.cpp`, `firmware/lib/pet_core/src/pet_sim.cpp`, `firmware/lib/pet_core/src/pals.h`, `firmware/lib/pet_core/src/pals.cpp`, `firmware/test/test_party/test_pet_rules.cpp`, `firmware/test/test_party/party_suites.h`, `firmware/test/test_party/test_main.cpp`, `firmware/test/test_contracts/test_supper.cpp`, `firmware/test/test_contracts/test_main.cpp`

No PetState field and no schema change (kSaveSchema stays 14). Match the real file names in test_contracts when adding the contract.

Signatures:
- `Reaction Pet::canVisit() const;` = blocked() plus Refused for Stage::Dewstone.
- `void Pet::keepCompany(bool on); bool Pet::keepingCompany() const;` is a runtime flag. While set, updateSleep() starts neither Nap (also not from Energy 0, including the second Energy-0 check in tick()) nor Bedtime, and updateCalls() does not age shown calls. Clearing it sets stayUp_, which the next minute by day forgets.
- `uint32_t Pet::dayKey() const;` = (tick / 1440) ^ motifSeed, with 0 mapped to 0xFFFFFFFF. `uint16_t Pet::minutesToNextDay() const;`
- `struct SupperGain { uint8_t joy; uint8_t dew; }; SupperGain Pet::supper();` gives Joy +8, Bond +2, Dew +3 through addDew (inside the 16 a day cap) and Shy -1. It returns what was really gained, and nothing when dormant or still a Dewstone.
- `bool Pet::friendTea();` calls mend() only when sick, not dormant and tea not yet given; true if it was given.
- `struct Pals { uint32_t supperKey = 0; }; size_t encodePals(const Pals&, uint8_t* out, size_t cap); bool decodePals(const uint8_t*, size_t, Pals&);` 6 bytes: version 1, reserved 0, key u32. Undecodable means no supper yet.

Never touch PetState::rngState for cosmetics.

Tests:
- keepCompany across 19:00 and after; no nap at Energy 0 while set, and a nap after clearing it; calls do not age.
- supper at full Joy, at the Dew cap and when dormant.
- friendTea can never help wake a dormant pet.
- canVisit for a Dewstone, a sleeping, a dormant and a sick pet; dayKey never 0; pals round trip and damaged blobs.
- New `contract_supper`: 7 play styles x 40 seeds. One supper a day never causes an unanswered call, a sniffle or a dormancy that the same life did not have without it, and Dew stays within 16 a day.

**Done when:** New tests pass, the existing 11 balance contracts pass unchanged, sanitize/sameState/migration tests are untouched and green, and the whole gate is green.

## T4 The leaf supper: courses, automatic acts, settlement, texts, scripted friend (pure)
Depends on: T2, T3

Files: `firmware/lib/pet_core/src/supper.h`, `firmware/lib/pet_core/src/supper.cpp`, `firmware/lib/pet_core/src/party_text.h`, `firmware/lib/pet_core/src/party_text.cpp`, `firmware/lib/pet_core/src/party_friend.h`, `firmware/lib/pet_core/src/party_friend.cpp`, `firmware/test/test_party/test_supper.cpp`, `firmware/test/test_party/test_reward.cpp`, `firmware/test/test_party/test_text.cpp`, `firmware/test/test_party/party_suites.h`, `firmware/test/test_party/test_main.cpp`

Spec sections 'The supper', 'Rules and rewards' and 'Supper rules in code'.

Signatures (namespace pet):
- `struct CourseTime { uint32_t minMs, maxMs; }; CourseTime courseTime(Course, uint8_t pets);` Hello 4 s; Bring 6-12; Look 2.5; Serve 6-12 with two pets, +4 / +6 s per further pet; Thanks 4-10; Finale 8; Card 6.
- `enum class Dish : uint8_t { None, Cracker, Raindrop, Berry }; enum class ThankYou : uint8_t { None, Splash, Glow, Hop };`
- `enum class CardLine : uint8_t { Gain, LovelyEvening, HappyAgain, NextIsYours };`
- `class Supper { public: explicit Supper(Party&);`
  `bool start(uint32_t now);` (host) `void step(uint32_t now); void skip(uint32_t now);`
  `bool bring(uint32_t now, Dish); bool serve(uint32_t now, uint8_t seat); bool thank(uint32_t now, ThankYou); uint8_t nextUnserved(uint8_t from) const;`
  `bool eating() const; Dish plateOf(uint8_t seat, bool& tea) const; bool takeSettlement();` (true exactly once, when this board earned the supper)
  `CardLine cardLine(bool fedBefore, const SupperGain&) const; };`
- `party_text`: one function or constant for every string in the spec, written into a caller buffer with an explicit size. `kStripChars = 26, kBoxChars = 25, kKeyChars = 8`. `void friendName(const PartyCard&, char out[9])` gives the name, else the form name when at most 8 letters, else 'a friend'.
- `class PartyFriend` = one Party + Supper + card + script (waits 1-3 s, then acts), driven by `void step(uint32_t now)`. Setters for stage, name, sick, mute, old version, other rules.

Rules:
- 7 s without a press makes the pet act by itself (own favourite, next unserved clockwise, Glow).
- One serve per 900 ms. Unserved pets are served by the river.
- Eat along only when seated before Serve starts.
- Fewer than two Here for 8 s settles and returns to Gather.
- Settle on every way out: card, leave, dead link, table or supper number change. Earned needs 20 s with a confirmed friend.
- Automatic supper 60 s after the last arrival, return to Gather or Play press, if somebody has not had today's supper. Wait up to 20 s more while somebody is choosing a game.
- Own supper bits are cleared at Hello. A seat's bit is dropped from every served mask when its nonce changes.
- Finale light i uses motif step (i / n) % 5 of member i % n.

Tests: rows supper, reward and text of the spec's Tests table. That includes arrival in each second of Serve, friends vanishing in each course, 6-7.9 s deaf spells over every course boundary, handover in each course, a claimer one supper behind, and all strings with 8-letter names.

**Done when:** Rows supper, reward and text are covered and pass for 2, 3 and 4 pets; one settlement at most per supper in every test; no string exceeds its place; whole gate green.

## T5 Radio: ESP-NOW party link, a sync that gives way, day-stamp storage, stand-in sketch
Depends on: T1, T4

Files: `firmware/src/hal/net.h`, `firmware/src/hal/net.cpp`, `firmware/src/hal/net_internal.h`, `firmware/src/hal/net_party.cpp`, `firmware/src/hal/save.h`, `firmware/src/hal/save.cpp`, `firmware/src/ui/scenes_setup.cpp`, `firmware/src/ui/motion_net.cpp`, `firmware/src/ui/console.cpp`, `peer_test/platformio.ini`, `peer_test/src/main.cpp`

Spec sections 'HAL API and threading' and 'Radio ownership'. Check every API against the installed headers of Arduino-ESP32 4.0.0 / IDF 6.1.1, never from memory. Put peer_test next to the existing board_test project and model it on that.

Signatures (namespace net):
- `State` gains `Party` at the end.
- `enum class PartyLink : uint8_t { Off, Starting, Ready, Failed }; struct PartyFrame {...}; struct PartyStats {...};` as in the spec.
- `bool startParty(); PartyLink pollParty(uint32_t now); bool partySend(const uint8_t*, size_t); bool partyReceive(PartyFrame&); void stopParty(); void partyMac(uint8_t out[6]); PartyStats partyStats();`
- `bool startSync();` (was void) and `bool syncOwed();`
- `bool save::loadPals(pet::Pals&); bool save::storePals(const pet::Pals&);` key `pals`, namespace `pebblit`.

Behaviour:
- Idle -> Party only by CAS; Idle is stored last with release. busy() keeps meaning 'a portal is up'.
- WiFi.setSleep(WIFI_PS_NONE) before WiFi.mode(WIFI_STA); channel 1; broadcast peer with channel 0 and no encryption; no send callback.
- The receive callback only checks g_accept (acquire), length and magic, then copies into SpscRing<PartyFrame,16>. No heap, no logging, no volatile. Receive counters are relaxed atomics.
- Any failed start runs the same stop; one retry of WiFi.mode(WIFI_STA); log free and largest heap; no direct esp_wifi_deinit().
- startParty() during Syncing sets g_syncCancel and returns false. syncTask checks it in an asynchronous scan, the join loop, between NTP hosts and in the NTP wait. A cancelled sync wipes its password copy and stores Idle, not Failed. netStep() starts an owed sync when no party is open. A request of a party holds the radio for a second, so that no sync takes it back in between.
- Fix the existing test in net.cpp:44 to `hostByName(...) != 1`: failure returns a non-zero error code.
- Settings, Sync now and console `ntp` use the bool: busy text instead of a false claim.
- peer_test builds pet_core, net.cpp, net_creds.cpp and net_party.cpp (not net_portal.cpp) with one scripted friend on the real radio and the serial `party` basics. Environments `esp32dev` and `esp32-s3-devkitc-1` (4 MB flash, ARDUINO_USB_CDC_ON_BOOT=1).

Do not flash any board in this task: that needs the user's go-ahead.

**Done when:** Whole gate green; both peer_test environments build; portal and sync code paths are otherwise unchanged in review; net.h's top comment names the party. With the user's go-ahead for flashing: 20 open/close cycles return free heap to within 2 KB, and the start and stop block times are noted in docs/hw_findings.md.

## T6 Dinner on the screen: Friends menu, scene, layouts, supper view
Depends on: T4, T5

Files: `firmware/src/ui/app.cpp`, `firmware/src/ui/ui_internal.h`, `firmware/src/ui/scenes_care.cpp`, `firmware/src/ui/scenes_status.cpp`, `firmware/src/ui/motion_net.cpp`, `firmware/src/ui/scene_party.cpp`, `firmware/src/ui/party_view.cpp`, `firmware/src/ui/party_supper_view.cpp`

First a separate small commit for the existing LEFT bug: swallowNextLeftShort is set only when Home really used the hold as a nuzzle, and the next LEFT Down clears it.

Then the dinner, after the spec sections 'Player flow', 'Layouts' and 'UI modules'.

Declarations in ui_internal.h: `Scene::Party` (appended), `kItFriends`, scene traits {62, false, true}, `struct PartyUi`, `pet::Stage grewUpPending`, `void openFriends(AppContext&, uint32_t now); void partyStep(AppContext&, uint32_t now); void handleParty(AppContext&, const Ev&, uint32_t now); void drawParty(AppContext&, uint32_t now); void drawPartyTable(AppContext&, const PartyView&, uint32_t now); void drawSupper(AppContext&, const PartyView&, uint32_t now); void drawPartyCard(AppContext&, const PartyView&, uint32_t now); bool partyOpen(const AppContext&);`

Behaviour:
- Menu item after Shop with icon leaf_note, drawn one scale smaller and centred. The quiet menu shows Friends too and goes through WakeAsk; Yes wakes the pet and opens Friends. canVisit() decides everywhere.
- partyStep() runs in netStep() after the portal guard, before Done/Failed/resync, without an early return. Draw `listening...` first and start the radio one loop later. Open the session only when the link is Ready, with nonce and seed from esp_random().
- Scene guard: an open session needs Scene::Party or a game this party started; any other way out runs leave().
- One rule for keys: when any label changes, ignore presses for 400 ms and call swallowHeldButtons(). LEFT and RIGHT act on Down, MIDDLE on Short, hold MIDDLE = leave box. No toasts are drawn in this scene.
- keepCompany(a party is open) every loop, never paired calls, so the flag cannot be left on. Own pet dormant -> leave and Home. Growing up is held back and plays on Home. A party wakes a dark screen like the portal.
- Reward order: storePals, then supper(), then save now. If storePals fails, no reward.
- Layout numbers, the drawn leaf (fillEllipse in E_MOSS colours), plates, favourite bubbles, highlight frame, finale lights, 2x2 card and the four seat colours exactly as in the spec table. Friends use palette banks 4-6, entries 144-156 as listed.
- c.anim is never started inside the party; cosmetic randomness never comes from PetState::rngState.

**Done when:** Two commits, each with the whole gate green. No file over 450 lines, no function over 60. Every state in the spec's tables 'Finding a leaf', 'Around the leaf' and 'The supper' has a drawing path and keys.

## T7 Console, virtual friends and the one-board check of the dinner
Depends on: T6

Files: `firmware/src/ui/console_party.cpp`, `firmware/src/ui/console.cpp`, `firmware/src/ui/ui_internal.h`, `firmware/src/ui/scene_party.cpp`, `firmware/test/test_party/test_text.cpp`, `MANUAL.md`, `docs/manual/manual.html`, `docs/smoke_test.md`, `docs/hw_findings.md`, `docs/originality.md`, `docs/world_bible.md`, `docs/clean_code.md`, `HANDOFF.md`, `PLAN.md`

The dinner ships with this task.

Code: `bool consoleParty(AppContext&, const char* line, uint32_t now);` called from consoleLine() (true = handled). Commands from the spec table:
- `party sim <1-3> [loss %]`, `sim off`, `sim <1-3> air`; `party open|set|join|supper|leave|skip`.
- `party friend <n> back|leave|mute <s>|sick|grow|stage <1-10>|name <letters or ->|old|rules`.
- `party table full|two|four`, `party radio busy|fail|ok`, `party hostgone`, `party stamp clear`, `party pay on|off`, `party stat`.

Virtual friends are PartyFriend objects over FakeAir, allocated once by `party sim` and freed by `sim off`. `air` also runs and sends on the real radio. If the player sets no leaf within 3 s, the first friend sets one. `party stat` prints mode, seat, epoch, phase, members with RSSI and loss %, frame counters, free and largest heap block, and minutes to the pet's next day. All commands refuse politely when they make no sense. tools/drive.py is unchanged.

The text test gains a table that names, for every string, the command that shows it.

Docs for the dinner: manual (md, html, PDF stays at 16 pages), smoke-test rows after row 61 (one-board and two/three-board tables), originality comparison, world bible paragraph, net_party in the clean_code list, HANDOFF (files, commands, `pals` key, test count, 'radio untested between boards' until the table is done), PLAN lines 1081 and 1152.

Board checks (flash only with the user's go-ahead):
- Screenshots of every screen with 1, 2 and 3 friends.
- Supper at most 85 % busy with `party sim 3 air`, and heap at most 15 KB below the portal's.
- 30 minutes as host with `temp` logged.
- 19:00 crossing, growing up at the leaf, opening during a boot sync, opening with the screen off.
- If stand-in boards are available: the two-board table and the three-board handover.

**Done when:** Whole gate green; every string is reachable by a console command according to the test; the manual PDF has 16 pages; the one-board checks are done and recorded, or listed in HANDOFF.md as open because no flash was approved.

## T8 Games together: rounds, proposals, shared goal, playing bots (pure)
Depends on: T4

Files: `firmware/lib/pet_core/src/party_round.h`, `firmware/lib/pet_core/src/party_round.cpp`, `firmware/lib/pet_core/src/party_host.cpp`, `firmware/lib/pet_core/src/party_friend.cpp`, `firmware/lib/pet_core/src/party_text.cpp`, `firmware/lib/pet_games/src/pet_games.h`, `firmware/lib/pet_games/src/round_bot.h`, `firmware/lib/pet_games/src/round_bot.cpp`, `firmware/test/test_party/test_round.cpp`, `firmware/test/test_party/test_round_seed.cpp`, `firmware/test/test_party/party_suites.h`, `firmware/test/test_party/test_main.cpp`

Spec section 'Round rules'. No byte on the air changes. pet_core must not depend on pet_games: the round class knows only game ids, scores and seeds.

Signatures:
- `constexpr uint8_t kGamesRev = 1;` in pet_games.h, raised whenever a rule or the order of random draws changes.
- `uint8_t winLine(Game); uint8_t scoreCap(Game);` win lines 2, 5, 12, 6, 10, 6, 2 and caps 3, 9, 50, 12, 60, 15, 20.
- `uint32_t seatSeed(Game, uint32_t seed, uint8_t seat);` mixes the seat in for Leaves and Echo only.
- `class PartyRound { public: explicit PartyRound(Party&);`
  `bool propose(uint32_t now, Game); void choosing(uint32_t now, bool); bool answer(uint32_t now, bool play); bool again(uint32_t now); void step(uint32_t now);`
  `bool takeStart(Game&, uint32_t& seed, uint32_t& startMs, bool& slowDance);` (true once per round this board accepted)
  `void report(uint8_t score, RoundState, bool best); uint8_t commonGames() const; bool rulesMatch() const; uint16_t goal() const; uint16_t total() const; bool busy(uint8_t seat) const; };`
- `class RoundBot { public: void start(Game, uint32_t seed, uint32_t now, uint8_t skill, bool slowDance); bool step(uint32_t now); uint8_t score() const; };`

Rules:
- A proposal is valid only with its latched round number and is cleared on a phase change, a round change or after 5 s.
- Offer 15 s; Countdown 3 s, cancelled below two players.
- Playing ends when nobody in `players` is ready or playing for this round, or after 90 s.
- A leaver or lost player becomes Held until Results ends: points stay, share of the goal goes, and the share returns if a lost player returns.
- A started round is keyed by (round, seed).
- A new host decides by time whether to continue or cancel.
- Late start up to 5 s, later watch.
- Busy seats are not asked, not waited for at a supper, and block the automatic supper.

Tests: the whole Part B list in the spec, including two guests proposing at once, host lost 2.9 / 1.0 / 0.1 s before the start and during it, a claimer one round behind, round number wrap, one seed = one round for all seven games with different start times and stalls, and 'no frame starts a game without a local Play!' under random frames.

**Done when:** All Part B cases listed in the spec pass, the dinner suites stay green unchanged, a watcher never causes the 90 s cap in any test, and the whole gate is green.

## T9 Games together on the screen: list, invitation, live strip, result card, console
Depends on: T7, T8

Files: `firmware/src/ui/scenes_games.cpp`, `firmware/src/ui/chrome.cpp`, `firmware/src/ui/ui_internal.h`, `firmware/src/ui/party_games.cpp`, `firmware/src/ui/scene_party.cpp`, `firmware/src/ui/console_party.cpp`

First a pure refactor commit without behaviour change: split finishGameOutcome() into `bool payGame(AppContext&, const pet::games::GameOutcome&, uint32_t now)` (the one gameResult() call; returns new best) and `void showSoloResult(AppContext&, const pet::games::GameOutcome&, bool newBest, uint32_t now)` (Home, animation, toasts). `startGameScene(AppContext&, Scene, uint32_t now, SlowDance = ownStage)` gets the tempo parameter. Export `int playItems(const AppContext&, int ids[], uint8_t mask)` and the drawing of the list.

Then the feature:
- party_games.cpp: `void drawPartyGames(AppContext&, uint32_t now); bool handlePartyGames(AppContext&, const Ev&, uint32_t now); void drawPartyStrip(AppContext&, uint32_t now); void partyGameEnded(AppContext&, const pet::games::GameOutcome&, uint32_t now);`
- The list of games is drawn inside Scene::Party, never as Scene::PlayPick. Hold MIDDLE returns to the leaf. RIGHT becomes Play at the leaf; guests get Glow on MIDDLE.
- Invitation box Watch / Play! / -; no answer means Watch; canPlay() at proposing, answering and start, else `too sleepy - will watch` and stay at the leaf.
- gameRng is seeded with seatSeed() and reseeded from esp_random() after the round. Start time is common to all.
- One hook at the top of statusStrip() shows the chips and the goal bar during a party game.
- A finished game is paid by payGame() exactly as in solo play, then the live card; an aborted one returns to the leaf unpaid. 30 s without a press ends Leaves, Echo or Skip as left.
- Lamb joins Drip and Lift in swallowing held buttons at its end.
- Console: `party offer <game>`, `party yes`, `party no`, `party skill <n> <0-100>`; the virtual friends really play through RoundBot.
- Limits in Lift and Dance with `party sim 3 air`: at least 24 fps and at most 90 % busy. If missed, run the CPU at 160 MHz while a party game is open and go back to 80 MHz afterwards.

**Done when:** Two commits, each with the whole gate green; solo games behave as before in review and in the existing tests; all seven games can be played with 1-3 virtual friends through the console. The performance limits are measured on the board, or recorded as open if no flash was approved.

## T10 Docs for games together and the As-built record
Depends on: T9

Files: `docs/superpowers/FEATURE7_FRIEND_VISITS_SPEC.md`, `MANUAL.md`, `docs/manual/manual.html`, `docs/smoke_test.md`, `docs/hw_findings.md`, `docs/originality.md`, `HANDOFF.md`, `PLAN.md`

- Manual: games together (co-op goal, same pay as solo play, own answers in Three Leaves and Echo Glow), in md, html and a PDF of 16 pages.
- Smoke test: rows for a proposal, a round with a leaver, a host unplugged mid-round, different game rules.
- hw_findings: measured frame times, heap, WiFi start/stop block times, name-lookup wait, heat, range and loss, or a clear 'not measured yet'.
- Spec: an 'As built' section that names every difference from the text, and the status line.
- HANDOFF: final test count, files, console family, open board checks. PLAN: the shelved item moved to done, or to 'radio untested between boards'.
- Originality: the games part of the comparison and the log entry.

Do not claim a measurement that was not made.

**Done when:** Every statement in the docs matches the code and the recorded measurements, the test count matches the last run, the PDF has 16 pages, and the whole gate is green.
