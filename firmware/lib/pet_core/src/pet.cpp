#include "pet.h"

namespace pet {

namespace {

uint8_t clampAdd(uint8_t v, int d, int hi = 100) {
  int r = int(v) + d;
  if (r < 0) r = 0;
  if (r > hi) r = hi;
  return uint8_t(r);
}

// Decay accumulators count in 1/32 minute: awake = 32 per minute, half rate (bed, auto-nap) = 16,
// bedtime in quiet hours = 12 (3/8 rate), Sniffles x1.25. 1/32 keeps every product an integer.
constexpr uint16_t kUnit = 32;
// Quiet hours are 19:00-07:00 (user decision): 12 h at 3/8 rate costs the same as the 9.5 h night
// at half rate (21:30-07:00) that the 2.9 worked checks were balanced on.
constexpr uint16_t kBedtimeUnit = kUnit * 3 / 8;

uint16_t fullnessPeriod(Stage st) {
  switch (st) {
    case Stage::Elder: return 14;  // an old stone needs a little less
    case Stage::Pebbling: return 10;
    case Stage::Child: return 11;
    default: return 12;
  }
}

}  // namespace

const char* needName(Need n) {
  switch (n) {
    case Need::Sick: return "sick";
    case Need::Hungry: return "hungry";
    case Need::Tired: return "tired";
    case Need::Mossy: return "burrs";
    case Need::Bored: return "bored";
    default: return "none";
  }
}

const char* souvenirName(int i) {
  static const char* k[rules::kSouvenirCount] = {"river glass", "snail shell", "heron feather", "acorn cap",
                                                 "smooth twig", "shiny pebble", "seed pod", "dragonfly wing"};
  return i >= 0 && i < rules::kSouvenirCount ? k[i] : "?";
}

const char* themeName(uint8_t id) {
  static const char* k[rules::kThemeCount] = {"Dusk", "Dawn Mist", "Autumn Gold", "Moonlit Cove"};
  return id < rules::kThemeCount ? k[id] : "?";
}

uint8_t themeCost(uint8_t id) {
  static const uint8_t k[rules::kThemeCount] = {0, 15, 20, 25};
  return id < rules::kThemeCount ? k[id] : 255;
}

int Pet::takeSouvenir() {
  int v = newSouvenir;
  newSouvenir = -1;
  return v;
}

uint8_t Pet::souvenirCount() const {
  uint8_t n = 0;
  for (int i = 0; i < rules::kSouvenirCount; ++i) n += (s.souvenirs >> i) & 1;
  return n;
}

int Pet::awardSouvenir() {
  uint8_t avail[rules::kSouvenirCount];
  int n = 0;
  for (int i = 0; i < rules::kSouvenirCount; ++i)
    if (!((s.souvenirs >> i) & 1)) avail[n++] = uint8_t(i);
  if (!n) return -1;
  int pick = avail[rand(uint32_t(n))];
  s.souvenirs |= uint16_t(1u << pick);
  newSouvenir = int8_t(pick);
  return pick;
}

const char* stageName(Stage st) {
  switch (st) {
    case Stage::Dewstone: return "Dewstone";
    case Stage::Pebbling: return "Pebbling";
    case Stage::Child: return "Pebblit";
    case Stage::Brightstone: return "Brightstone";
    case Stage::Cobble: return "Cobble";
    case Stage::Elder: return "Elder";
    case Stage::Skimmer: return "Skimmer";
    case Stage::Driftle: return "Driftle";
  }
  return "?";
}

// ---------------------------------------------------------------- time

uint32_t Pet::advanceTo(uint32_t now) {
  if (s.lastSimEpoch == 0) {  // a new pet that was never anchored to wall time: start here, simulate nothing
    s.lastSimEpoch = now;
    return 0;
  }
  if (now <= s.lastSimEpoch) return 0;  // negative or zero gap never runs (4.7)
  uint32_t elapsed = now - s.lastSimEpoch;
  if (s.settings.paused) {  // Pause: time passes, nothing is simulated
    s.lastSimEpoch = now - elapsed % 60;
    return 0;
  }
  if (elapsed > rules::kCatchUpCapSec) {
    s.lastSimEpoch = now - rules::kCatchUpCapSec;
    elapsed = rules::kCatchUpCapSec;
  }
  uint32_t n = elapsed / 60;
  for (uint32_t i = 0; i < n; ++i) {
    s.lastSimEpoch += 60;
    tick();
  }
  return n;
}

bool Pet::inQuietHours(uint32_t epoch) const {
  if (s.settings.clock == ClockState::None) return false;
  int64_t local = int64_t(epoch) + s.settings.tzOffsetSec;
  uint32_t m = uint32_t(((local % 86400) + 86400) % 86400) / 60;
  uint16_t a = s.settings.quietStartMin, b = s.settings.quietEndMin;
  if (a == b) return false;
  return a < b ? (m >= a && m < b) : (m >= a || m < b);
}

bool Pet::halfRate() const { return s.sleep != Sleep::Awake; }

void Pet::tick() {
  ++s.tick;
  if (s.stage == Stage::Dewstone) {  // nothing decays before the hatch
    ++s.totalLivedMin;
    ++s.stageLivedMin;
    return;
  }
  if (s.dormant) {  // frozen: no decay, no aging; only the revive window expires
    if (s.reviveActions && s.tick - s.reviveStartTick > rules::kReviveWindowMin) s.reviveActions = 0;
    if (!s.wanderedOff && ++s.dormantMin >= rules::kWanderAfterMin) {
      s.wanderedOff = true;  // it rolls off downstream for a while, leaving a note
    }
    return;
  }
  ++s.totalLivedMin;
  ++s.stageLivedMin;
  if (s.idleMin < 0xFFFF) ++s.idleMin;
  if (s.idleMin == 6 * 60) nudge(Trait::Shy, 1);  // left alone a long time: a little shyer
  if (s.immunityMin) --s.immunityMin;

  updateSleep();
  decay();
  // Reaching Energy 0 forces the auto-nap in the same minute (2.2), not one minute later.
  if (s.sleep == Sleep::Awake && s.energy == 0) s.sleep = Sleep::Nap;

  for (auto& t : s.mossTimer) {  // burr events scheduled by meals
    if (t && --t == 0) s.clean = clampAdd(s.clean, -20);
  }

  updateHealthStates();
  updateCalls();
  if (s.totalLivedMin % 60 == 0) sampleLedger();
  updateStage();
}

void Pet::updateSleep() {
  const bool quiet = inQuietHours(s.lastSimEpoch);
  if (!quiet) stayUp_ = false;

  switch (s.sleep) {
    case Sleep::Awake:
      if (s.energy == 0 || (s.energy < 30 && s.idleMin >= 20)) {
        s.sleep = Sleep::Nap;
      } else if (quiet && (!stayUp_ || s.idleMin >= 20)) {
        s.sleep = Sleep::Bedtime;
        stayUp_ = false;
      }
      break;
    case Sleep::Nap:
      if (s.energy >= 70) s.sleep = Sleep::Awake;
      else if (quiet) s.sleep = Sleep::Bedtime;
      break;
    case Sleep::Bed:
      // A bed rest always lasts at least kBedMinRestMin, so a sick pet that is not tired can still
      // complete the cure rest (1.5); after that it sleeps until Energy 90.
      if (s.energy >= 90 && s.restMin >= rules::kBedMinRestMin) s.sleep = quiet ? Sleep::Bedtime : Sleep::Awake;
      break;
    case Sleep::Bedtime:
      if (!quiet) s.sleep = Sleep::Awake;
      break;
  }
  if (s.sleep != Sleep::Awake) {
    if (s.restMin < 0xFFFF) ++s.restMin;
  } else {
    s.restMin = 0;
  }
}

void Pet::decay() {
  uint16_t u = s.sleep == Sleep::Bedtime ? kBedtimeUnit : halfRate() ? kUnit / 2 : kUnit;
  if (s.sick) u = u * 5 / 4;  // Sniffles: decay runs 25 % faster
  // Personality: the dominant trait shifts one rate by 10 % (PLAN M6 allows up to 15 %).
  const Trait dom = dominant();
  auto mod = [&](uint16_t x, Trait t, int pct) { return dom == t ? uint16_t(x * (100 + pct) / 100) : x; };

  // Fullness
  s.accFull += mod(u, Trait::HungryHearted, +10);
  uint16_t pf = fullnessPeriod(s.stage) * kUnit;
  while (s.accFull >= pf) {
    s.accFull -= pf;
    s.full = clampAdd(s.full, -1);
  }
  // Joy: faster while dirty, half rate while daydreaming (awake, screen off, idle >= 30 min),
  // and it does not fall at all while asleep: a sleeping pet is not bored. Decision 2026-12-12,
  // needed by contract 3 (fed 3x, brushed 1x, never Sniffles).
  uint16_t uj = s.sleep == Sleep::Awake ? mod(mod(u, Trait::Playful, +10), Trait::Calm, -10) : 0;
  bool daydreaming = s.sleep == Sleep::Awake && !screenOn_ && s.idleMin >= 30;
  if (daydreaming) uj = uj / 2;
  s.accJoy += uj;
  uint16_t pj = (s.clean < 40 ? 9 : 11) * kUnit;
  while (s.accJoy >= pj) {
    s.accJoy -= pj;
    s.joy = clampAdd(s.joy, -1);
  }
  // Energy: -1/8 min awake, +1/2 min asleep
  if (s.sleep == Sleep::Awake) {
    s.accEnergy += mod(u, Trait::Curious, +10);
    while (s.accEnergy >= 8 * kUnit) {
      s.accEnergy -= 8 * kUnit;
      s.energy = clampAdd(s.energy, -1);
    }
  } else {
    s.accEnergy += kUnit;
    while (s.accEnergy >= 2 * kUnit) {
      s.accEnergy -= 2 * kUnit;
      s.energy = clampAdd(s.energy, +1);
    }
  }
  // Health (hidden)
  bool low = s.full < 20 || s.joy < 20 || s.clean < 20;
  bool good = s.full >= 50 && s.joy >= 50 && s.clean >= 50 && s.energy >= 50;
  if (low) {
    s.accHealth += kUnit;
    if (s.accHealth >= 15 * kUnit) {
      s.accHealth = 0;
      s.health = clampAdd(s.health, -1);
    }
  } else if (good) {
    s.accHealth += kUnit;
    if (s.accHealth >= 30 * kUnit) {
      s.accHealth = 0;
      s.health = clampAdd(s.health, +1);
    }
  } else {
    s.accHealth = 0;
  }
}

void Pet::updateHealthStates() {
  s.lowCleanMin = s.clean < 20 ? (s.lowCleanMin < 0xFFFF ? s.lowCleanMin + 1 : s.lowCleanMin) : 0;

  if (s.sick && s.teaGiven && s.restMin >= 30) {  // cure: tea + one completed rest
    s.sick = false;
    s.teaGiven = false;
    s.health = clampAdd(s.health, 15);
    s.immunityMin = rules::kImmunityMin;
    s.armed = false;
  }
  if (!s.sick && !s.armed && s.health > 45) s.armed = true;  // hysteresis
  if (!s.sick && s.armed && s.immunityMin == 0 &&
      (s.lowCleanMin >= rules::kSnifflesLowCleanMin || s.health < 30)) {
    s.sick = true;
    s.teaGiven = false;
    s.armed = false;
  }
  if (s.health == 0) {  // Dormant: a deep hibernating sleep, never death
    s.dormant = true;
    s.sleep = Sleep::Awake;
    s.reviveActions = 0;
    for (auto& c : s.calls) c = Call();
  }
}

bool Pet::needActive(Need n) const {
  if (s.dormant || s.stage == Stage::Dewstone) return false;
  switch (n) {
    case Need::Sick: return s.sick;
    case Need::Hungry: return s.full < rules::kCallBelow;
    case Need::Tired: return s.energy < rules::kTiredBelow && s.sleep == Sleep::Awake;
    case Need::Mossy: return s.clean < rules::kCallBelow;
    case Need::Bored: return s.joy < rules::kCallBelow;
    default: return false;
  }
}

void Pet::updateCalls() {
  const bool ageable = s.sleep == Sleep::Awake && !inQuietHours(s.lastSimEpoch) && !s.settings.paused;
  for (int i = 1; i < 6; ++i) {
    Need n = Need(i);
    Call& c = s.calls[i];
    bool active = needActive(n);
    if (active && !c.active) {
      c = Call();
      c.active = true;
    } else if (!active && c.active) {
      resolveCall(n);
    }
    if (c.active && c.shown && n != Need::Tired && ageable) {
      if (c.ageMin < 0xFFFF) ++c.ageMin;
      if (c.ageMin >= rules::kUnansweredAfterMin && !c.counted) {
        c.counted = true;
        ++s.ledger.unanswered;
      }
    }
  }
}

void Pet::resolveCall(Need n) {
  Call& c = s.calls[int(n)];
  if (c.shown && !c.counted && n != Need::Tired) {
    ++s.ledger.answered;
    addBond(2);
    addDew(2);
  }
  c = Call();
}

void Pet::sampleLedger() {
  s.ledger.sampleSum += (s.full + s.joy + s.clean + s.energy) / 4;
  ++s.ledger.samples;
}

bool Pet::attentive() const {
  const Ledger& l = s.ledger;
  uint32_t calls = l.answered + l.unanswered;
  bool ratioOk = calls == 0 || l.answered * 4 >= calls * 3;  // >= 0.75
  bool statsOk = l.samples == 0 || l.sampleSum / l.samples >= 55;
  return ratioOk && statsOk;
}

Stage Pet::leaningAdult() const {
  if (!attentive()) return Stage::Cobble;
  // Second axis (M8b): play-heavy -> Skimmer, calm/routine-heavy -> Driftle, balanced -> Brightstone.
  uint8_t playful = s.traits[int(Trait::Playful)];
  uint8_t calm = s.traits[int(Trait::Calm)];
  if (playful >= 75 && playful >= calm + 10) return Stage::Skimmer;
  if (calm >= 75 && calm >= playful + 10) return Stage::Driftle;
  return Stage::Brightstone;
}

void Pet::updateStage() {
  if (s.stage == Stage::Pebbling && s.stageLivedMin >= rules::kPebblingMin) {
    s.stage = Stage::Child;
    s.stageLivedMin = 0;
  } else if (s.stage == Stage::Child && s.stageLivedMin >= rules::kChildMin) {
    s.stage = leaningAdult();
    s.adultForm = s.stage;
    s.stageLivedMin = 0;
    awardSouvenir();
  } else if (isAdult(s.stage) && s.stageLivedMin >= rules::kElderAfterMin) {
    s.adultForm = s.stage;
    s.stage = Stage::Elder;
    s.stageLivedMin = 0;
    s.sendOffAskAtMin = 0;
    awardSouvenir();
  }
}

void Pet::hatch() {
  if (s.stage != Stage::Dewstone) return;
  s.stage = Stage::Pebbling;
  s.stageLivedMin = 0;
  s.hatchEpoch = s.lastSimEpoch;
  s.full = 70;
  s.joy = 80;
  s.clean = 100;
  s.energy = 90;
  s.health = 80;
  s.ledger.reset();
  for (uint8_t& t : s.traits) t = uint8_t(40 + rand(21));  // 40-60
  // every pet hatches with a leaning; a graduate's Dewstone inherits its parent's strongest trait
  s.traits[s.inheritedTrait < 5 ? s.inheritedTrait : rand(5)] = 65;
}

// ---------------------------------------------------------------- UI context

void Pet::setScreenOn(bool on) {
  if (on && !screenOn_)
    for (bool& b : shownThisOccasion_) b = false;
  screenOn_ = on;
}

void Pet::input() {
  s.idleMin = 0;
  if (s.sleep == Sleep::Nap) {  // input ends an auto-nap, a little groggy
    s.sleep = Sleep::Awake;
    s.groggy = true;
  }
}

void Pet::markShown(Need n) {
  if (!screenOn_ || n == Need::None) return;
  Call& c = s.calls[int(n)];
  if (!c.active) return;
  c.shown = true;
  if (!shownThisOccasion_[int(n)]) {
    shownThisOccasion_[int(n)] = true;
    if (c.occasions < 255) ++c.occasions;
  }
}

Need Pet::topNeed() const {
  if (s.dormant || s.stage == Stage::Dewstone) return Need::None;
  if (s.sleep != Sleep::Awake) return s.sick ? Need::Sick : Need::None;
  for (int i = 1; i < 6; ++i)
    if (needActive(Need(i))) return Need(i);
  return Need::None;
}

uint8_t Pet::needCount() const {
  uint8_t k = 0;
  for (int i = 1; i < 6; ++i) k += needActive(Need(i));
  return k;
}

uint8_t Pet::burrs() const {
  if (s.clean >= 90) return 0;
  if (s.clean >= 70) return 1;
  if (s.clean >= 50) return 2;
  if (s.clean >= 30) return 3;
  return 4;
}

// ---------------------------------------------------------------- actions

uint32_t Pet::rand(uint32_t bound) {
  Pcg32 r;
  r.restore(s.rngState, s.rngInc);
  uint32_t v = r.below(bound);
  s.rngState = r.state();
  return v;
}

void Pet::seed(uint64_t seed, uint64_t seq) {
  Pcg32 r(seed, seq);
  s.rngState = r.state();
  s.rngInc = r.inc();
  s.motifSeed = r.next();
  s.rngState = r.state();
}

void Pet::addBond(uint8_t n) {
  uint32_t day = s.tick / 1440;
  if (day != s.bondDay) {
    s.bondDay = day;
    s.bondToday = 0;
    s.nuzzleToday = 0;
    s.exerciseToday = 0;
    s.dewToday = 0;
  }
  if (s.bondToday >= 15) return;
  if (s.bondToday + n > 15) n = 15 - s.bondToday;
  s.bondToday += n;
  s.bond = uint8_t(s.bond + n > 255 ? 255 : s.bond + n);
}

void Pet::addDew(uint8_t n) {
  addBond(0);  // rolls the day over
  if (s.dewToday >= rules::kDewDailyCap) return;
  if (s.dewToday + n > rules::kDewDailyCap) n = rules::kDewDailyCap - s.dewToday;
  s.dewToday += n;
  uint32_t next = uint32_t(s.dew) + n;
  s.dew = uint16_t(next > 9999 ? 9999 : next);
}

void Pet::motionDew() { addDew(1); }

bool Pet::buyBerry() {
  if (s.dew < rules::kBerryCost || s.riverBerry >= rules::kBerryMax) return false;
  s.dew -= rules::kBerryCost;
  ++s.riverBerry;
  return true;
}

bool Pet::buyOrSelectTheme(uint8_t id) {
  if (id >= rules::kThemeCount) return false;
  uint8_t bit = uint8_t(1u << id);
  if (s.ownedThemes & bit) {
    s.roomTheme = id;
    return true;
  }
  uint8_t cost = themeCost(id);
  if (s.dew < cost) return false;
  s.dew -= cost;
  s.ownedThemes |= bit;
  s.roomTheme = id;
  return true;
}

int Pet::buyMysteryPebble() {
  if (s.dew < rules::kMysteryCost || souvenirCount() >= rules::kSouvenirCount) return -1;
  s.dew -= rules::kMysteryCost;
  return awardSouvenir();
}

void Pet::gentle() {
  if (!s.reviveActions || s.tick - s.reviveStartTick > rules::kReviveWindowMin) {
    s.reviveActions = 1;
    s.reviveStartTick = s.tick;
  } else {
    ++s.reviveActions;
  }
  if (s.reviveActions >= 3) {
    s.dormant = false;
    s.dormantMin = 0;
    if (s.wanderedOff) {  // called home from its wander: it brings a little something
      s.wanderedOff = false;
      if (awardSouvenir() < 0) {
        newSouvenir = int8_t(rand(rules::kSouvenirCount));
        s.souvenirs |= uint16_t(1u << newSouvenir);
      }
    }
    s.reviveActions = 0;
    s.health = 50;
    s.full = 60;
    s.joy = 50;
    s.energy = 60;
    if (s.clean < 60) s.clean = 60;
    s.sick = false;
    s.teaGiven = false;
    s.immunityMin = rules::kImmunityMin;
    s.lowCleanMin = 0;
    s.sleep = Sleep::Awake;
    s.idleMin = 0;
  }
}

static Reaction blocked(const PetState& s) {
  if (s.dormant) return Reaction::Dormant;
  if (s.sleep != Sleep::Awake) return Reaction::Asleep;
  return Reaction::Ok;
}

Reaction Pet::feedCracker() {
  Reaction b = blocked(s);
  if (b != Reaction::Ok) return b;
  if (s.full >= rules::kFullRefuse) return Reaction::Full;
  s.full = clampAdd(s.full, 30);
  if (favouriteFood() == Food::Cracker) s.joy = clampAdd(s.joy, 5);
  nudge(Trait::HungryHearted, 1);
  for (auto& t : s.mossTimer) {  // each meal schedules one burr event 2-3 h later (max 2)
    if (!t) {
      t = uint16_t(120 + rand(61));
      break;
    }
  }
  return Reaction::Ok;
}

Reaction Pet::feedRaindrop() {
  Reaction b = blocked(s);
  if (b != Reaction::Ok) return b;
  if (s.full >= rules::kFullRefuse) return Reaction::Full;
  uint8_t recent = 0;
  for (uint32_t t : s.snackAt)
    if (t && lived() - t < 240) ++recent;
  if (recent >= 3) return Reaction::TooManySnacks;
  s.full = clampAdd(s.full, 8);
  Weather w = weather();
  bool freshRain = (w == Weather::Rain || w == Weather::Storm);
  s.joy = clampAdd(s.joy, (favouriteFood() == Food::Raindrop ? 15 : 10) + (freshRain ? 5 : 0));
  if (freshRain) addDew(1);
  nudge(Trait::HungryHearted, 1);
  s.snackAt[0] = s.snackAt[1];
  s.snackAt[1] = s.snackAt[2];
  s.snackAt[2] = lived() ? lived() : 1;
  return Reaction::Ok;
}

Reaction Pet::feedBerry() {
  Reaction b = blocked(s);
  if (b != Reaction::Ok) return b;
  if (!s.riverBerry) return Reaction::Refused;
  if (s.full >= rules::kFullRefuse) return Reaction::Full;
  --s.riverBerry;
  s.full = clampAdd(s.full, 22);
  s.joy = clampAdd(s.joy, 20);
  addBond(3);
  nudge(Trait::HungryHearted, 1);
  return Reaction::Ok;
}

Reaction Pet::brushSweep() {
  if (s.dormant) {
    gentle();
    return s.dormant ? Reaction::Ok : Reaction::Revived;
  }
  if (s.sleep != Sleep::Awake) return Reaction::Asleep;
  bool wasBelow = s.clean < 100;
  s.clean = clampAdd(s.clean, 10);
  if (wasBelow && s.clean == 100) s.joy = clampAdd(s.joy, 2);
  return Reaction::Ok;
}

Reaction Pet::tuckIntoBed() {
  if (s.dormant) return Reaction::Dormant;
  if (s.sleep == Sleep::Awake) nudge(Trait::Calm, 2);
  s.sleep = Sleep::Bed;
  return Reaction::Ok;
}

Reaction Pet::wake() {
  if (s.dormant) return Reaction::Dormant;
  if (s.sleep == Sleep::Awake) return Reaction::Ok;
  if (inQuietHours(s.lastSimEpoch)) stayUp_ = true;
  s.sleep = Sleep::Awake;
  s.groggy = true;
  s.idleMin = 0;
  return Reaction::Ok;
}

Reaction Pet::mend() {
  if (s.dormant) {
    gentle();
    return s.dormant ? Reaction::Ok : Reaction::Revived;
  }
  if (s.sick) s.teaGiven = true;
  return Reaction::Ok;
}

Reaction Pet::nuzzle() {
  if (s.dormant) {  // the daily cap does not apply to revive
    gentle();
    return s.dormant ? Reaction::Ok : Reaction::Revived;
  }
  if (s.sleep != Sleep::Awake) return Reaction::Asleep;
  addBond(0);  // rolls the day over
  if (s.nuzzleToday < 5) {  // Joy and Bond both count only for the first 5 nuzzles a day
    ++s.nuzzleToday;
    nudge(Trait::Shy, -1);
    s.joy = clampAdd(s.joy, 3);
    addBond(1);
  }
  return Reaction::Ok;
}

Reaction Pet::readBook() {
  Reaction b = blocked(s);
  if (b != Reaction::Ok) return b;
  if (s.energy < 10) return Reaction::TooSleepy;
  bool loves = dominant() == Trait::Curious || dominant() == Trait::Calm;
  Weather w = weather();
  bool cozyRain = (w == Weather::Rain || w == Weather::Storm);
  s.joy = clampAdd(s.joy, (loves ? 12 : 8) + (cozyRain ? 4 : 0));
  s.energy = clampAdd(s.energy, -4);
  addBond(1);
  addDew(1);
  nudge(Trait::Curious, 2);
  nudge(Trait::Calm, 1);
  return Reaction::Ok;
}

Reaction Pet::canPlay() const {
  Reaction b = blocked(s);
  if (b != Reaction::Ok) return b;
  if (s.energy < 15) return Reaction::TooSleepy;
  return Reaction::Ok;
}

Reaction Pet::shaken() {
  Reaction b = blocked(s);
  if (b != Reaction::Ok) return b;
  if (s.joy > 30) s.joy = clampAdd(s.joy, s.joy - 5 < 30 ? 30 - s.joy : -5);
  return Reaction::Ok;
}

bool Pet::shakeOffSnow() {
  if (s.dormant || s.sleep != Sleep::Awake) return false;
  if (weather() != Weather::Snow) return false;
  uint32_t blk = weatherBlock();
  if (lastSnowBlock_ == blk) return false;
  lastSnowBlock_ = blk;
  s.joy = clampAdd(s.joy, 3);
  addDew(1);
  return true;
}

void Pet::gameResult(bool won, Game g) {
  gameResult(won);
  if (g == favouriteGame()) s.joy = clampAdd(s.joy, 5);
  nudge(Trait::Playful, 2);
  if (g == Game::Lift || g == Game::Dance) {  // a workout: hungrier, a bit sweaty, fitter
    s.full = clampAdd(s.full, -4);
    s.clean = clampAdd(s.clean, g == Game::Dance ? -10 : -6);  // dancing splashes mud about
    s.energy = clampAdd(s.energy, -5);
    if (s.exerciseToday < 2 && !s.sick) s.health = clampAdd(s.health, 3);
    if (s.exerciseToday < 255) ++s.exerciseToday;
    nudge(g == Game::Lift ? Trait::HungryHearted : Trait::Playful, 1);
  }
  if (g == Game::Echo || g == Game::Drip) nudge(Trait::Curious, 1);
}

void Pet::nudge(Trait t, int d) {
  if (t == Trait::None) return;
  uint8_t& v = s.traits[int(t)];
  v = clampAdd(v, d);
}

Trait Pet::dominant() const {
  int best = 0;
  for (int i = 1; i < 5; ++i)
    if (s.traits[i] > s.traits[best]) best = i;
  return s.traits[best] >= 60 ? Trait(best) : Trait::None;
}

Food Pet::favouriteFood() const {
  switch (dominant()) {
    case Trait::Curious:
    case Trait::Playful:
    case Trait::Shy: return Food::Raindrop;
    default: return Food::Cracker;  // Hungry-hearted, Calm, easygoing
  }
}

Game Pet::favouriteGame() const {
  switch (dominant()) {
    case Trait::Curious:
    case Trait::Calm: return Game::Echo;
    default: return Game::Leaves;
  }
}

bool Pet::earlyBird() const {
  uint32_t sum = 0, w = 0;
  for (int h = 0; h < 24; ++h) {
    sum += uint32_t(s.routine[h]) * h;
    w += s.routine[h];
  }
  return w == 0 || sum / w < 13;  // average check-in hour before 13:00
}

void Pet::gameResult(bool won) {
  s.joy = clampAdd(s.joy, won ? 15 : 8);
  s.energy = clampAdd(s.energy, -10);
  addBond(2);
  addDew(won ? 3 : 1);
}

namespace {
// days since 1970-01-01 for a civil date (Howard Hinnant's algorithm)
int32_t daysFromCivil(int y, unsigned m, unsigned d) {
  y -= m <= 2;
  const int era = (y >= 0 ? y : y - 399) / 400;
  const unsigned yoe = unsigned(y - era * 400);
  const unsigned doy = (153 * (m + (m > 2 ? -3 : 9)) + 2) / 5 + d - 1;
  const unsigned doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
  return era * 146097 + int32_t(doe) - 719468;
}
int32_t lastSunday(int y, unsigned m, unsigned lastDay) {
  int32_t d = daysFromCivil(y, m, lastDay);
  int32_t wd = (d + 4) % 7;  // 1970-01-01 was a Thursday; 0 = Sunday
  if (wd < 0) wd += 7;
  return d - wd;
}
// civil (year, month 1..12, day 1..31) from days since 1970-01-01 (Howard Hinnant's algorithm)
void civilFromDays(int64_t z, int& y, unsigned& m, unsigned& d) {
  z += 719468;
  const int64_t era = (z >= 0 ? z : z - 146096) / 146097;
  const unsigned doe = unsigned(z - era * 146097);
  const unsigned yoe = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365;
  y = int(yoe) + int(era) * 400;
  const unsigned doy = doe - (365 * yoe + yoe / 4 - yoe / 100);
  const unsigned mp = (5 * doy + 2) / 153;
  d = doy - (153 * mp + 2) / 5 + 1;
  m = mp + (mp < 10 ? 3 : -9);
  y += (m <= 2);
}
}  // namespace

Season Pet::season() const {
  if (seasonOverride_ >= 0 && seasonOverride_ <= 3) return Season(seasonOverride_);
  if (s.settings.clock == ClockState::None) return Season::Spring;
  int64_t local = int64_t(s.lastSimEpoch) + s.settings.tzOffsetSec;
  int64_t days = local >= 0 ? (local / 86400) : ((local - 86399) / 86400);
  int y = 0;
  unsigned m = 1, d = 1;
  civilFromDays(days, y, m, d);
  if (m >= 3 && m <= 5) return Season::Spring;
  if (m >= 6 && m <= 8) return Season::Summer;
  if (m >= 9 && m <= 11) return Season::Autumn;
  return Season::Winter;
}

uint32_t Pet::weatherBlock() const {
  if (s.settings.clock == ClockState::None) return 0;
  int64_t local = int64_t(s.lastSimEpoch) + s.settings.tzOffsetSec;
  int64_t days = local >= 0 ? (local / 86400) : ((local - 86399) / 86400);
  int64_t rem = local - days * 86400;
  uint32_t hour = uint32_t(rem / 3600);
  return uint32_t(days) * 6u + (hour / 4u);
}

Weather Pet::weather() const {
  if (weatherOverride_ >= 0 && weatherOverride_ <= 4) return Weather(weatherOverride_);
  if (s.settings.clock == ClockState::None) return Weather::Clear;
  uint32_t blk = weatherBlock();
  // Pure throwaway RNG: deterministic per pet & 4h block, never touches s.rngState.
  Pcg32 w(uint64_t(blk) ^ (uint64_t(s.motifSeed) << 32), 0x57454154484552ULL | 1ULL);
  uint32_t roll = w.below(100);
  // Cumulative weights for Clear, Mist, Rain, Storm, Snow (sum = 100)
  static const uint8_t kWeights[4][4] = {
      {45, 60, 90, 100},  // Spring: 45 Clear, 15 Mist, 30 Rain, 10 Storm,  0 Snow
      {60, 70, 85, 100},  // Summer: 60 Clear, 10 Mist, 15 Rain, 15 Storm,  0 Snow
      {40, 65, 90, 100},  // Autumn: 40 Clear, 25 Mist, 25 Rain, 10 Storm,  0 Snow
      {45, 60, 70, 70},   // Winter: 45 Clear, 15 Mist, 10 Rain,  0 Storm, 30 Snow
  };
  const uint8_t* cut = kWeights[int(season())];
  if (roll < cut[0]) return Weather::Clear;
  if (roll < cut[1]) return Weather::Mist;
  if (roll < cut[2]) return Weather::Rain;
  if (roll < cut[3]) return Weather::Storm;
  return Weather::Snow;
}

void Pet::setSeasonOverride(int8_t v) { seasonOverride_ = (v >= 0 && v <= 3) ? v : -1; }
void Pet::setWeatherOverride(int8_t v) {
  weatherOverride_ = (v >= 0 && v <= 4) ? v : -1;
  lastSnowBlock_ = 0xFFFFFFFFu;
}

const char* seasonName(Season s) {
  static const char* k[] = {"Spring", "Summer", "Autumn", "Winter"};
  return k[int(s) & 3];
}

const char* weatherName(Weather w) {
  static const char* k[] = {"Clear", "Mist", "Rain", "Storm", "Snow"};
  int i = int(w);
  return (i >= 0 && i < 5) ? k[i] : "Clear";
}

bool Pet::euSummerTime(uint32_t epoch) {
  int32_t days = int32_t(epoch / 86400);
  int y = 1970 + days / 366;  // estimate, then correct
  while (daysFromCivil(y + 1, 1, 1) <= days) ++y;
  while (daysFromCivil(y, 1, 1) > days) --y;
  int64_t start = int64_t(lastSunday(y, 3, 31)) * 86400 + 3600;
  int64_t end = int64_t(lastSunday(y, 10, 31)) * 86400 + 3600;
  return int64_t(epoch) >= start && int64_t(epoch) < end;
}

void Pet::updateTz(uint32_t epoch) {
  s.settings.tzOffsetSec = s.settings.zoneHours * 3600 + (s.settings.euSummer && euSummerTime(epoch) ? 3600 : 0);
}

bool Pet::sendOffOffered() const {
  if (s.stage != Stage::Elder || s.dormant) return false;
  uint32_t at = s.sendOffAskAtMin ? s.sendOffAskAtMin : rules::kSendOffAfterMin;
  return s.stageLivedMin >= at;
}

void Pet::sendOffLater() { s.sendOffAskAtMin = s.stageLivedMin + rules::kSendOffRetryMin; }

void Pet::noteCheckIn(uint32_t epoch) {
  if (s.settings.clock == ClockState::None) return;
  int64_t local = int64_t(epoch) + s.settings.tzOffsetSec;
  int h = int(((local % 86400) + 86400) % 86400) / 3600;
  uint32_t total = 0;
  for (uint8_t r : s.routine) total += r;
  if (total >= 4 && usualHourScore(epoch) >= 180) {
    nudge(Trait::Calm, 1);
    addDew(2);
  }
  if (s.routine[h] == 255)  // keep the shape, forget slowly
    for (uint8_t& r : s.routine) r /= 2;
  ++s.routine[h];
}

uint8_t Pet::usualHourScore(uint32_t epoch) const {
  int64_t local = int64_t(epoch) + s.settings.tzOffsetSec;
  int h = int(((local % 86400) + 86400) % 86400) / 3600;
  uint8_t peak = 0;
  for (uint8_t r : s.routine) peak = r > peak ? r : peak;
  return peak ? uint8_t(uint32_t(s.routine[h]) * 255 / peak) : 0;
}

uint16_t Pet::packMotifHead() const {
  MotifStep a = motif(0), b = motif(1);
  return uint16_t(0x100 | a.colour | ((a.len - 2) << 2) | (b.colour << 4) | ((b.len - 2) << 6));
}

Pet::MotifStep Pet::motif(int i) const {
  if ((s.inheritedMotif & 0x100) && i < 2) {  // a Dewstone keeps its parent's first two steps
    uint8_t v = uint8_t(s.inheritedMotif >> (i * 4));
    return {uint8_t(v & 3), uint8_t(2 + ((v >> 2) & 3))};
  }
  uint32_t x = s.motifSeed ^ (0x9E3779B9u * uint32_t(i + 1));
  x ^= x >> 15;
  x *= 0x2C1B3C6Du;
  x ^= x >> 12;
  return {uint8_t(x & 3), uint8_t(2 + ((x >> 8) % 4))};
}

}  // namespace pet
