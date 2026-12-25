// Feature 7, games together: friends play one round, each on its own board. The seed of the table makes it the same.
#include <unity.h>

#include <algorithm>
#include <cstdio>
#include <initializer_list>
#include <type_traits>
#include <vector>

#include "games_suites.h"
#include "round_bot.h"
#include "round_tape.h"

namespace {

using pet::Game;
using namespace pet::games;
using tape::Frames;
using tape::Pace;
using tape::Tape;

constexpr uint8_t kSeats = 6;  // the most seats a table can have on the air
#ifdef PET_NATIVE
constexpr uint32_t kSeeds = 400;
#else
constexpr uint32_t kSeeds = 60;  // on the board
#endif

// --- one seed, one round

struct Player {
  uint8_t skill;
  uint32_t start;
  Pace pace;
};
constexpr Player kPlayers[] = {{0, 0xFFFFF000u, Pace::Uneven},
                               {60, 123456789u, Pace::Stalls},
                               {100, 0xFFFFF000u, Pace::Stalls},
                               {100, 0u, Pace::Steady}};

template <class G>
std::vector<uint32_t> botRound(Game game, uint32_t seed, const Player& who, bool slowDance) {
  RoundBot bot;
  bot.start(game, seed, who.start, who.skill, slowDance);
  Tape seen(who.start);
  Frames frames(who.start, who.pace, seed + who.skill);
  seen.look(*bot.playing<G>(), who.start);
  bool running = true;
  while (running) {
    const uint32_t now = frames.next();
    TEST_ASSERT_LESS_THAN_UINT32_MESSAGE(tape::kNeverEndsMs, now - who.start, pet::gameName(game));
    running = bot.step(now);
    seen.look(*bot.playing<G>(), now);
  }
  return seen.seen();
}

// The same round as the player's own board runs it, without a bot: MIDDLE goes down every 600 ms, come what may.
template <class G>
std::vector<uint32_t> handRound(uint32_t seed, bool slowDance) {
  G g;
  pet::Pcg32 rng = roundRng(seed);
  uint32_t now = 1000;
  if constexpr (std::is_same_v<G, DanceGame>) g.start(now, slowDance, rng);
  else if constexpr (std::is_same_v<G, LiftGame> || std::is_same_v<G, DripGame>) g.start(now);
  else g.start(now, rng);
  Tape tape(now);
  tape.look(g, now);
  for (GameOutcome out; !out.finished; tape.look(g, now)) {
    now += 40;
    TEST_ASSERT_LESS_THAN_UINT32(tape::kNeverEndsMs, now);
    if (now % 600 == 0) {
      g.onButton(pet::Button::Mid, PressKind::Down, now);
      g.onButton(pet::Button::Mid, PressKind::Short, now);
    }
    if constexpr (std::is_same_v<G, DripGame>) out = g.step(now, ContinuousInput{}, rng);
    else if constexpr (std::is_invocable_v<decltype(&G::step), G&, uint32_t>) out = g.step(now);
    else out = g.step(now, rng);
  }
  return tape.seen();
}

// Every two tapes of a seed must agree as far as the shorter one goes; `atLeast` turns must have been compared.
template <class G>
void oneSeedOneRound(Game game, size_t atLeast, bool slowDance = false) {
  std::vector<uint32_t> previous;
  uint32_t repeats = 0;
  size_t compared = 0;
  char msg[64];
  for (uint32_t seed = 1; seed <= kSeeds; ++seed) {
    std::vector<uint32_t> longest = handRound<G>(seed, slowDance);
    for (const Player& who : kPlayers) {
      std::vector<uint32_t> tape = botRound<G>(game, seed, who, slowDance);
      if (tape.size() > longest.size()) tape.swap(longest);
      snprintf(msg, sizeof(msg), "%s, seed %u, skill %u", pet::gameName(game), unsigned(seed), who.skill);
      TEST_ASSERT_TRUE_MESSAGE(std::equal(tape.begin(), tape.end(), longest.begin()), msg);
      compared = std::max(compared, tape.size());
    }
    if (longest == previous) ++repeats;
    previous.swap(longest);
  }
  TEST_ASSERT_GREATER_OR_EQUAL_UINT32_MESSAGE(atLeast, compared, pet::gameName(game));
  if (game != Game::Lift) TEST_ASSERT_LESS_THAN_UINT32_MESSAGE(2, repeats, "another seed must be another round");
}

void test_round_leaves_is_one_round_per_seed() { oneSeedOneRound<LeavesGame>(Game::Leaves, 3); }
void test_round_echo_is_one_round_per_seed() { oneSeedOneRound<EchoGame>(Game::Echo, 9); }
void test_round_lift_is_one_round_per_seed() { oneSeedOneRound<LiftGame>(Game::Lift, 20); }
void test_round_dance_is_one_round_per_seed() { oneSeedOneRound<DanceGame>(Game::Dance, 12); }
void test_round_drip_is_one_round_per_seed() { oneSeedOneRound<DripGame>(Game::Drip, 45); }
void test_round_skip_is_one_round_per_seed() { oneSeedOneRound<SkipGame>(Game::Skip, 3); }
void test_round_lamb_is_one_round_per_seed() { oneSeedOneRound<LambGame>(Game::Lamb, 5); }

// A Pebbling at the table slows the dance down for everybody, and nobody gets other notes for it.
void test_round_slow_dance_gives_everybody_the_same_notes() {
  oneSeedOneRound<DanceGame>(Game::Dance, 12, true);
  const std::vector<uint32_t> slow = handRound<DanceGame>(7u, true), fast = handRound<DanceGame>(7u, false);
  for (uint32_t i = 0; i < 12; ++i) {
    TEST_ASSERT_EQUAL_UINT32((1500u + (i + 2u) * 900u) * 10u + fast[i] % 10u, slow[i]);
    TEST_ASSERT_EQUAL_UINT32((1500u + (i + 2u) * 780u) * 10u + fast[i] % 10u, fast[i]);
  }
}

// --- seats

// The right button at each of the three picks: 27 ways a round can go.
uint32_t leavesAnswer(uint32_t seed) {
  LeavesGame g;
  pet::Pcg32 rng = roundRng(seed);
  uint32_t now = 1000, answer = 0;
  g.start(now, rng);
  while (!g.step(now += 40, rng).finished) {
    TEST_ASSERT_LESS_THAN_UINT32(tape::kNeverEndsMs, now);
    if (g.phase() != 2) continue;
    answer = answer * 3u + uint32_t(g.slotOfLeaf(g.hiddenLeaf()));
    g.onButton(pet::Button::Left, PressKind::Short, now);
  }
  return answer;
}

// The first three stones: 24 ways, since no stone comes three times in a row.
uint32_t echoAnswer(uint32_t seed) {
  EchoGame g;
  pet::Pcg32 rng = roundRng(seed);
  g.start(1000, rng);
  return g.stoneAt(0) * 9u + g.stoneAt(1) * 3u + g.stoneAt(2);
}

// Friends sit side by side: whatever a neighbour does must be no better than a guess.
void answersDifferBetweenSeats(Game game, uint32_t (*answer)(uint32_t), uint32_t ways) {
  uint32_t same = 0, pairs = 0;
  for (uint32_t seed = 1; seed <= kSeeds; ++seed) {
    uint32_t of[kSeats];
    for (uint8_t seat = 0; seat < kSeats; ++seat) {
      of[seat] = answer(seatSeed(game, seed, seat));
      for (uint8_t other = 0; other < seat; ++other) {
        ++pairs;
        if (of[seat] == of[other]) ++same;
      }
    }
  }
  TEST_ASSERT_LESS_THAN_UINT32(pairs * 3u / 2u / ways, same);  // chance alone gives pairs / ways
}

void test_round_every_seat_has_its_own_answers_in_leaves() {
  answersDifferBetweenSeats(Game::Leaves, leavesAnswer, 27);
}
void test_round_every_seat_has_its_own_answers_in_echo() {
  answersDifferBetweenSeats(Game::Echo, echoAnswer, 24);
}

void test_round_the_other_five_games_are_the_same_for_every_seat() {
  for (Game game : {Game::Lift, Game::Dance, Game::Drip, Game::Skip, Game::Lamb}) {
    for (uint8_t seat = 0; seat < kSeats; ++seat) TEST_ASSERT_EQUAL_UINT32(77u, seatSeed(game, 77u, seat));
  }
}

}  // namespace

void run_round_tests() {
  UnitySetTestFile(__FILE__);
  RUN_TEST(test_round_leaves_is_one_round_per_seed);
  RUN_TEST(test_round_echo_is_one_round_per_seed);
  RUN_TEST(test_round_lift_is_one_round_per_seed);
  RUN_TEST(test_round_dance_is_one_round_per_seed);
  RUN_TEST(test_round_drip_is_one_round_per_seed);
  RUN_TEST(test_round_skip_is_one_round_per_seed);
  RUN_TEST(test_round_lamb_is_one_round_per_seed);
  RUN_TEST(test_round_slow_dance_gives_everybody_the_same_notes);
  RUN_TEST(test_round_every_seat_has_its_own_answers_in_leaves);
  RUN_TEST(test_round_every_seat_has_its_own_answers_in_echo);
  RUN_TEST(test_round_the_other_five_games_are_the_same_for_every_seat);
}
