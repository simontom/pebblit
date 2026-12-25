// Feature 7: a friend without a player takes its games from a round and plays them to the end.
#include <unity.h>

#include <cstdio>

#include "../test_party/friend_table.h"
#include "../test_party/round_bench.h"
#include "games_suites.h"
#include "pet_games.h"
#include "round_player.h"

namespace {

using namespace pet;
using games::RoundBot;
using games::RoundPlayer;

constexpr uint8_t kSkill = 60;

// One board that plays by itself.
struct PlayerBench : bench::RoundBench {
  explicit PlayerBench(uint32_t at = 5000) { now = origin = at; }
  void step() override {
    party.step(now);
    round.step(now);
    player.step(now, round, party.mySeat(), kSkill);
  }
  // I sit on seat 1 at the table of FERN, and it plays this game with me.
  void begin(Game game) {
    if (!guest) sit({bench::kFern, bench::kMe, bench::kPip}, 7);
    leaf.game = game;
    leaf.slowDance = true;
    accept(3);
    go(kCountdownMs - 100);
    TEST_ASSERT_FALSE(player.playing());
    tell(PartyPhase::Playing, kRoundMs + 100);
  }

  RoundPlayer player;
};

// The same game as RoundBot plays with the seed of my seat, from the common start on, one move every 40 ms.
void test_it_plays_the_game_of_the_round() {
  for (uint32_t at : {5000u, 0xFFFFE000u}) {
    for (int k = 0; k < kGameCount; ++k) {
      PlayerBench b(at);
      b.begin(Game(k));
      const uint32_t start = b.leafEnd - kRoundMs;
      while (!b.player.playing()) {
        TEST_ASSERT_TRUE_MESSAGE(!timeReached(b.now, start + 200), gameName(Game(k)));
        b.go(10);
      }
      TEST_ASSERT_TRUE_MESSAGE(timeReached(b.now, start), "plays before the start");
      RoundBot bot;
      bot.start(Game(k), games::seatSeed(Game(k), b.leaf.seed, 1), start, kSkill, true);
      uint32_t frame = start;
      bool runs = true;
      for (; runs; b.go(10)) {
        if (elapsed(b.now, frame) >= 40) {
          frame = b.now;
          runs = bot.step(b.now);
        }
        TEST_ASSERT_TRUE_MESSAGE(b.player.playing() == runs, gameName(Game(k)));
        TEST_ASSERT_EQUAL_UINT8_MESSAGE(bot.score(), b.mine().score, gameName(Game(k)));
        TEST_ASSERT_TRUE(b.mine().roundState() == (runs ? RoundState::Playing : RoundState::Done));
        b.leafEnd = b.now + 5000;  // FERN waits for me
      }
    }
  }
}

// It is told to go home, or its board has another round.
void test_it_stops_when_the_round_is_not_its_own_any_more() {
  PlayerBench b;
  b.begin(Game::Lift);
  b.go(2000);
  TEST_ASSERT_TRUE(b.player.playing());
  const uint8_t score = b.mine().score;
  b.round.report(score, RoundState::Left, false);
  b.go(5000);
  TEST_ASSERT_FALSE(b.player.playing());
  TEST_ASSERT_TRUE(b.mine().roundState() == RoundState::Left);
  TEST_ASSERT_EQUAL_UINT8(score, b.mine().score);
  b.tell(PartyPhase::Results, kResultsMs);
  b.tell(PartyPhase::Gather, 0);
  b.go(100);
  b.begin(Game::Drip);  // and the next one is a new game
  b.go(1000);
  TEST_ASSERT_TRUE(b.player.playing());
  TEST_ASSERT_TRUE(b.mine().roundState() == RoundState::Playing);
}

// Whoever only watches does not play, and a round costs no more than a few frames.
void test_a_watcher_does_not_play() {
  PlayerBench b;
  b.sit({bench::kFern, bench::kMe, bench::kPip}, 7);
  ++b.leaf.round;
  b.tell(PartyPhase::Offer, kOfferMs);
  TEST_ASSERT_TRUE(b.round.answer(false));
  b.leaf.players = 5;
  b.tell(PartyPhase::Playing, kRoundMs);
  b.go(2000);
  TEST_ASSERT_FALSE(b.player.playing());
  TEST_ASSERT_TRUE(b.mine().roundState() == RoundState::Watch);
}

// Friends of every skill play every game together. Nobody has to wait for the end of the 90 s.
void test_friends_finish_a_round_among_themselves() {
  char line[120] = "";
  int used = 0;
  for (int k = 0; k < kGameCount; ++k) {
    uint32_t longest = 0;
    for (uint32_t run = 1; run <= 4; ++run) {
      const uint8_t friends = uint8_t(2 + run % 3);
      bench::FriendTable t(friends, 10 * run + uint32_t(k), run > 2 ? 30 : 0);
      RoundPlayer players[4];
      const auto play = [&] {
        for (uint8_t i = 0; i < friends; ++i) {
          players[i].step(t.now, t.round(i), t.at(i).party().mySeat(), uint8_t(10 + 30 * i));
        }
      };
      const auto in = [&t](PartyPhase phase) { return [&t, phase] { return t.phase() == phase; }; };
      TEST_ASSERT_TRUE(t.round(uint8_t(run % friends)).propose(t.now, Game(k)));
      t.until(20000, in(PartyPhase::Countdown), play);
      t.until(kCountdownMs + 100, in(PartyPhase::Playing), play);
      const uint32_t took = t.until(kRoundMs, in(PartyPhase::Results), play);
      longest = took > longest ? took : longest;
      TEST_ASSERT_LESS_THAN_UINT32_MESSAGE(70000, took, gameName(Game(k)));
      uint16_t sum = 0;
      for (uint8_t i = 0; i < friends; ++i) {
        const RoundSeat mine = t.round(i).of(t.at(i).party().mySeat());
        TEST_ASSERT_TRUE_MESSAGE(mine.plays && mine.state == RoundState::Done, gameName(Game(k)));
        sum = uint16_t(sum + mine.score);
      }
      TEST_ASSERT_EQUAL_UINT16_MESSAGE(sum, t.round(0).total(), gameName(Game(k)));
    }
    used += std::snprintf(line + used, sizeof(line) - size_t(used), " %.1f", double(longest) / 1000);
  }
  printf("friends: the longest round of each game in s:%s\n", line);
}

}  // namespace

void run_round_player_tests() {
  UnitySetTestFile(__FILE__);
  RUN_TEST(test_it_plays_the_game_of_the_round);
  RUN_TEST(test_it_stops_when_the_round_is_not_its_own_any_more);
  RUN_TEST(test_a_watcher_does_not_play);
  RUN_TEST(test_friends_finish_a_round_among_themselves);
}
