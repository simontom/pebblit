// Feature 7: the friends that come by themselves take part in the games. Who plays them is not their business.
#include "friend_table.h"
#include "party_suites.h"

namespace {

using namespace bench;

// All of them start the game, and none has finished.
void allStart(FriendTable& t, uint8_t friends) {
  for (uint8_t i = 0; i < friends; ++i) {
    Game game = Game::Leaves;
    uint32_t seed = 0, start = 0;
    bool slowDance = false;
    t.until(6000, [&, i] { return t.round(i).takeStart(game, seed, start, slowDance); });
    TEST_ASSERT_TRUE(game == Game::Lamb);
  }
}

void test_a_friend_answers_after_a_moment() {
  uint32_t first = 0;
  bool differs = false;
  for (uint32_t run = 1; run <= 8; ++run) {
    FriendTable t(3, run, run > 4 ? 30 : 0);
    TEST_ASSERT_TRUE(t.round(uint8_t(run % 3)).propose(t.now, Game::Lamb));
    t.untilPhase(PartyPhase::Offer, 3000);
    const uint32_t took = t.untilPhase(PartyPhase::Countdown, 6000);
    TEST_ASSERT_TRUE(took >= kThinkMinMs && took <= kThinkMaxMs + 1500);  // until both have said it, on a bad link
    TEST_ASSERT_EQUAL_HEX8(7, t.at(0).party().table().players);
    if (run == 1) first = took;
    else if (took != first) differs = true;
  }
  TEST_ASSERT_TRUE(differs);
}

void test_a_friend_that_only_watches() {
  FriendTable t(3, 4);
  t.at(1).setPlaysAlong(false);
  TEST_ASSERT_TRUE(t.round(2).propose(t.now, Game::Drip));
  t.untilPhase(PartyPhase::Offer, 1000);
  t.untilPhase(PartyPhase::Countdown, 4000);
  TEST_ASSERT_EQUAL_HEX8(1u | 1u << t.at(2).party().mySeat(), t.at(0).party().table().players);
  TEST_ASSERT_TRUE(t.round(1).of(t.at(1).party().mySeat()).state == RoundState::Watch);
  t.at(1).setPlaysAlong(true);  // and nobody asks it again about this one
  t.until(2000, [&t] { return t.at(1).party().table().phase == PartyPhase::Countdown; });
  TEST_ASSERT_TRUE(t.round(1).of(t.at(1).party().mySeat()).state == RoundState::Watch);

  FriendTable none(3, 4);
  none.at(1).setPlaysAlong(false);
  none.at(2).setPlaysAlong(false);
  TEST_ASSERT_TRUE(none.round(0).propose(none.now, Game::Drip));
  none.untilPhase(PartyPhase::Offer, 1000);
  none.untilPhase(PartyPhase::Gather, 4000);
}

// The others gave up on it after 90 s: it still plays, and sets no table meanwhile.
void test_a_friend_at_its_game_starts_no_supper() {
  FriendTable t(2, 6);
  TEST_ASSERT_TRUE(t.round(1).propose(t.now, Game::Lamb));
  t.untilPhase(PartyPhase::Offer, 1000);
  allStart(t, 2);
  t.round(1).report(3, RoundState::Done, false);
  t.untilPhase(PartyPhase::Results, kRoundMs + 5000);
  t.untilPhase(PartyPhase::Gather, kResultsMs + 1000);
  for (const uint32_t since = t.now; t.now - since < 3 * kFriendSupperMs;) t.tick();
  TEST_ASSERT_TRUE(t.phase() == PartyPhase::Gather);
  t.round(0).report(9, RoundState::Done, false);
  t.untilPhase(PartyPhase::Supper, kFriendSupperMs + 2 * kThinkMaxMs);
}

}  // namespace

void run_friend_round_tests() {
  UnitySetTestFile(__FILE__);
  RUN_TEST(test_a_friend_answers_after_a_moment);
  RUN_TEST(test_a_friend_that_only_watches);
  RUN_TEST(test_a_friend_at_its_game_starts_no_supper);
}
