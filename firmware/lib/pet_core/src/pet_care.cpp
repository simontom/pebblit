#include "pet_internal.h"

namespace pet {

using detail::blocked;
using detail::clampAdd;

const char* themeName(uint8_t id) {
  static const char* k[rules::kThemeCount] = {"Dusk", "Dawn Mist", "Autumn Gold", "Moonlit Cove"};
  return id < rules::kThemeCount ? k[id] : "?";
}

uint8_t themeCost(uint8_t id) {
  static const uint8_t k[rules::kThemeCount] = {0, 25, 35, 45};
  return id < rules::kThemeCount ? k[id] : 255;
}

const char* bedName(uint8_t id) {
  static const char* k[rules::kBedCount] = {"Moss Bed", "Driftwood", "Flat Fern", "Wool"};
  return id < rules::kBedCount ? k[id] : "?";
}

uint8_t bedCost(uint8_t id) {
  static const uint8_t k[rules::kBedCount] = {0, 20, 30, 40};
  return id < rules::kBedCount ? k[id] : 255;
}

void Pet::rollDay() {
  uint32_t day = s.tick / 1440;
  if (day != s.bondDay) {
    s.bondDay = day;
    s.bondToday = 0;
    s.nuzzleToday = 0;
    s.exerciseToday = 0;
    s.dewToday = 0;
    tossToday_ = 0;
  }
}

void Pet::addBond(uint8_t n) {
  rollDay();
  if (s.bondToday >= 15) return;
  if (s.bondToday + n > 15) n = 15 - s.bondToday;
  s.bondToday += n;
  s.bond = uint8_t(s.bond + n > 255 ? 255 : s.bond + n);
}

void Pet::addDew(uint8_t n) {
  rollDay();
  if (s.dewToday >= rules::kDewDailyCap) return;
  if (s.dewToday + n > rules::kDewDailyCap) n = rules::kDewDailyCap - s.dewToday;
  s.dewToday += n;
  uint32_t next = uint32_t(s.dew) + n;
  s.dew = uint16_t(next > rules::kDewMax ? rules::kDewMax : next);
}

bool Pet::motionDew() {
  rollDay();  // before the comparison: a new day resets the count
  const auto before = s.dewToday;
  addDew(1);
  return s.dewToday != before;
}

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

bool Pet::buyOrSelectBed(uint8_t id) {
  if (id >= rules::kBedCount) return false;
  uint8_t bit = uint8_t(1u << id);
  if (s.ownedBeds & bit) {
    s.bedStyle = id;
    return true;
  }
  uint8_t cost = bedCost(id);
  if (s.dew < cost) return false;
  s.dew -= cost;
  s.ownedBeds |= bit;
  s.bedStyle = id;
  return true;
}

int Pet::buyMysteryPebble() {
  if (s.dew < rules::kMysteryCost || allFindablesOwned()) return -1;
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

Reaction Pet::feedCracker() {
  Reaction b = blocked(s);
  if (b != Reaction::Ok) return b;
  if (s.full >= rules::kFullRefuse) return Reaction::Full;
  const bool needed = s.full < rules::kFoodieMealFull;  // only a meal it did not need makes it more of a foodie
  s.full = clampAdd(s.full, 30);
  if (favouriteFood() == Food::Cracker) s.joy = clampAdd(s.joy, 5);
  if (perkForm() == Stage::Puddingstone) s.joy = clampAdd(s.joy, 4);  // Puddingstone perk: loves its meals
  if (!needed) nudge(Trait::HungryHearted, 1);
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
  if (s.sleep == Sleep::Awake) bedtimeCalm();
  s.sleep = Sleep::Bed;
  return Reaction::Ok;
}

void Pet::bedtimeCalm() {
  uint32_t day = s.tick / 1440;
  nudge(Trait::Calm, lastBedCalmDay_ != day ? 4 : 1);
  lastBedCalmDay_ = day;
}

Reaction Pet::rockToSleep() {
  if (s.dormant) return Reaction::Dormant;
  if (s.sleep == Sleep::Awake) {
    rollDay();
    bedtimeCalm();
    uint32_t day = s.tick / 1440;
    if (lastRockDay_ != day) {
      lastRockDay_ = day;
      nudge(Trait::Calm, 1);
      addBond(2);
      addDew(1);
    }
  }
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
  rollDay();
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
  addDew(perkForm() == Stage::Glint ? 2 : 1);  // Glint perk: a curious reader finds more dew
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

Reaction Pet::tossCatch() {
  if (s.stage == Stage::Dewstone) return Reaction::Refused;
  if (s.dormant) return Reaction::Dormant;
  if (s.sleep != Sleep::Awake) return Reaction::Asleep;
  rollDay();
  if (tossToday_ < 5) {
    ++tossToday_;
    s.joy = clampAdd(s.joy, 2);
    nudge(Trait::Playful, 1);
  }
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

void Pet::gameResult(bool won) {
  s.joy = clampAdd(s.joy, won ? 15 : 8);
  s.energy = clampAdd(s.energy, -10);
  addBond(2);
  addDew(won ? 3 : 1);
}

bool Pet::gameResult(bool won, Game g, uint16_t score) {
  gameResult(won);
  if (perkForm() == Stage::Skimmer) addDew(1);  // Skimmer perk: +1 Dew per game
  if (g == favouriteGame()) s.joy = clampAdd(s.joy, 5);
  nudge(Trait::Playful, 2);
  if (g == Game::Lift || g == Game::Dance) {  // a workout: hungrier, a bit sweaty, fitter
    rollDay();
    s.full = clampAdd(s.full, -4);
    s.clean = clampAdd(s.clean, g == Game::Dance ? -10 : -6);  // dancing splashes mud about
    s.energy = clampAdd(s.energy, -5);
    if (s.exerciseToday < 2 && !s.sick) s.health = clampAdd(s.health, 3);
    if (s.exerciseToday < 255) ++s.exerciseToday;
    nudge(g == Game::Lift ? Trait::HungryHearted : Trait::Playful, 1);
  }
  if (g == Game::Echo || g == Game::Drip) nudge(Trait::Curious, 1);
  if (g == Game::Skip || g == Game::Lamb) nudge(Trait::Calm, 1);  // patience by the water

  const uint8_t clamped = score > 255 ? 255 : uint8_t(score);
  uint8_t* best = nullptr;
  if (g == Game::Lift) best = &s.liftBest;
  else if (g == Game::Dance) best = &s.danceBest;
  else if (g == Game::Drip) best = &s.dripBest;
  else if (g == Game::Skip) best = &s.skipBest;
  else if (g == Game::Lamb) best = &s.lambBest;
  if (best && clamped > *best) {
    *best = clamped;
    return true;
  }
  return false;
}

}  // namespace pet
