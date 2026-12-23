#include "pet_internal.h"

namespace pet {

using detail::clampAdd;
using detail::kBedtimeUnit;
using detail::kUnit;

namespace {

uint16_t fullnessPeriod(Stage st) {
  switch (st) {
    case Stage::Elder: return 14;  // an old stone needs a little less
    case Stage::Pebbling: return 10;
    case Stage::Child:
    case Stage::Teen: return 11;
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

bool Pet::halfRate() const { return s.sleep != Sleep::Awake; }

void Pet::tick() {
  ++s.tick;
  if (s.stage == Stage::Dewstone) {  // nothing decays before the hatch
    ++s.totalLivedMin;
    ++s.stageLivedMin;
    return;
  }
  if (screenOn_) recordObservation();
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
  if (s.sleep == Sleep::Awake && s.energy == 0 && !company_) s.sleep = Sleep::Nap;

  for (auto& t : s.mossTimer) {  // burr events scheduled by meals
    if (t && --t == 0) s.clean = clampAdd(s.clean, perkForm() == Stage::Cobble ? -18 : -20);  // Cobble perk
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
      if (company_) break;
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
    // Driftle perk: rests a quarter faster when tucked into bed
    s.accEnergy += (s.sleep == Sleep::Bed && perkForm() == Stage::Driftle) ? kUnit * 5 / 4 : kUnit;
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
  const bool ageable =
      s.sleep == Sleep::Awake && !inQuietHours(s.lastSimEpoch) && !s.settings.paused && !company_;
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
    addDew(perkForm() == Stage::Brightstone ? 3 : 2);  // Brightstone perk: +1 Dew for an answered wish
  }
  c = Call();
}

void Pet::sampleLedger() {
  const uint32_t mean = (s.full + s.joy + s.clean + s.energy) / 4;
  s.ledger.sampleSum += mean;
  ++s.ledger.samples;
  if ((s.sick || mean < rules::kCallBelow) && s.ledger.lowSamples < 0xFFFF) ++s.ledger.lowSamples;
}

void Pet::setScreenOn(bool on) {
  if (on && !screenOn_)
    for (bool& b : shownThisOccasion_) b = false;
  screenOn_ = on;
  if (screenOn_) recordObservation();
}

bool Pet::recordObservation() {
  if (!screenOn_ || s.stage == Stage::Dewstone || s.settings.clock == ClockState::None) return false;
  uint8_t wBefore = s.weatherSeenMask;
  uint8_t sBefore = s.seasonSeenMask;
  if (!weatherOverridden()) s.weatherSeenMask |= uint8_t(1u << int(weather()));
  if (!seasonOverridden()) s.seasonSeenMask |= uint8_t(1u << int(season()));
  return s.weatherSeenMask != wBefore || s.seasonSeenMask != sBefore;
}

uint8_t Pet::weatherSeenCount() const {
  uint8_t n = 0;
  for (int i = 0; i < 5; ++i) n += uint8_t((s.weatherSeenMask >> i) & 1u);
  return n;
}

uint8_t Pet::seasonSeenCount() const {
  uint8_t n = 0;
  for (int i = 0; i < 4; ++i) n += uint8_t((s.seasonSeenMask >> i) & 1u);
  return n;
}

void Pet::input() {
  s.idleMin = 0;
  if (s.sleep == Sleep::Nap) {  // input ends an auto-nap, a little groggy
    s.sleep = Sleep::Awake;
    s.groggy = true;
  }
}

void Pet::keepCompany(bool on) {
  if (company_ && !on && inQuietHours(s.lastSimEpoch)) stayUp_ = true;  // from now on it counts as woken
  company_ = on;
}

void Pet::markShown(Need n) {
  if (!screenOn_ || company_ || n == Need::None) return;  // a visit is never the reason that a call ages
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

}  // namespace pet
