// Balancing contract (PLAN.md 2.9 / 7.2): player profiles drive the Pet API minute by minute.
// "The contract is the spec": rule numbers are tuned until these pass.
#include <unity.h>

#include <cstdio>
#include <cstdlib>
#include <utility>
#include <vector>

#include "../pet_test_helpers.h"

using namespace pet;
using namespace th;

void setUp() {}
void tearDown() {}

// ------------------------------------------------------------------ player model

struct Profile {
  bool proactive = false;   // tops up meters before they call (attentive owner)
  bool mealEvery = false;   // a cracker at every check-in
  bool brushEvery = false;  // brush until clean at every check-in
  bool treatEvery = false;  // a snack or a game at every check-in
  bool wakeAtNight = false; // wakes it during quiet hours to do the check-in care
  bool answerMossy = true;  // answers the burrs bubble
  bool brushMorning = false;  // brushes until clean at the first check-in of the day
};

struct Life {
  Pet p;
  bool everSick = false;
  bool everDormant = false;
  uint8_t minArrival = 100;  // lowest visible stat seen on arrival at a check-in
  uint32_t checkins = 0;
  char worst[96] = "";

  void observe() {
    if (p.s.sick) everSick = true;
    if (p.s.dormant) everDormant = true;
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

static uint8_t minVisible(const PetState& s) {
  uint8_t m = s.full;
  if (s.joy < m) m = s.joy;
  if (s.clean < m) m = s.clean;
  if (s.energy < m) m = s.energy;
  return m;
}

static void brushClean(Pet& p) {
  for (int i = 0; i < 10 && p.s.clean < 100; ++i) p.brushSweep();
}

// Bored / Joy top-up: a game if it has the energy, otherwise a snack, otherwise nuzzles.
static void cheer(Life& L, uint8_t target) {
  Pet& p = L.p;
  if (p.s.joy >= target) return;
  if (p.canPlay() == Reaction::Ok && p.s.energy >= 30) p.gameResult(L.checkins % 3 != 0);  // wins 2 of 3
  if (p.s.joy < target) p.feedRaindrop();
  for (int i = 0; i < 3 && p.s.joy < target; ++i) p.nuzzle();
}

static void answerBubbles(Life& L, const Profile& pr, bool& wantBed) {
  Pet& p = L.p;
  for (int guard = 0; guard < 12; ++guard) {
    Need n = p.topNeed();
    if (n == Need::None) break;
    p.markShown(n);  // the bubble is on screen
    switch (n) {
      case Need::Sick:  // tea now, then a rest in the moss bed at the end of the check-in
        if (!p.s.teaGiven) p.mend();
        wantBed = true;
        break;
      case Need::Tired:
        wantBed = true;
        break;
      case Need::Hungry:
        p.feedCracker();
        break;
      case Need::Mossy:
        if (pr.answerMossy) brushClean(p);
        break;
      case Need::Bored:
        cheer(L, 25);
        break;
      default:
        break;
    }
    if (n == Need::Sick || n == Need::Tired || (n == Need::Mossy && !pr.answerMossy)) {
      // That bubble stays up; a reasonable owner still handles the meters it can see in Status.
      if (p.needActive(Need::Hungry)) p.feedCracker();
      if (pr.answerMossy && p.needActive(Need::Mossy)) brushClean(p);
      if (p.needActive(Need::Bored)) cheer(L, 25);
      break;
    }
  }
}

static void checkIn(Life& L, const Profile& pr) {
  Pet& p = L.p;
  ++L.checkins;
  if (getenv("TRACE")) std::printf("  #%u %s sl=%d F%u J%u C%u E%u H%u sick=%d dorm=%d\n", unsigned(L.checkins), "", int(p.s.sleep), p.s.full, p.s.joy, p.s.clean, p.s.energy, p.s.health, p.s.sick, p.s.dormant);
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
  if (p.s.sleep == Sleep::Bed && !night) p.wake();

  bool wantBed = false;
  answerBubbles(L, pr, wantBed);

  if (!p.asleep()) {
    if (pr.mealEvery) p.feedCracker();
    if (pr.brushEvery || (pr.brushMorning && !night && (p.s.lastSimEpoch + 3600) % kDay < 10 * kHour)) brushClean(p);
    if (pr.treatEvery) {
      if (p.canPlay() == Reaction::Ok && p.s.energy >= 40)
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

static void liveDay(Life& L, uint32_t day, const Sched& times, const Profile& pr) {
  for (const auto& t : times) {
    L.runTo(localAt(day, t.first, t.second));
    checkIn(L, pr);
  }
}

static void startLife(Life& L, ClockState cs = ClockState::Known) { freshPet(L.p, cs); }

static const Sched kFour = {{7, 30}, {12, 30}, {17, 30}, {21, 0}};
static const Sched kWeekday = {{7, 30}, {17, 30}, {21, 0}};
static const Sched kThree = {{7, 30}, {12, 30}, {17, 30}};

static void report(const char* name, const Life& L) {
  std::printf("%s: stage=%s unanswered=%u answered=%u minArrival=%u (%s) sick=%d dormant=%d bond=%u avg=%u\n",
              name, stageName(L.p.s.stage), L.p.s.ledger.unanswered, L.p.s.ledger.answered, L.minArrival,
              L.worst, L.everSick, L.everDormant, L.p.s.bond,
              L.p.s.ledger.samples ? unsigned(L.p.s.ledger.sampleSum / L.p.s.ledger.samples) : 0u);
}

// ------------------------------------------------------------------ 1. attentive

static void contract_attentive() {
  Life L;
  startLife(L);
  Profile pr;
  pr.proactive = true;
  pr.wakeAtNight = true;  // 21:00 is inside quiet hours (19:00-07:00): the evening care wakes it
  for (uint32_t d = 0; d < 6; ++d) liveDay(L, d, kFour, pr);
  L.runTo(localAt(6, 7, 0));
  report("attentive", L);
  TEST_ASSERT_TRUE_MESSAGE(L.minArrival >= 40, L.worst);
  TEST_ASSERT_EQUAL_UINT16(0, L.p.s.ledger.unanswered);
  TEST_ASSERT_FALSE(L.everSick);
  TEST_ASSERT_EQUAL(Stage::Brightstone, L.p.s.stage);
}

// ------------------------------------------------------------------ 2. busy worker

static void contract_busy_worker() {
  Life L;
  startLife(L);  // Monday 07:00
  Profile pr;
  pr.mealEvery = pr.brushEvery = pr.treatEvery = true;
  pr.wakeAtNight = true;
  for (uint32_t d = 0; d < 7; ++d) liveDay(L, d, (d % 7) < 5 ? kWeekday : kFour, pr);
  L.runTo(localAt(7, 7, 0));
  report("busy_worker", L);
  TEST_ASSERT_EQUAL_UINT16(0, L.p.s.ledger.unanswered);
  TEST_ASSERT_FALSE(L.everSick);
  TEST_ASSERT_EQUAL(Stage::Brightstone, L.p.s.stage);
}

// ------------------------------------------------------------------ 3. fed 3 times, brushed once a day

static void contract_fed3_brushed1() {
  Life L;
  startLife(L);
  Profile pr;
  pr.mealEvery = true;
  pr.brushMorning = true;   // the one brushing of the day
  pr.answerMossy = false;   // and no other brushing
  for (uint32_t d = 0; d < 7; ++d) liveDay(L, d, kThree, pr);
  L.runTo(localAt(7, 7, 0));
  report("fed3_brushed1", L);
  // Holds since Joy no longer falls while asleep (decision 2026-12-12).
  TEST_ASSERT_FALSE(L.everSick);
}

// ------------------------------------------------------------------ 4. 72 h of powered neglect

static void contract_neglect72() {
  Life L;
  startLife(L);
  L.runTo(kStart + 72 * kHour);
  report("neglect72", L);
  TEST_ASSERT_TRUE(L.p.s.dormant);  // the worst outcome: a deep sleep, never permanent
  TEST_ASSERT_EQUAL(Reaction::Ok, L.p.nuzzle());
  TEST_ASSERT_EQUAL(Reaction::Ok, L.p.brushSweep());
  TEST_ASSERT_EQUAL(Reaction::Revived, L.p.mend());
  TEST_ASSERT_FALSE(L.p.s.dormant);
  TEST_ASSERT_EQUAL_UINT8(50, L.p.s.health);

  // the same 72 h as one catch-up after the board was off (capped, same rules) also ends Dormant
  Pet q;
  freshPet(q);
  q.advanceTo(kStart + 200 * kHour);
  TEST_ASSERT_TRUE(q.s.dormant);
}

// ------------------------------------------------------------------ 5. weekend-only, away a week

static void contract_weekend_only() {
  Life L;
  startLife(L);  // hatched on a Monday, then left alone until Saturday
  Profile pr;    // answers bubbles and revives, nothing more
  bool adult = false;
  for (uint32_t d = 0; d < 7 * 8 && !adult; ++d) {
    if (d % 7 >= 5) {
      liveDay(L, d, kFour, pr);
      TEST_ASSERT_FALSE_MESSAGE(L.p.s.dormant, "still Dormant after a weekend check-in day");
    }
    adult = L.p.s.stage == Stage::Brightstone || L.p.s.stage == Stage::Cobble;
    if (!adult) L.runTo(localAt(d + 1, 0, 0));
  }
  report("weekend_only", L);
  TEST_ASSERT_TRUE_MESSAGE(adult, "never grew up");
  TEST_ASSERT_EQUAL(Stage::Cobble, L.p.s.stage);
}

static void contract_away_week() {
  Life L;
  startLife(L);
  Profile pr;
  pr.proactive = true;
  liveDay(L, 0, kFour, pr);
  liveDay(L, 1, kFour, pr);
  // away for 7 days, powered, not paused
  L.runTo(localAt(9, 7, 30));
  TEST_ASSERT_TRUE(L.p.s.dormant);
  report("away_week (return)", L);

  // first normal check-in day: 3 check-ins; the first one revives
  checkIn(L, pr);
  TEST_ASSERT_FALSE(L.p.s.dormant);
  L.everSick = false;
  liveDay(L, 9, {{12, 30}, {17, 30}}, pr);
  L.runTo(localAt(9, 23, 59));
  report("away_week (end of day 1)", L);
  TEST_ASSERT_FALSE_MESSAGE(L.everSick, "sick on the revive day");
  TEST_ASSERT_TRUE_MESSAGE(L.p.s.health >= 45, "Health below 45 at the end of the revive day");
  // ... and not sick again within the next 24 h with 3 check-ins a day
  liveDay(L, 10, kThree, pr);
  L.runTo(localAt(10, 23, 59));
  report("away_week (end of day 2)", L);
  TEST_ASSERT_FALSE(L.everSick);
  TEST_ASSERT_FALSE(L.p.s.dormant);
}

static void contract_away_week_paused_or_switched_off() {
  Life L;
  startLife(L);
  Profile pr;
  pr.proactive = true;
  liveDay(L, 0, kFour, pr);
  L.runTo(localAt(0, 22, 0));
  PetState before = L.p.s;

  // Pause on: time passes, nothing is simulated
  Pet paused;
  paused.s = before;
  paused.s.settings.paused = true;
  paused.advanceTo(localAt(7, 22, 0));
  paused.s.settings.paused = false;
  paused.s.lastSimEpoch = before.lastSimEpoch;  // compare the sim state only
  TEST_ASSERT_TRUE(sameState(before, paused.s));

  // switched off: cold boot at the last saved epoch, then the clock is set (rebase, 4.7)
  Pet off;
  off.s = before;
  off.s.settings.clock = ClockState::Approx;
  off.advanceTo(before.lastSimEpoch);
  off.onClockStepped(before.lastSimEpoch, localAt(7, 22, 0));
  off.s.settings.clock = ClockState::Known;
  TEST_ASSERT_EQUAL_UINT32(0, off.advanceTo(localAt(7, 22, 0)));
  off.s.lastSimEpoch = before.lastSimEpoch;
  TEST_ASSERT_TRUE(sameState(before, off.s));
}

// ------------------------------------------------------------------ 6. no-clock night

static void contract_noclock_night() {
  Life L;
  startLife(L, ClockState::None);
  Profile pr;
  pr.proactive = true;  // a caring owner who never uses the bed
  for (uint32_t d = 0; d < 4; ++d) liveDay(L, d, kFour, pr);  // 21:00 -> 07:30 = 10.5 h nights
  L.runTo(localAt(4, 7, 30));
  checkIn(L, pr);
  report("noclock_night", L);
  TEST_ASSERT_EQUAL_UINT16(0, L.p.s.ledger.unanswered);
  TEST_ASSERT_FALSE(L.everDormant);
}

// ------------------------------------------------------------------ 7. clock integrity

static void contract_clock_integrity() {
  // cold boot, then the clock is set 5 days later: zero decay and zero aging
  Life L;
  startLife(L);
  Profile pr;
  pr.proactive = true;
  liveDay(L, 0, kThree, pr);
  PetState saved = L.p.s;
  Pet boot;
  boot.s = saved;
  boot.s.settings.clock = ClockState::Approx;
  TEST_ASSERT_EQUAL_UINT32(0, boot.advanceTo(saved.lastSimEpoch));
  boot.onClockStepped(saved.lastSimEpoch, saved.lastSimEpoch + 5 * kDay);
  boot.s.settings.clock = ClockState::Known;
  TEST_ASSERT_EQUAL_UINT32(0, boot.advanceTo(saved.lastSimEpoch + 5 * kDay));
  TEST_ASSERT_EQUAL_UINT32(saved.totalLivedMin, boot.s.totalLivedMin);
  TEST_ASSERT_EQUAL_UINT8(saved.full, boot.s.full);
  TEST_ASSERT_EQUAL_UINT8(saved.joy, boot.s.joy);
  TEST_ASSERT_EQUAL_UINT8(saved.clean, boot.s.clean);
  TEST_ASSERT_EQUAL_UINT8(saved.energy, boot.s.energy);

  // stepped back 1 h: no change
  Pet back;
  back.s = saved;
  uint32_t now = saved.lastSimEpoch + 30;
  back.onClockStepped(now, now - kHour);
  TEST_ASSERT_EQUAL_UINT32(0, back.advanceTo(now - kHour));
  TEST_ASSERT_TRUE(sameState(saved, [&] { PetState t = back.s; t.lastSimEpoch += kHour; return t; }()));

  // NTP-style +90 s corrections every hour for a day: exactly the same number of ticks
  Pet a, b;
  freshPet(a);
  freshPet(b);
  uint32_t wallB = kStart;
  for (int h = 1; h <= 24; ++h) {
    a.advanceTo(kStart + h * kHour);
    b.advanceTo(wallB + kHour);
    b.onClockStepped(wallB + kHour, wallB + kHour + 90);
    wallB += kHour + 90;
    b.advanceTo(wallB);
  }
  TEST_ASSERT_EQUAL_UINT32(a.s.tick, b.s.tick);
  TEST_ASSERT_EQUAL_UINT32(24 * 60, b.s.tick);
}

// ------------------------------------------------------------------ 8. energy edges

static void contract_energy_edges() {
  Pet p;
  freshPet(p);
  p.setScreenOn(true);
  p.s.energy = 90;
  // games until it is too sleepy: refused below 15
  int games = 0;
  while (p.canPlay() == Reaction::Ok) {
    p.gameResult(true);
    ++games;
  }
  TEST_ASSERT_EQUAL(Reaction::TooSleepy, p.canPlay());
  TEST_ASSERT_TRUE(p.s.energy < 15);
  TEST_ASSERT_EQUAL(8, games);  // 90 -> 10

  // kept busy (input every minute) until Energy hits 0: auto-nap at once
  while (p.s.energy > 0) {
    p.input();
    p.advanceTo(p.s.lastSimEpoch + 60);
    if (p.s.energy > 0) TEST_ASSERT_EQUAL(Sleep::Awake, p.s.sleep);
  }
  TEST_ASSERT_EQUAL(Sleep::Nap, p.s.sleep);
  // left alone: the nap ends at Energy 70
  p.setScreenOn(false);
  int guard = 0;
  while (p.s.sleep == Sleep::Nap && guard++ < 400) p.advanceTo(p.s.lastSimEpoch + 60);
  TEST_ASSERT_EQUAL(Sleep::Awake, p.s.sleep);
  TEST_ASSERT_EQUAL_UINT8(70, p.s.energy);
  TEST_ASSERT_EQUAL(Reaction::Ok, p.canPlay());
}

// ------------------------------------------------------------------ 9. M8b second axis (Skimmer & Driftle)

static void contract_second_axis_all_four_adults() {
  // Play-heavy attentive owner -> Skimmer
  {
    Life L;
    startLife(L);
    Profile pr;
    pr.proactive = true;
    pr.wakeAtNight = true;
    for (uint32_t d = 0; d < 6; ++d) {
      liveDay(L, d, kFour, pr);
      if (L.p.canPlay() == Reaction::Ok) L.p.gameResult(true, Game::Leaves);
      if (L.p.canPlay() == Reaction::Ok) L.p.gameResult(true, Game::Dance);
      if (L.p.canPlay() == Reaction::Ok) L.p.gameResult(true, Game::Lift);
    }
    L.runTo(localAt(6, 7, 0));
    report("skimmer_play", L);
    TEST_ASSERT_EQUAL(Stage::Skimmer, L.p.s.stage);
  }
  // Calm, routine-heavy attentive owner -> Driftle
  {
    Life L;
    startLife(L);
    Profile pr;
    pr.proactive = true;
    pr.wakeAtNight = true;
    for (uint32_t d = 0; d < 6; ++d) {
      for (int h : {8, 12, 17, 19}) {
        L.runTo(localAt(d, h, 0));
        L.p.noteCheckIn(L.p.s.lastSimEpoch);
        checkIn(L, pr);
        if (h == 19 && !L.p.asleep()) L.p.tuckIntoBed();
      }
    }
    L.runTo(localAt(6, 7, 0));
    report("driftle_calm", L);
    TEST_ASSERT_EQUAL(Stage::Driftle, L.p.s.stage);
  }
}

int main(int, char**) {
  UNITY_BEGIN();
  RUN_TEST(contract_attentive);
  RUN_TEST(contract_busy_worker);
  RUN_TEST(contract_fed3_brushed1);
  RUN_TEST(contract_neglect72);
  RUN_TEST(contract_weekend_only);
  RUN_TEST(contract_away_week);
  RUN_TEST(contract_away_week_paused_or_switched_off);
  RUN_TEST(contract_noclock_night);
  RUN_TEST(contract_clock_integrity);
  RUN_TEST(contract_energy_edges);
  RUN_TEST(contract_second_axis_all_four_adults);
  return UNITY_END();
}
