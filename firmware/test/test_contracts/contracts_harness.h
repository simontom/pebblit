// Shared player-model harness for balancing contract tests (PLAN.md 2.9 / 7.2).
#pragma once
#include <unity.h>

#include <cstdio>
#include <cstdlib>
#include <utility>
#include <vector>

#include "../pet_test_helpers.h"

namespace contracts_th {

struct Profile {
  bool proactive = false;    // tops up meters before they call (attentive owner)
  bool mealEvery = false;    // a cracker at every check-in
  bool brushEvery = false;   // brush until clean at every check-in
  bool treatEvery = false;   // a snack or a game at every check-in
  bool wakeAtNight = false;  // wakes it during quiet hours to do the check-in care
  bool answerMossy = true;   // answers the burrs bubble
  bool brushMorning = false; // brushes until clean at the first check-in of the day
};

struct Life {
  pet::Pet p;
  bool everSick = false;
  bool everDormant = false;
  uint8_t minArrival = 100;  // lowest visible stat seen on arrival at a check-in
  uint32_t checkins = 0;
  uint16_t mostDewADay = 0;  // earned in one day of the pet's life; nobody here spends any
  uint16_t dewSeen = 0, dewAtDayStart = 0;
  uint32_t dewDay = 0;
  char worst[96] = "";

  void observe() {
    if (p.s.sick) everSick = true;
    if (p.s.dormant) everDormant = true;
    if (p.s.tick / 1440 != dewDay) {
      dewDay = p.s.tick / 1440;
      dewAtDayStart = dewSeen;
    }
    dewSeen = p.s.dew;
    if (dewSeen - dewAtDayStart > mostDewADay) mostDewADay = uint16_t(dewSeen - dewAtDayStart);
  }
  // Powered: the device sims every minute up to wall time t.
  void runTo(uint32_t t) {
    while (p.s.lastSimEpoch + 60 <= t) {
      p.advanceTo(p.s.lastSimEpoch + 60);
      observe();
    }
    p.advanceTo(t);
  }
};

inline uint8_t minVisible(const pet::PetState& s) {
  uint8_t m = s.full;
  if (s.joy < m) m = s.joy;
  if (s.clean < m) m = s.clean;
  if (s.energy < m) m = s.energy;
  return m;
}

inline void brushClean(pet::Pet& p) {
  for (int i = 0; i < 10 && p.s.clean < 100; ++i) p.brushSweep();
}

// Bored / Joy top-up: a game if it has the energy, otherwise a snack, otherwise nuzzles.
inline void cheer(Life& L, uint8_t target) {
  pet::Pet& p = L.p;
  if (p.s.joy >= target) return;
  if (p.canPlay() == pet::Reaction::Ok && p.s.energy >= 30) p.gameResult(L.checkins % 3 != 0);  // wins 2 of 3
  if (p.s.joy < target) p.feedRaindrop();
  for (int i = 0; i < 3 && p.s.joy < target; ++i) p.nuzzle();
}

inline void answerBubbles(Life& L, const Profile& pr, bool& wantBed) {
  pet::Pet& p = L.p;
  for (int guard = 0; guard < 12; ++guard) {
    pet::Need n = p.topNeed();
    if (n == pet::Need::None) break;
    p.markShown(n);  // the bubble is on screen
    switch (n) {
      case pet::Need::Sick:  // tea now, then a rest in the moss bed at the end of the check-in
        if (!p.s.teaGiven) p.mend();
        wantBed = true;
        break;
      case pet::Need::Tired:
        wantBed = true;
        break;
      case pet::Need::Hungry:
        p.feedCracker();
        break;
      case pet::Need::Mossy:
        if (pr.answerMossy) brushClean(p);
        break;
      case pet::Need::Bored:
        cheer(L, 25);
        break;
      default:
        break;
    }
    if (n == pet::Need::Sick || n == pet::Need::Tired || (n == pet::Need::Mossy && !pr.answerMossy)) {
      // That bubble stays up; a reasonable owner still handles the meters it can see in Status.
      if (p.needActive(pet::Need::Hungry)) p.feedCracker();
      if (pr.answerMossy && p.needActive(pet::Need::Mossy)) brushClean(p);
      if (p.needActive(pet::Need::Bored)) cheer(L, 25);
      break;
    }
  }
}

inline void checkIn(Life& L, const Profile& pr) {
  pet::Pet& p = L.p;
  ++L.checkins;
  if (std::getenv("TRACE")) {
    std::printf("  #%u %s sl=%d F%u J%u C%u E%u H%u sick=%d dorm=%d\n", unsigned(L.checkins), "", int(p.s.sleep),
                p.s.full, p.s.joy, p.s.clean, p.s.energy, p.s.health, p.s.sick, p.s.dormant);
  }
  p.setScreenOn(true);
  p.input();
  if (p.s.dormant) {  // "sleeping deeply - wake me gently"
    p.nuzzle();
    p.brushSweep();
    p.mend();
  } else {
    uint8_t m = minVisible(p.s);
    if (m < L.minArrival) {
      L.minArrival = m;
      std::snprintf(L.worst, sizeof L.worst, "check-in %u: F%u J%u C%u E%u H%u", unsigned(L.checkins),
                    p.s.full, p.s.joy, p.s.clean, p.s.energy, p.s.health);
    }
  }
  const bool night = p.inQuietHours(p.s.lastSimEpoch);
  const bool scheduledCare = pr.mealEvery || pr.brushEvery || pr.treatEvery || pr.proactive;
  if (p.asleep() && night && pr.wakeAtNight && scheduledCare) p.wake();
  if (p.s.sleep == pet::Sleep::Bed && !night) p.wake();

  bool wantBed = false;
  answerBubbles(L, pr, wantBed);

  if (!p.asleep()) {
    if (pr.mealEvery) p.feedCracker();
    if (pr.brushEvery || (pr.brushMorning && !night && (p.s.lastSimEpoch + 3600) % th::kDay < 10 * th::kHour)) {
      brushClean(p);
    }
    if (pr.treatEvery) {
      if (p.canPlay() == pet::Reaction::Ok && p.s.energy >= 40)
        p.gameResult(L.checkins % 3 != 0);
      else
        p.feedRaindrop();
    }
    if (pr.proactive) {
      if (p.s.full < 75) p.feedCracker();
      brushClean(p);
      cheer(L, 60);
      p.nuzzle();
    }
    if (wantBed && !night) p.tuckIntoBed();
  }
  p.setScreenOn(false);
}

using Sched = std::vector<std::pair<int, int>>;

inline void liveDay(Life& L, uint32_t day, const Sched& times, const Profile& pr) {
  for (const auto& t : times) {
    L.runTo(th::localAt(day, t.first, t.second));
    checkIn(L, pr);
  }
}

inline void startLife(Life& L, pet::ClockState cs = pet::ClockState::Known, uint32_t seed = 42u) {
  th::freshPet(L.p, cs, th::kStart, seed);
}

inline const Sched kFour = {{7, 30}, {12, 30}, {17, 30}, {21, 0}};
inline const Sched kWeekday = {{7, 30}, {17, 30}, {21, 0}};
inline const Sched kThree = {{7, 30}, {12, 30}, {17, 30}};

inline void report(const char* name, const Life& L) {
  std::printf("%s: stage=%s unanswered=%u answered=%u minArrival=%u (%s) sick=%d dormant=%d bond=%u avg=%u\n",
              name, pet::stageName(L.p.s.stage), L.p.s.ledger.unanswered, L.p.s.ledger.answered, L.minArrival,
              L.worst, L.everSick, L.everDormant, L.p.s.bond,
              L.p.s.ledger.samples ? unsigned(L.p.s.ledger.sampleSum / L.p.s.ledger.samples) : 0u);
}

}  // namespace contracts_th

void run_contracts_care_tests();
void run_contracts_life_tests();
void run_contracts_supper_tests();
