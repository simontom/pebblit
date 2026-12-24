// Pebblit game rules (PLAN.md 1.5, 2.2-2.6, 4.7). Pure C++17: no Arduino, no hardware.
// One deterministic 1-minute tick serves live play, catch-up, time-warp and the native tests.
#pragma once
#include <cstdint>

#include "pcg32.h"
#include "visitors.h"

namespace pet {

enum class Stage : uint8_t {  // values are saved: append only (Glint/Puddingstone need save schema 13)
  Dewstone, Pebbling, Child, Brightstone, Cobble, Elder, Skimmer, Driftle, Teen, Glint, Puddingstone
};
constexpr uint8_t kStageCount = 11;
inline bool isAdult(Stage st) {
  return st == Stage::Brightstone || st == Stage::Cobble || st == Stage::Skimmer || st == Stage::Driftle ||
         st == Stage::Glint || st == Stage::Puddingstone;
}
enum class Need : uint8_t { None, Sick, Hungry, Tired, Mossy, Bored };  // in priority order
enum class Sleep : uint8_t { Awake, Bed, Nap, Bedtime };
enum class ClockState : uint8_t { None, Approx, Known };
// Personality (M6). A trait is "dominant" when it is the highest and at least 60.
enum class Trait : uint8_t { Curious, Playful, Shy, HungryHearted, Calm, None };
enum class Food : uint8_t { Cracker, Raindrop };  // friends get the favourite as one bit: no room for a third
// Lift/Dance = exercise; Drip/Skip/Lamb = riverbank games. Sent to friends as a number and as a bit: append only.
enum class Game : uint8_t { Leaves, Echo, Lift, Dance, Drip, Skip, Lamb };
constexpr uint8_t kGameCount = 7;
static_assert(uint8_t(Game::Lamb) + 1 == kGameCount, "kGameCount counts the games");
// The score that wins a round: leaves, glows, lifts, steps, drips, skips, crossings. The games in pet_games judge by it,
// and friends who play together add it up to their goal. 0 for a number that is no game.
constexpr uint8_t winLine(Game g) {
  constexpr uint8_t kLines[kGameCount] = {2, 5, 12, 6, 10, 6, 2};
  return uint8_t(g) < kGameCount ? kLines[uint8_t(g)] : uint8_t(0);
}
// No round can score more than this. A friend's score is cut to it.
constexpr uint8_t scoreCap(Game g) {
  constexpr uint8_t kCaps[kGameCount] = {3, 9, 50, 12, 60, 15, 20};
  return uint8_t(g) < kGameCount ? kCaps[uint8_t(g)] : uint8_t(0);
}
enum class Season : uint8_t { Spring, Summer, Autumn, Winter };
// Calendar moments: one-day touches on fixed local dates (saved as bit int(m)-1 of momentMask: append only)
enum class Moment : uint8_t { None, WinterSolstice, WinterFeast, YearsEnd, SpringEquinox, Midsummer, AutumnEquinox };
constexpr int kMomentCount = 6;
static_assert(int(Moment::AutumnEquinox) == kMomentCount, "kMomentCount counts the moments after None");
enum class Weather : uint8_t { Clear, Mist, Rain, Storm, Snow };

// Result of a player action, for the UI to animate.
enum class Reaction : uint8_t { Ok, Refused, Full, TooManySnacks, TooSleepy, Asleep, Dormant, Revived, Cured };

namespace rules {
constexpr uint32_t kCatchUpCapSec = 72u * 3600u;
constexpr uint8_t kCallBelow = 25, kTiredBelow = 20;
constexpr uint16_t kUnansweredAfterMin = 90;
constexpr uint32_t kPebblingMin = 24u * 60u, kChildMin = 48u * 60u, kTeenMin = 48u * 60u;
constexpr uint32_t kDewstoneMin = 4;  // 3-5 min for the first pet (hatch scene can end it earlier)
constexpr uint16_t kImmunityMin = 18u * 60u;
constexpr uint16_t kSnifflesLowCleanMin = 4u * 60u;
constexpr uint16_t kReviveWindowMin = 60;
constexpr uint8_t kFullRefuse = 95;
constexpr uint16_t kWanderAfterMin = 16u * 60u;
constexpr int kSouvenirCount = 10;
constexpr int kSouvenirFossil = 8, kSouvenirWool = 9;  // gifts of the visiting dino and sheep
constexpr int kFindableSouvenirs = 8;  // 0..7 come from exploring, growing up and the Mystery Pebble
constexpr int kThemeCount = 4;
constexpr int kBedCount = 4;
constexpr uint8_t kDewDailyCap = 16;
constexpr uint8_t kBerryCost = 6, kBerryMax = 9, kMysteryCost = 25;
constexpr uint32_t kElderAfterMin = 10u * 1440u;     // adult -> Elder (M8a)
constexpr uint32_t kSendOffAfterMin = 5u * 1440u, kSendOffRetryMin = 3u * 1440u;  // Elder -> graduation
// Adult branching (2.6, tuned 2026-12-19 with player-profile runs): attentive = >= 3/4 of calls answered and
// meters averaging >= kAttentiveAvg; then the leading trait of Curious/Playful/Calm/Foodie picks the form when it
// is >= kFormLead and >= kFormMargin ahead of the next, else Brightstone.
constexpr uint8_t kAttentiveAvg = 45, kFormLead = 70, kFormMargin = 6;
constexpr int kAdultFormCount = 6;      // the Forms collection (schema 14)
constexpr uint16_t kAllFormsDew = 30;  // once ever, when the collection is complete (outside the daily cap)
constexpr uint8_t kFormsMask = 0x3F, kFormsGiftPaid = 0x80;  // formsRaised: six form bits + the paid flag
constexpr uint16_t kDewMax = 9999;
constexpr uint8_t kFoodieMealFull = 60;  // a cracker eaten at Fullness >= this (not needed) nudges Foodie
constexpr uint16_t kBedMinRestMin = 30;  // a bed rest is never shorter (cure rest, 1.5)
constexpr uint8_t kSupperJoy = 8, kSupperBond = 2, kSupperDew = 3;  // a supper with friends (Feature 7)
}  // namespace rules

struct Settings {
  ClockState clock = ClockState::None;
  int32_t tzOffsetSec = 3600;        // CET; DST handling comes with the TZ string (M7)
  uint16_t quietStartMin = 19 * 60;  // 19:00 (user decision)
  uint16_t quietEndMin = 7 * 60;     // 07:00 (assumed)
  bool paused = false;
  int8_t zoneHours = 1;              // standard-time offset from UTC
  bool euSummer = true;              // EU summer time: last Sun Mar 01:00 UTC .. last Sun Oct 01:00 UTC
  uint8_t rotateMode = 0;            // 0 off, 1 on (180 deg), 2 auto (IMU)
  // calendar moments (schema 14): per board, so a graduation or restore never repeats a gift
  uint16_t momentYear = 0;           // the year momentMask belongs to
  uint8_t momentMask = 0;            // bit int(Moment)-1 = celebrated in momentYear
};

struct Ledger {
  uint16_t answered = 0, unanswered = 0;
  uint32_t sampleSum = 0;  // hourly samples of the mean visible stat
  uint16_t samples = 0;
  uint16_t lowSamples = 0;  // of those: sick, or the mean below kCallBelow (schema 13)
  void reset() { *this = Ledger(); }
};

struct Call {
  bool active = false;
  bool shown = false;       // displayed while the screen was on (2.3 "seen")
  bool counted = false;     // already logged as unanswered
  uint8_t occasions = 0;    // separate screen-on occasions it was shown on
  uint16_t ageMin = 0;      // minutes since first shown; pauses asleep / quiet hours / paused
};

struct PetState {
  Stage stage = Stage::Dewstone;
  char name[9] = "";
  uint8_t full = 80, joy = 80, clean = 100, energy = 90, health = 80;
  uint8_t bond = 0;
  Sleep sleep = Sleep::Awake;
  bool sick = false, dormant = false, armed = true, teaGiven = false, groggy = false;
  uint16_t immunityMin = 0;
  uint16_t lowCleanMin = 0;      // consecutive minutes with Clean < 20
  uint16_t restMin = 0;          // current continuous rest
  uint16_t idleMin = 0;          // minutes since the last input
  uint16_t mossTimer[2] = {0, 0};  // lived minutes until a pending burr event (0 = none)
  uint32_t snackAt[3] = {0, 0, 0};  // lived minute of the last 3 snacks (0 = none)
  uint8_t reviveActions = 0;
  uint32_t reviveStartTick = 0;
  uint8_t nuzzleToday = 0, bondToday = 0;
  uint32_t bondDay = 0;
  uint8_t routine[24] = {};
  // decay accumulators, in 1/32-minute units (see Pet::tick)
  uint16_t accFull = 0, accJoy = 0, accEnergy = 0, accHealth = 0;
  Call calls[6];                 // indexed by Need
  Ledger ledger;
  uint32_t lastSimEpoch = 0;     // wall epoch up to which the sim has run
  uint32_t tick = 0;             // every simulated minute (incl. dormant)
  uint32_t stageLivedMin = 0, totalLivedMin = 0;
  uint64_t rngState = 0, rngInc = 1;
  uint32_t motifSeed = 0;
  uint32_t sendOffAskAtMin = 0;
  uint16_t inheritedMotif = 0;
  uint8_t traits[5] = {50, 50, 50, 50, 50};  // indexed by Trait
  Stage adultForm = Stage::Dewstone;        // adult form (isAdult), kept through the Elder stage
  uint8_t inheritedTrait = 5;               // Trait from the parent (graduation); 5 = none
  // Wandering off (M8c): Dormant > 48 h while powered -> it goes exploring (leaves a note);
  // the usual 3 gentle actions call it home, and it brings back a souvenir.
  uint16_t dormantMin = 0;
  bool wanderedOff = false;
  uint16_t souvenirs = 0;                   // bitmask of souvenirs collected
  // Exercise: Health +3 for the first 2 workouts a day; personal bests
  uint8_t exerciseToday = 0, liftBest = 0, danceBest = 0, dripBest = 0, skipBest = 0;
  uint8_t lambBest = 0;                     // Lamb Crossing: most crossings in a round (schema 12)
  uint32_t hatchEpoch = 0;                  // wall clock when it hatched (0 = unknown)
  // Dew & Shop (M8d): earned via routine/care/games/motion, spent on treats, riverbank themes, souvenirs
  uint16_t dew = 0;
  uint8_t dewToday = 0;
  uint8_t riverBerry = 0;                   // special shop treat count (max 9)
  uint8_t roomTheme = 0;                    // 0 Dusk, 1 Dawn Mist, 2 Autumn Gold, 3 Moonlit Cove
  uint8_t ownedThemes = 1;                  // bitmask; bit 0 (Dusk) always owned
  uint8_t bedStyle = 0;                     // 0 Moss Bed, 1 Driftwood, 2 Flat Fern
  uint8_t ownedBeds = 1;                    // bitmask; bit 0 (Moss Bed) always owned
  uint8_t weatherSeenMask = 0;              // bit i = 1u << int(Weather) (bits 0..4)
  uint8_t seasonSeenMask = 0;               // bit i = 1u << int(Season)  (bits 0..3)
  uint8_t formsRaised = 0;                  // bit i = kAdultForms[i] ever raised on this board; bit 7 = 6/6 gift paid (schema 14)
  Settings settings;
};

struct SupperGain {  // less than the reward when Joy is nearly full or the day's Dew is reached
  uint8_t joy = 0, dew = 0;
};

class Pet {
 public:
  PetState s;

  // --- time
  // Run the sim up to wall time `now` (whole minutes; remainder carried). Returns ticks run.
  uint32_t advanceTo(uint32_t now);
  void tick();  // exactly one simulated minute
  // The wall clock was set or stepped: the correction itself is never simulated (4.7).
  void onClockStepped(uint32_t oldNow, uint32_t newNow);  // rebase (never simulated); a step back a year frees the moments

  // --- context from the UI
  void setScreenOn(bool on);
  bool screenOn() const { return screenOn_; }
  void input();                  // any button press: resets idle, wakes a nap (groggy)
  void markShown(Need n);        // the bubble for `n` is on screen right now
  void keepCompany(bool on);     // on while Friends is open: no bedtime, no nap, and no call ages
  bool keepingCompany() const { return company_; }

  // --- actions
  Reaction feedCracker();
  Reaction feedRaindrop();
  Reaction feedBerry();          // special shop treat: Full +22, Joy +20, Bond +3
  Reaction brushSweep();
  Reaction tuckIntoBed();
  Reaction rockToSleep();        // gentle rock-to-sleep: Bed + cozy bonus (Calm +1, Bond +2, Dew +1 once/day)
  Reaction wake();
  Reaction mend();
  Reaction nuzzle();
  Reaction readBook();           // cozy reading: Joy +8 (+12 Curious/Calm), Energy -4, Curious +2, Calm +1, Dew +1
  Reaction canPlay() const;
  void gameResult(bool won);
  bool gameResult(bool won, Game g, uint16_t score = 0);  // favourite game: +5 Joy; updates personal bests
  Reaction shaken();             // dizzy: Joy -5, never below 30 and never harmful
  Reaction tossCatch();          // playful toss-catch splash: Joy +2, Playful +1 (up to 5/day), always kind
  bool shakeOffSnow();           // Snow weather: shake/brush snow puff (+3 Joy, +1 Dew, once per 4h block)
  void hatch();                  // Dewstone -> Pebbling
  bool needsName() const;        // hatched, and never named: true until giveName() works, also after a reboot
  bool giveName(const char* typed);  // once per pet, there is no renaming; false (nothing changed) if refused
  void seed(uint64_t seed, uint64_t seq);  // new pet: RNG state + motif seed
  uint32_t rand(uint32_t bound);  // deterministic, from the saved RNG state
  // Phone-portal restore: replaces the pet with a sanitized copy of `loaded`, keeping this board's
  // Settings and rebasing lastSimEpoch to `wallNow` (no catch-up shock). Atomic: false leaves `s` as is.
  bool restoreState(const PetState& loaded, uint32_t wallNow);

  // --- life cycle (1.5 Send-off) and bond (2.8)
  bool sendOffOffered() const;   // Elder for 5 lived days: may ask to graduate ("head downriver")
  void sendOffLater();           // "not yet": ask again after 3 lived days
  void noteCheckIn(uint32_t epoch);  // routine histogram: one count per check-in hour
  uint8_t usualHourScore(uint32_t epoch) const;  // 0-255: how usual a check-in at this hour is
  // Glow motif (replaces the sound motif): 5 steps of seam colour (0 amber, 1 pale blue,
  // 2 coral, 3 lavender) and length in 100 ms units (2-5), derived from motifSeed.
  struct MotifStep { uint8_t colour, len; };
  MotifStep motif(int i) const;
  uint16_t packMotifHead() const;  // first two steps, for the next Dewstone

  // --- a visit with friends (Feature 7)
  Reaction canVisit() const;     // a tired, hungry or sick pet is welcome; a Dewstone is Refused
  uint32_t dayKey() const;       // names this day of this pet's life; never 0
  uint16_t minutesToNextDay() const;  // 1 to 1440
  SupperGain supper();           // the reward of a supper with friends; returns what it really gained
  bool friendTea();              // tea from a friend, as mend(); false: it needs none

  // --- wandering off & souvenirs (M8c)
  int takeSouvenir();
  int awardSouvenir();           // a random uncollected findable souvenir (0..7), or -1 if all are owned
  bool allFindablesOwned() const;  // nothing left for the Mystery Pebble
  // Saying hi to a visitor (the UI allows once per visit): Joy +2, Curious +1. The first time, the sheep
  // leaves a wool tuft and the dino shows a fossil track: returns that souvenir (or -1).
  int greetVisitor(Visitor v);
  uint8_t souvenirCount() const;
  // --- Forms collection (schema 14): every adult form ever raised on this board
  bool raiseForm(Stage form);    // marks it; true if new (then giveAllFormsGift)
  bool giveAllFormsGift();       // kAllFormsDew once ever, when all six are in (also after a seed or merge)
  uint8_t formsRaisedCount() const;
  int8_t newSouvenir = -1;

  // --- Dew & Shop (M8d)
  void addDew(uint8_t n);        // respects daily cap (16/day)
  bool motionDew();              // +1 dew from carrying/tilting; false = daily cap reached, nothing counted
  bool buyBerry();               // costs 6 dew (max 9 held)
  bool buyOrSelectTheme(uint8_t id);  // select if owned, else buy & select
  bool buyOrSelectBed(uint8_t id);    // select if owned, else buy & select
  int buyMysteryPebble();        // costs 25 dew, unlocks an uncollected souvenir (or -1)

  // --- personality (M6)
  Trait dominant() const;
  Food favouriteFood() const;
  Game favouriteGame() const;
  bool earlyBird() const;        // chronotype from the routine histogram (true = mornings)
  void nudge(Trait t, int d);    // clamp 0-100

  // --- queries
  Need topNeed() const;          // highest-priority pending need (bubble)
  uint8_t needCount() const;     // pending needs (the "+" dot)
  bool needActive(Need n) const;
  bool asleep() const { return s.sleep != Sleep::Awake; }
  bool inQuietHours(uint32_t epoch) const;
  uint8_t burrs() const;         // visible burrs (0-4), from Clean
  void updateTz(uint32_t epoch);  // tzOffsetSec from zoneHours + EU summer time
  static bool euSummerTime(uint32_t epoch);  // EU DST active at UTC epoch
  bool attentive() const;        // current branch lean (2.6)
  Stage leaningAdult() const;    // adult form it leans toward (Brightstone, Cobble, Skimmer, Driftle, Glint, Puddingstone)
  Stage perkForm() const;        // the adult form whose perk applies (an Elder keeps its adult's); else Dewstone

  // --- seasons & weather (calendar + deterministic randomness; console overrides are runtime-only)
  Season season() const;
  Weather weather() const;
  uint32_t weatherBlock() const;  // 4-hour local block index
  void setSeasonOverride(int8_t v);   // -1 = auto, 0..3 = Season
  void setWeatherOverride(int8_t v);  // -1 = auto, 0..4 = Weather
  bool seasonOverridden() const { return seasonOverride_ >= 0; }
  bool weatherOverridden() const { return weatherOverride_ >= 0; }
  bool recordObservation();          // records natural weather/season while screen is on
  uint8_t weatherSeenCount() const;  // popcount of lower 5 bits of weatherSeenMask
  uint8_t seasonSeenCount() const;   // popcount of lower 4 bits of seasonSeenMask

  // --- calendar moments (exact clock only; a moment day runs 06:00 to 05:59 local time)
  Moment moment() const;             // today's moment at lastSimEpoch (the console override wins)
  Moment celebrateMoment();          // gives today's natural moment's gift once a year; None if nothing to give
  void setMomentOverride(int8_t v);  // -1 = auto, 0 = none, 1..kMomentCount = Moment (runtime only, no gifts)
  bool momentOverridden() const { return momentOverride_ >= 0; }

 private:
  bool screenOn_ = false;
  bool stayUp_ = false;          // woken during quiet hours: stays up until idle 20 min
  bool company_ = false;         // keepCompany(); like the other flags here not saved
  bool shownThisOccasion_[6] = {};
  int8_t seasonOverride_ = -1;
  int8_t weatherOverride_ = -1;
  int8_t momentOverride_ = -1;
  uint32_t lastSnowBlock_ = 0xFFFFFFFFu;
  uint32_t lastRockDay_ = 0xFFFFFFFFu;
  uint32_t lastBedCalmDay_ = 0xFFFFFFFFu;
  void bedtimeCalm();  // the first bed of the day: Calm +4, later ones +1
  uint8_t tossToday_ = 0;
  uint32_t epochAtTick() const { return s.lastSimEpoch; }
  uint32_t day() const { return s.tick / 1440; }  // of its own life
  void decay();
  void updateCalls();
  void updateHealthStates();
  void updateSleep();
  void updateStage();
  void sampleLedger();
  void resolveCall(Need n);
  void gentle();
  void rollDay();
  void addBond(uint8_t n);
  bool halfRate() const;
  uint32_t lived() const { return s.totalLivedMin; }
};

// Clamp every field of an untrusted (restored or CRC-valid but odd) state into its valid range.
void sanitize(PetState& s);

const char* needName(Need n);
const char* stageName(Stage st);
// The six adults in Forms-collection order; bit i of formsRaised. Append-only (persisted).
constexpr Stage kAdultForms[rules::kAdultFormCount] = {Stage::Brightstone, Stage::Skimmer, Stage::Driftle,
                                                       Stage::Glint, Stage::Puddingstone, Stage::Cobble};
int adultFormIndex(Stage st);          // index into kAdultForms, or -1
const char* formHint(int i);           // what grows kAdultForms[i] ("lots of play"); "" out of range
uint8_t formsInJournal(const char* past);  // forms named in Journal lines ("name Form 12d"), as a mask
const char* gameName(Game g);
uint8_t gamesFor(Stage st);  // the games it can play, one bit per Game: Echo Glow is too hard for a Pebbling
bool gameByKey(const char* key, Game& game);  // the short names of the console: `leaves`, `echo`, ...
// A graduated pet's successor: a fresh PetState that keeps what belongs to the player (settings, Dew,
// souvenirs, berries, themes, beds, seen masks, the Forms collection) and inherits the motif and trait.
PetState graduatedState(const PetState& old, uint16_t motifHead, Trait heir);
const char* souvenirName(int i);
const char* themeName(uint8_t id);
uint8_t themeCost(uint8_t id);
const char* bedName(uint8_t id);
uint8_t bedCost(uint8_t id);
const char* seasonName(Season s);
Moment momentOn(unsigned month, unsigned day);  // the moment of a local calendar date, or None
// The moment day of a UTC epoch (local time minus 6 h, so a night belongs to the evening before).
void momentDate(uint32_t epoch, int32_t tzOffsetSec, int& y, unsigned& m, unsigned& d);
const char* momentName(Moment m);   // "Year's End"; "" for None
const char* momentToast(Moment m);  // the line shown with its gift (<= 24 chars)
const char* weatherName(Weather w);

}  // namespace pet
