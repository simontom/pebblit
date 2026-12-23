#include "contracts_harness.h"

using namespace pet;
using namespace th;
using namespace contracts_th;

// ------------------------------------------------------------------ 10. a supper with friends a day (Feature 7):
// pairs of lives with the same seed and the same player, one of them with a visit at the end of each day's care

#ifdef PET_NATIVE
static constexpr uint32_t kSeeds = 40;
#else
static constexpr uint32_t kSeeds = 3;  // on the board
#endif
static constexpr uint32_t kAtTheLeafMin = 5;  // finding a leaf, waiting for friends and six courses

struct PlayStyle {
  const char* name;
  const Sched& weekdays;
  const Sched& weekend;
  std::vector<bool Profile::*> otherwise;  // what this player does unlike the plain Profile
};

static const Sched kNobody;
static const Sched kLateOnly = {{21, 0}};

static const PlayStyle kStyles[7] = {
    {"attentive", kFour, kFour, {&Profile::proactive, &Profile::wakeAtNight}},
    {"busy worker", kWeekday, kFour,
     {&Profile::mealEvery, &Profile::brushEvery, &Profile::treatEvery, &Profile::wakeAtNight}},
    {"fed 3 times, brushed once", kThree, kThree,
     {&Profile::mealEvery, &Profile::brushMorning, &Profile::answerMossy}},
    {"answers calls only", kFour, kFour, {}},
    {"weekends only", kNobody, kFour, {}},
    {"meals and treats", kFour, kFour, {&Profile::mealEvery, &Profile::treatEvery}},
    {"one late look a day", kLateOnly, kLateOnly, {}}};

static void visitFriends(Life& L) {
  Pet& p = L.p;
  const bool restsInBed = p.s.sleep == Sleep::Bed;
  p.setScreenOn(true);
  p.input();
  p.wake();  // "Wake it up?" - Yes
  if (p.canVisit() == Reaction::Ok) {
    p.keepCompany(true);
    p.markShown(p.topNeed());  // the leaf shows its need icon
    L.runTo(p.s.lastSimEpoch + kAtTheLeafMin * kMin);
    p.supper();
    p.keepCompany(false);
    if (restsInBed) p.tuckIntoBed();  // tea works only with a rest
  }
  p.setScreenOn(false);
}

static void liveWeek(Life& L, const PlayStyle& style, uint32_t seed, bool suppers) {
  Profile pr;
  for (bool Profile::*habit : style.otherwise) pr.*habit = !(pr.*habit);
  L = Life();
  startLife(L, ClockState::Known, seed);
  for (uint32_t d = 0; d < 7; ++d) {
    const Sched& looks = d < 5 ? style.weekdays : style.weekend;
    liveDay(L, d, looks, pr);
    if (suppers && !looks.empty()) visitFriends(L);
  }
  L.runTo(localAt(7, 7, 0));
}

static void contract_supper() {
  static Life alone, visiting;
  for (const PlayStyle& style : kStyles) {
    uint16_t mostDew = 0;
    for (uint32_t seed = 1; seed <= kSeeds; ++seed) {
      liveWeek(alone, style, seed, false);
      liveWeek(visiting, style, seed, true);
      char who[64];
      std::snprintf(who, sizeof(who), "%s, seed %u", style.name, unsigned(seed));
      TEST_ASSERT_LESS_OR_EQUAL_UINT16_MESSAGE(alone.p.s.ledger.unanswered, visiting.p.s.ledger.unanswered, who);
      TEST_ASSERT_TRUE_MESSAGE(alone.everSick || !visiting.everSick, who);
      TEST_ASSERT_TRUE_MESSAGE(alone.everDormant || !visiting.everDormant, who);
      TEST_ASSERT_LESS_OR_EQUAL_UINT16_MESSAGE(16, visiting.mostDewADay, who);
      if (visiting.mostDewADay > mostDew) mostDew = visiting.mostDewADay;
    }
    std::printf("supper: %s: at most %u Dew a day\n", style.name, unsigned(mostDew));
  }
}

void run_contracts_supper_tests() {
  UnitySetTestFile(__FILE__);
  RUN_TEST(contract_supper);
}
