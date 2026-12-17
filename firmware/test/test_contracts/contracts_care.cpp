#include "contracts_harness.h"

using namespace pet;
using namespace th;
using namespace contracts_th;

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
  pr.brushMorning = true;  // the one brushing of the day
  pr.answerMossy = false;  // and no other brushing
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

void run_contracts_care_tests() {
  UnitySetTestFile(__FILE__);
  RUN_TEST(contract_attentive);
  RUN_TEST(contract_busy_worker);
  RUN_TEST(contract_fed3_brushed1);
  RUN_TEST(contract_neglect72);
  RUN_TEST(contract_weekend_only);
  RUN_TEST(contract_away_week);
  RUN_TEST(contract_away_week_paused_or_switched_off);
}
