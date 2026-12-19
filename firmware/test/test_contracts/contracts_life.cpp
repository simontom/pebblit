#include "contracts_harness.h"

using namespace pet;
using namespace th;
using namespace contracts_th;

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

// ------------------------------------------------------------------ 9. trait-led adults (Brightstone and Cobble:
// contracts_care.cpp) - each reachable by a realistic owner

static void contract_all_six_adults() {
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
  // A reading, Echo-playing attentive owner -> Glint
  {
    Life L;
    startLife(L);
    Profile pr;
    pr.proactive = true;
    for (uint32_t d = 0; d < 6; ++d) {
      for (const auto& t : kFour) {
        L.runTo(localAt(d, t.first, t.second));
        checkIn(L, pr);
        if (!L.p.asleep() && (t.first == 12 || t.first == 17)) L.p.readBook();
        if (!L.p.asleep() && t.first == 17 && L.p.canPlay() == Reaction::Ok) L.p.gameResult(true, Game::Echo);
      }
    }
    L.runTo(localAt(6, 7, 0));
    report("glint_curious", L);
    TEST_ASSERT_EQUAL(Stage::Glint, L.p.s.stage);
  }
  // An owner who spoils it with treats and extra meals -> Puddingstone
  {
    Life L;
    startLife(L);
    Profile pr;
    pr.proactive = true;
    for (uint32_t d = 0; d < 6; ++d) {
      for (const auto& t : kFour) {
        L.runTo(localAt(d, t.first, t.second));
        if (!L.p.asleep()) {  // treats first (before a meal fills it up), then the usual care
          L.p.feedRaindrop();
          L.p.feedRaindrop();
        }
        checkIn(L, pr);
      }
    }
    L.runTo(localAt(6, 7, 0));
    report("puddingstone_foodie", L);
    TEST_ASSERT_EQUAL(Stage::Puddingstone, L.p.s.stage);
  }
}

void run_contracts_life_tests() {
  UnitySetTestFile(__FILE__);
  RUN_TEST(contract_noclock_night);
  RUN_TEST(contract_clock_integrity);
  RUN_TEST(contract_energy_edges);
  RUN_TEST(contract_all_six_adults);
}
