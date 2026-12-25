// Feature 7: the virtual friends of `party sim` really play the games that the leaf plays.
#include "../test_party/crowd_board.h"
#include "crowd_player.h"
#include "games_suites.h"
#include "pet_games.h"

namespace {

using namespace pet;
using crowd::Board;

// At my leaf with that many friends. I play nothing: my own points are reported for me.
struct Evening {
  explicit Evening(uint8_t friends) : b(crowd::fresh(friends)) {
    b.crowd.setGamesRev(games::kGamesRev);
    b.player.setGamesRev(games::kGamesRev);
    b.player.leave(b.now);
    run(300);
    b.visit();
    b.player.setLeaf(b.now);
    until(20000, [this, friends] { return b.player.hereCount() == friends + 1; });
  }
  void tick() {
    b.tick();
    hands.step(b.now, b.crowd);
  }
  void run(uint32_t ms) {
    for (const uint32_t since = b.now; b.now - since < ms;) tick();
  }
  template <class Done>
  void until(uint32_t limitMs, Done done) {
    for (const uint32_t since = b.now; !done(); tick()) TEST_ASSERT_TRUE_MESSAGE(b.now - since < limitMs, "never");
  }
  void play(Game game) {
    until(20000, [this] { return b.round.mayPropose(); });
    TEST_ASSERT_TRUE(b.round.propose(b.now, game));
    until(20000, [this] { return b.player.table().phase == PartyPhase::Playing; });
    b.round.report(0, RoundState::Done, false);
    until(kRoundMs + 1000, [this] { return b.player.table().phase == PartyPhase::Results; });
  }
  RoundSeat of(uint8_t n) { return b.round.of(b.crowd.who(n)->party().mySeat()); }

  Board& b;
  games::CrowdPlayer hands;
};

void test_three_friends_play_every_game_to_its_end() {
  Evening e(3);
  for (int k = 0; k < kGameCount; ++k) {
    e.play(Game(k));
    unsigned points = 0;
    for (uint8_t n : {1, 2, 3}) {
      TEST_ASSERT_TRUE_MESSAGE(e.of(n).plays && e.of(n).state == RoundState::Done, gameName(Game(k)));
      points += e.of(n).score;
    }
    TEST_ASSERT_TRUE_MESSAGE(points > 0, gameName(Game(k)));
  }
}

void test_more_skill_brings_more_points() {
  Evening e(2);
  e.b.crowd.who(1)->setSkill(100);
  e.b.crowd.who(2)->setSkill(0);
  unsigned good = 0, bad = 0;
  for (int i = 0; i < 4; ++i) {
    e.play(Game::Lift);
    good += e.of(1).score;
    bad += e.of(2).score;
  }
  TEST_ASSERT_GREATER_THAN_UINT(bad, good);
}

// Its hands are new with every visit: no game of the last one goes on.
void test_a_visit_that_ends_in_a_game() {
  Evening e(1);
  TEST_ASSERT_TRUE(e.b.round.propose(e.b.now, Game::Dance));
  e.until(20000, [&e] { return e.b.crowd.who(1)->round().playing(); });
  e.run(2000);
  e.b.player.leave(e.b.now);
  e.run(300);
  e.b.visit();
  e.b.player.setLeaf(e.b.now);
  e.until(20000, [&e] { return e.b.player.hereCount() == 2; });
  e.run(1000);
  TEST_ASSERT_FALSE(e.b.crowd.who(1)->round().playing());
  e.play(Game::Lift);
  TEST_ASSERT_TRUE(e.of(1).state == RoundState::Done);
}

}  // namespace

void run_crowd_player_tests() {
  UnitySetTestFile(__FILE__);
  RUN_TEST(test_three_friends_play_every_game_to_its_end);
  RUN_TEST(test_more_skill_brings_more_points);
  RUN_TEST(test_a_visit_that_ends_in_a_game);
}
