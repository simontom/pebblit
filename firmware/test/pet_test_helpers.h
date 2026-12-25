// Shared helpers for the native pet_core tests (included by test_rules and test_contracts).
// Not a test suite itself: PlatformIO only builds folders named test_*.
#pragma once
#include <unity.h>

#include <cstdint>
#include <cstring>
#include <initializer_list>

#include "pet.h"

namespace th {

using namespace pet;

// Monday 2026-01-05 06:00 UTC = 07:00 local with tzOffsetSec 3600 (CET).
constexpr uint32_t kStart = 1767592800u;
constexpr uint32_t kMin = 60, kHour = 3600, kDay = 86400;

// Epoch of local day `day` (0 = Monday 2026-01-05) at hh:mm, for tzOffsetSec = 3600.
inline uint32_t localAt(uint32_t day, uint32_t hh, uint32_t mm) {
  return kStart - 7 * kHour + day * kDay + hh * kHour + mm * kMin;
}

// A hatched pet whose sim starts at local 07:00, Known clock, CET.
inline void freshPet(Pet& p, ClockState cs = ClockState::Known, uint32_t start = kStart, uint32_t seed = 42u) {
  p = Pet();
  p.seed(seed, 54u);
  p.s.settings.clock = cs;
  p.s.settings.tzOffsetSec = 3600;
  p.s.lastSimEpoch = start;
  p.hatch();
}

inline bool sameCall(const Call& a, const Call& b) {
  return a.active == b.active && a.shown == b.shown && a.counted == b.counted && a.occasions == b.occasions &&
         a.ageMin == b.ageMin;
}

inline bool sameSettings(const Settings& a, const Settings& b) {
  return a.clock == b.clock && a.tzOffsetSec == b.tzOffsetSec && a.quietStartMin == b.quietStartMin &&
         a.quietEndMin == b.quietEndMin && a.paused == b.paused && a.zoneHours == b.zoneHours &&
         a.euSummer == b.euSummer && a.rotateMode == b.rotateMode &&
         a.momentYear == b.momentYear && a.momentMask == b.momentMask;
}

// Field-by-field comparison across all Schema 1..11 fields (struct padding makes memcmp unreliable).
inline bool sameState(const PetState& a, const PetState& b) {
  bool ok = a.stage == b.stage && std::strncmp(a.name, b.name, sizeof(a.name)) == 0 && a.full == b.full &&
            a.joy == b.joy && a.clean == b.clean && a.energy == b.energy && a.health == b.health &&
            a.bond == b.bond && a.sleep == b.sleep && a.sick == b.sick && a.dormant == b.dormant &&
            a.armed == b.armed && a.teaGiven == b.teaGiven && a.groggy == b.groggy &&
            a.immunityMin == b.immunityMin && a.lowCleanMin == b.lowCleanMin && a.restMin == b.restMin &&
            a.idleMin == b.idleMin && a.mossTimer[0] == b.mossTimer[0] && a.mossTimer[1] == b.mossTimer[1] &&
            a.snackAt[0] == b.snackAt[0] && a.snackAt[1] == b.snackAt[1] && a.snackAt[2] == b.snackAt[2] &&
            a.reviveActions == b.reviveActions && a.reviveStartTick == b.reviveStartTick &&
            a.nuzzleToday == b.nuzzleToday && a.bondToday == b.bondToday && a.bondDay == b.bondDay &&
            a.accFull == b.accFull && a.accJoy == b.accJoy && a.accEnergy == b.accEnergy &&
            a.accHealth == b.accHealth && a.ledger.answered == b.ledger.answered &&
            a.ledger.unanswered == b.ledger.unanswered && a.ledger.sampleSum == b.ledger.sampleSum &&
            a.ledger.samples == b.ledger.samples && a.ledger.lowSamples == b.ledger.lowSamples && a.lastSimEpoch == b.lastSimEpoch && a.tick == b.tick &&
            a.stageLivedMin == b.stageLivedMin && a.totalLivedMin == b.totalLivedMin &&
            a.rngState == b.rngState && a.rngInc == b.rngInc && a.motifSeed == b.motifSeed &&
            a.sendOffAskAtMin == b.sendOffAskAtMin && a.inheritedMotif == b.inheritedMotif &&
            a.adultForm == b.adultForm && a.inheritedTrait == b.inheritedTrait &&
            a.dormantMin == b.dormantMin && a.wanderedOff == b.wanderedOff && a.souvenirs == b.souvenirs &&
            a.exerciseToday == b.exerciseToday && a.liftBest == b.liftBest && a.danceBest == b.danceBest &&
            a.dripBest == b.dripBest && a.skipBest == b.skipBest && a.lambBest == b.lambBest && a.hatchEpoch == b.hatchEpoch && a.dew == b.dew &&
            a.dewToday == b.dewToday && a.riverBerry == b.riverBerry && a.roomTheme == b.roomTheme &&
            a.ownedThemes == b.ownedThemes && a.bedStyle == b.bedStyle && a.ownedBeds == b.ownedBeds &&
            a.weatherSeenMask == b.weatherSeenMask && a.seasonSeenMask == b.seasonSeenMask &&
            a.formsRaised == b.formsRaised &&
            sameSettings(a.settings, b.settings);
  for (int i = 0; i < 24; ++i) ok = ok && a.routine[i] == b.routine[i];
  for (int i = 0; i < 6; ++i) ok = ok && sameCall(a.calls[i], b.calls[i]);
  for (int i = 0; i < 5; ++i) ok = ok && a.traits[i] == b.traits[i];
  return ok;
}

}  // namespace th
