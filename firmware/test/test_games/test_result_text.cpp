// The words after a game played alone, as they were before other endings of a game were added.
#include <unity.h>

#include <initializer_list>

#include "games_suites.h"
#include "result_text.h"

namespace {

using namespace pet;
using namespace pet::games;

struct Said {
  Game game;
  uint16_t score;
  bool won, newBest;
  const char* text;
};

void test_every_game_says_how_it_went() {
  const Said all[] = {
      {Game::Leaves, 0, true, false, "what a game!"},
      {Game::Leaves, 3, false, true, "good try!"},
      {Game::Echo, 0, false, false, "echoed 0 glows"},
      {Game::Echo, 1, false, true, "echoed 1 glow"},
      {Game::Echo, 5, true, true, "echoed 5 glows!"},
      {Game::Lift, 0, false, true, "0 lifts - nice try!"},  // nothing lifted is no best
      {Game::Lift, 1, false, true, "1 lift! new best!"},
      {Game::Lift, 1, false, false, "1 lift - nice try!"},
      {Game::Lift, 8, true, false, "8 lifts - so strong!"},
      {Game::Lift, 9, true, true, "9 lifts! new best!"},
      {Game::Dance, 3, false, true, "danced 3/12 steps"},
      {Game::Dance, 12, true, false, "danced 12/12 steps!"},
      {Game::Drip, 0, false, true, "caught 0 - nice try!"},
      {Game::Drip, 4, false, false, "caught 4 - nice try!"},
      {Game::Drip, 10, true, false, "caught 10 drips!"},
      {Game::Drip, 11, true, true, "caught 11! new best!"},
      {Game::Skip, 0, false, true, "skipped 0 - nice try!"},
      {Game::Skip, 2, false, false, "skipped 2 - nice try!"},
      {Game::Skip, 12, true, false, "skipped 12 times!"},
      {Game::Skip, 13, true, true, "skipped 13! new best!"},
      {Game::Lamb, 0, false, true, "0 across - nice try!"},
      {Game::Lamb, 1, false, false, "1 across - nice try!"},
      {Game::Lamb, 8, true, false, "8 times across!"},
      {Game::Lamb, 9, true, true, "9 across! new best!"},
  };
  for (const Said& s : all) {
    GameOutcome out;
    out.game = s.game;
    out.finished = true;
    out.won = s.won;
    out.score = s.score;
    char text[kResultTextLen];
    soloResultText(out, s.newBest, text, sizeof(text));
    TEST_ASSERT_EQUAL_STRING(s.text, text);
  }
}

void test_longer_words_stay_longer() {
  TEST_ASSERT_EQUAL_UINT32(1800, soloResultMs(Game::Leaves));
  TEST_ASSERT_EQUAL_UINT32(2500, soloResultMs(Game::Echo));
  TEST_ASSERT_EQUAL_UINT32(2500, soloResultMs(Game::Dance));
  for (Game game : {Game::Lift, Game::Drip, Game::Skip, Game::Lamb}) TEST_ASSERT_EQUAL_UINT32(3000, soloResultMs(game));
}

void test_a_game_is_found_by_its_short_name() {
  Game game = Game::Leaves;
  TEST_ASSERT_TRUE(gameByKey("lamb", game));
  TEST_ASSERT_TRUE(game == Game::Lamb);
  TEST_ASSERT_TRUE(gameByKey("leaves", game));
  TEST_ASSERT_TRUE(game == Game::Leaves);
  TEST_ASSERT_TRUE(gameByKey("dance", game));
  for (const char* other : {"", "lam", "lambs", "Lamb", "home"}) TEST_ASSERT_FALSE(gameByKey(other, game));
  TEST_ASSERT_TRUE(game == Game::Dance);  // untouched
}

}  // namespace

void run_result_text_tests() {
  RUN_TEST(test_every_game_says_how_it_went);
  RUN_TEST(test_longer_words_stay_longer);
  RUN_TEST(test_a_game_is_found_by_its_short_name);
}
