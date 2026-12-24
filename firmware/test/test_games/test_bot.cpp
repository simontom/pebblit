// Feature 7: the bot that plays for a virtual friend.
#include <unity.h>

#include <cstdio>
#include <cstdlib>
#include <initializer_list>
#include <new>

#include "games_suites.h"
#include "round_bot.h"
#include "round_tape.h"

#ifdef PET_NATIVE
static uint32_t g_allocations = 0;
void* operator new(std::size_t size) {
  ++g_allocations;
  if (void* p = std::malloc(size ? size : 1)) return p;
  throw std::bad_alloc();
}
void operator delete(void* p) noexcept { std::free(p); }
void operator delete(void* p, std::size_t) noexcept { std::free(p); }
#endif

namespace {

using pet::Game;
using namespace pet::games;
using tape::Frames;
using tape::Pace;

#ifdef PET_NATIVE
constexpr uint32_t kSeeds = 200;
constexpr uint8_t kSkillStep = 25;
#else
constexpr uint32_t kSeeds = 12;  // on the board
constexpr uint8_t kSkillStep = 50;
#endif
constexpr uint32_t kCapMs = 90000;  // the table waits no longer for a player

// Plays a whole round; returns how long it took, or kCapMs when it did not end in time.
uint32_t play(RoundBot& bot, Game game, uint32_t seed, uint8_t skill, uint32_t start, Pace pace) {
  Frames frames(start, pace, seed + skill);
  bot.start(game, seed, start, skill, false);
  uint32_t now = start;
  while (now - start < kCapMs) {
    now = frames.next();
    if (!bot.step(now)) return now - start;
  }
  return kCapMs;
}

void test_bot_finishes_every_game_in_time() {
  RoundBot bot;
  for (uint8_t game = 0; game < pet::kGameCount; ++game) {
    for (uint32_t seed = 1; seed <= kSeeds; ++seed) {
      for (uint8_t skill : {0, 50, 100}) {
        const uint32_t took = play(bot, Game(game), seed, skill, 0xFFFFF000u, Pace(seed % 3));
        TEST_ASSERT_LESS_THAN_UINT32_MESSAGE(kCapMs, took, pet::gameName(Game(game)));
        TEST_ASSERT_FALSE(bot.step(took));  // over stays over
      }
    }
  }
}

// Better friends help more: the sum over many rounds grows with every step of skill, and full skill brings `best` a
// round or more, which a bot that only presses along cannot reach. No round goes over the cap.
void skillPays(Game game, uint32_t best) {
  RoundBot bot;
  uint32_t before = 0;
  char line[64] = "";
  size_t used = 0;
  for (uint8_t skill = 0; skill <= 100; skill = uint8_t(skill + kSkillStep)) {
    uint32_t sum = 0;
    for (uint32_t seed = 1; seed <= kSeeds; ++seed) {
      play(bot, game, seed, skill, seed * 1000u, Pace::Uneven);
      TEST_ASSERT_LESS_OR_EQUAL_UINT8(pet::scoreCap(game), bot.score());
      sum += bot.score();
    }
    used += size_t(snprintf(line + used, sizeof(line) - used, " %.1f", double(sum) / kSeeds));
    if (skill > 0) TEST_ASSERT_GREATER_THAN_UINT32_MESSAGE(before, sum, pet::gameName(game));
    before = sum;
  }
  printf("bot: %s, average by skill:%s\n", pet::gameName(game), line);
  TEST_ASSERT_GREATER_THAN_UINT32(pet::winLine(game), best);
  TEST_ASSERT_GREATER_OR_EQUAL_UINT32_MESSAGE(best * kSeeds, before, pet::gameName(game));
}

void test_bot_skill_pays_in_leaves() { skillPays(Game::Leaves, 3); }
void test_bot_skill_pays_in_echo() { skillPays(Game::Echo, 9); }
void test_bot_skill_pays_in_lift() { skillPays(Game::Lift, 25); }
void test_bot_skill_pays_in_skip() { skillPays(Game::Skip, 14); }
void test_bot_skill_pays_in_dance() { skillPays(Game::Dance, 12); }
void test_bot_skill_pays_in_drip() { skillPays(Game::Drip, 30); }
void test_bot_skill_pays_in_lamb() { skillPays(Game::Lamb, 7); }

// A quarter of what falls is grit, one for three drops. A good friend knows it from a drop.
void test_bot_leaves_the_grit_alone() {
  RoundBot bot;
  uint32_t drops = 0, grit = 0;
  for (uint32_t seed = 1; seed <= kSeeds; ++seed) {
    play(bot, Game::Drip, seed, 100, 0u, Pace::Uneven);
    drops += bot.score();
    grit += uint32_t(bot.playing<DripGame>()->gritHits());
  }
  printf("bot: Drip Catch, %.1f grit a round at full skill\n", double(grit) / kSeeds);
  TEST_ASSERT_LESS_THAN_UINT32(drops / 4u, grit);
}

// In these four games a round has a best possible score, and that is the cap: not one point less.
void test_bot_perfect_rounds_reach_the_cap() {
  RoundBot bot;
  for (Game game : {Game::Leaves, Game::Echo, Game::Dance, Game::Skip}) {
    for (uint32_t seed = 1; seed <= kSeeds; ++seed) {
      play(bot, game, seed, 100, 1000u, Pace::Steady);
      TEST_ASSERT_EQUAL_UINT8_MESSAGE(pet::scoreCap(game), bot.score(), pet::gameName(game));
    }
  }
}

void test_bot_skill_over_100_is_100() {
  RoundBot best, more;
  for (uint32_t seed = 0; seed < 10u * pet::kGameCount; ++seed) {
    const Game game = Game(seed % pet::kGameCount);
    const uint32_t took = play(best, game, seed, 100, 0u, Pace::Steady);
    TEST_ASSERT_EQUAL_UINT32_MESSAGE(took, play(more, game, seed, 255, 0u, Pace::Steady), pet::gameName(game));
    TEST_ASSERT_EQUAL_UINT8_MESSAGE(best.score(), more.score(), pet::gameName(game));
  }
}

// Three virtual friends play at once on one board: each must play as if it were alone, and none may use the heap.
void test_bot_friends_do_not_disturb_each_other() {
  static_assert(sizeof(RoundBot) <= 200, "three of them live on the board");
  for (uint8_t game = 0; game < pet::kGameCount; ++game) {
    uint8_t alone[3];
    RoundBot bots[3];
    for (uint8_t i = 0; i < 3; ++i) {
      bots[i].start(Game(game), 11u, 500u, uint8_t(30 * i + 20), false);
      for (uint32_t now = 500u; bots[i].step(now); now += 33u) {
        TEST_ASSERT_LESS_THAN_UINT32_MESSAGE(tape::kNeverEndsMs, now, pet::gameName(Game(game)));
      }
      alone[i] = bots[i].score();
    }
#ifdef PET_NATIVE
    const uint32_t before = g_allocations;
#endif
    for (uint8_t i = 0; i < 3; ++i) bots[i].start(Game(game), 11u, 500u, uint8_t(30 * i + 20), false);
    uint32_t now = 500u;
    for (bool running = true; running; now += 33u) {
      running = false;
      for (RoundBot& bot : bots) running = bot.step(now) || running;
    }
#ifdef PET_NATIVE
    TEST_ASSERT_EQUAL_UINT32(before, g_allocations);
#endif
    for (uint8_t i = 0; i < 3; ++i) {
      TEST_ASSERT_EQUAL_UINT8_MESSAGE(alone[i], bots[i].score(), pet::gameName(Game(game)));
    }
  }
}

// The start time is common to all boards, and a board comes to its first frame later than that.
void test_bot_first_throw_survives_a_late_first_frame() {
  RoundBot bot;
  bot.start(Game::Skip, 5u, 1000u, 100, false);
  for (uint32_t now = 1300u; bot.step(now); now += 20u) {
    if (bot.playing<SkipGame>()->phase() == 1) break;
    TEST_ASSERT_LESS_THAN_UINT32(tape::kNeverEndsMs, now);
  }
  TEST_ASSERT_EQUAL_UINT8(5, bot.score());
}

void test_bot_refuses_a_number_that_is_no_game() {
  RoundBot bot;
  TEST_ASSERT_FALSE(bot.step(1000u));  // never started
  play(bot, Game::Dance, 3u, 100, 0u, Pace::Steady);
  TEST_ASSERT_EQUAL_UINT8(12, bot.score());
  bot.start(Game(pet::kGameCount), 3u, 1000u, 100, false);
  TEST_ASSERT_FALSE(bot.step(1040u));
  TEST_ASSERT_EQUAL_UINT8(0, bot.score());
}

}  // namespace

void run_bot_tests() {
  UnitySetTestFile(__FILE__);
  RUN_TEST(test_bot_finishes_every_game_in_time);
  RUN_TEST(test_bot_skill_pays_in_leaves);
  RUN_TEST(test_bot_skill_pays_in_echo);
  RUN_TEST(test_bot_skill_pays_in_lift);
  RUN_TEST(test_bot_skill_pays_in_skip);
  RUN_TEST(test_bot_skill_pays_in_dance);
  RUN_TEST(test_bot_skill_pays_in_drip);
  RUN_TEST(test_bot_skill_pays_in_lamb);
  RUN_TEST(test_bot_leaves_the_grit_alone);
  RUN_TEST(test_bot_perfect_rounds_reach_the_cap);
  RUN_TEST(test_bot_skill_over_100_is_100);
  RUN_TEST(test_bot_friends_do_not_disturb_each_other);
  RUN_TEST(test_bot_first_throw_survives_a_late_first_frame);
  RUN_TEST(test_bot_refuses_a_number_that_is_no_game);
}
