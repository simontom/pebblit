// Feature 7: a round from its countdown on. When my game starts, and what all of us have together.
#include <unity.h>

#include "party_suites.h"
#include "round_bench.h"

namespace {

using namespace bench;

void expectSeat(const RoundBench& b, uint8_t seat, bool plays, RoundState state, uint8_t score) {
  const RoundSeat s = b.round.of(seat);
  TEST_ASSERT_TRUE(s.plays == plays);
  TEST_ASSERT_EQUAL_INT(int(state), int(s.state));
  TEST_ASSERT_EQUAL_UINT8(score, s.score);
}

// --- the start

void test_my_game_starts_at_the_time_of_all() {
  RoundBench b;
  b.sit({kFern, kMe, kPip}, 7);
  b.accept(7);
  const uint32_t at = b.leafEnd;
  b.go(kCountdownMs - 10);
  TEST_ASSERT_EQUAL_UINT32(0, b.starts);  // a game that begins before its time can end at once
  b.go(10);
  TEST_ASSERT_EQUAL_UINT32(1, b.starts);
  TEST_ASSERT_TRUE(b.start.game == Game::Skip);
  TEST_ASSERT_EQUAL_UINT32(kSeed + 1, b.start.seed);
  TEST_ASSERT_EQUAL_UINT32(at, b.start.at);
  b.expectMine(RoundState::Playing);
  TEST_ASSERT_FALSE(b.round.busy(1));
  b.tell(PartyPhase::Playing, kRoundMs);
  b.go(20000);
  TEST_ASSERT_EQUAL_UINT32(1, b.starts);  // once
}

void test_the_host_starts_with_the_others() {
  RoundBench b;
  b.countdown({kFern}, Game::Leaves);
  uint32_t at = 0, end = 0;
  TEST_ASSERT_TRUE(b.party.deadline(at));
  b.go(kCountdownMs);
  b.expectPhase(PartyPhase::Playing);
  TEST_ASSERT_EQUAL_UINT32(1, b.starts);
  TEST_ASSERT_TRUE(b.start.game == Game::Leaves);
  TEST_ASSERT_EQUAL_UINT32(b.party.table().seed, b.start.seed);
  TEST_ASSERT_EQUAL_UINT32(at, b.start.at);
  TEST_ASSERT_TRUE(b.party.deadline(end));
  TEST_ASSERT_EQUAL_UINT32(at + kRoundMs, end);
}

// The countdown did not reach me, or my loop stood still. The time that is left tells me when the others began.
void test_a_late_start_has_its_own_time() {
  const struct {
    uint32_t late;
    bool starts, ownTime;
  } kCases[] = {{200, true, false}, {300, true, true}, {4000, true, true}, {4900, true, true}, {5100, false, false}};
  for (const auto& c : kCases) {
    for (bool stalled : {false, true}) {
      RoundBench b;
      b.sit({kFern, kMe, kPip}, 7);
      b.leaf.players = 7;
      b.tell(PartyPhase::Offer, kOfferMs);
      TEST_ASSERT_TRUE(b.round.answer(true));
      if (stalled) {
        b.tell(PartyPhase::Countdown, kCountdownMs);
        b.now += kCountdownMs + c.late;
      }
      b.tell(PartyPhase::Playing, kRoundMs - c.late);
      TEST_ASSERT_EQUAL_UINT32(c.starts ? 1 : 0, b.starts);
      if (!c.starts) {
        b.expectMine(RoundState::Watch);
        continue;
      }
      TEST_ASSERT_UINT32_WITHIN(10, c.ownTime ? b.now : b.now - c.late, b.start.at);
    }
  }
}

void test_who_said_watch_does_not_start() {
  RoundBench b;
  b.sit({kFern, kMe, kPip}, 7);
  ++b.leaf.round;
  b.tell(PartyPhase::Offer, kOfferMs);
  TEST_ASSERT_TRUE(b.round.answer(false));
  b.leaf.players = 7;  // though the host says so
  b.tell(PartyPhase::Countdown, 1000);
  b.go(3000);
  b.tell(PartyPhase::Playing, kRoundMs);
  b.go(3000);
  TEST_ASSERT_EQUAL_UINT32(0, b.starts);
  b.expectMine(RoundState::Watch);
}

// My yes came too late: I am none of the players.
void test_a_late_yes_only_watches() {
  RoundBench b;
  b.sit({kFern, kMe, kPip}, 7);
  b.accept(5);
  b.go(kCountdownMs + 100);
  TEST_ASSERT_EQUAL_UINT32(0, b.starts);
  b.expectMine(RoundState::Watch);
}

// I said yes to a game. If the table then speaks of another one, that yes does not count for it.
void test_a_yes_is_for_one_game_and_one_seed() {
  for (int other = 0; other < 3; ++other) {
    RoundBench b;
    b.sit({kFern, kMe, kPip}, 7);
    b.accept(7);
    if (other == 0) b.leaf.game = Game::Lamb;
    if (other == 1) ++b.leaf.seed;
    if (other == 2) ++b.leaf.round;
    b.tell(PartyPhase::Countdown, 1000);
    b.go(3000);
    TEST_ASSERT_EQUAL_UINT32(0, b.starts);
    TEST_ASSERT_TRUE(b.mine().roundState() != RoundState::Ready);
  }
}

// I heard nothing from the countdown to the results.
void test_the_results_start_no_game() {
  RoundBench b;
  b.sit({kFern, kMe, kPip}, 7);
  b.accept(7);
  b.tell(PartyPhase::Results, 1000);
  b.expectMine(RoundState::Watch);
  b.go(1500);
  TEST_ASSERT_EQUAL_UINT32(0, b.starts);
}

// The host let me go for a moment. I have my seat again before the start, and my yes still counts.
void test_a_seat_that_comes_back_in_the_countdown() {
  RoundBench b;
  b.sit({kFern, kMe, kPip}, 7);
  b.accept(7);
  const SeatRecord mine = b.leaf.seats[1];
  b.leaf.seats[1] = {};
  b.leaf.players = 5;
  b.go(500);
  TEST_ASSERT_EQUAL_UINT8(kNoSeat, b.party.mySeat());
  b.expectMine(RoundState::Ready);
  b.leaf.seats[1] = mine;
  b.leaf.players = 7;
  b.go(kCountdownMs - 500);
  TEST_ASSERT_EQUAL_UINT32(1, b.starts);
}

// The same round again, though I have played it: a host that does not know.
void test_no_round_starts_twice() {
  RoundBench b;
  b.sit({kFern, kMe, kPip}, 7);
  b.accept(7);
  b.go(kCountdownMs);
  TEST_ASSERT_EQUAL_UINT32(1, b.starts);
  b.round.report(4, RoundState::Done, false);
  b.tell(PartyPhase::Gather, 0);
  b.expectMine(RoundState::None);
  b.tell(PartyPhase::Offer, kOfferMs);
  TEST_ASSERT_FALSE(b.round.asked());
  TEST_ASSERT_FALSE(b.round.answer(true));
  b.tell(PartyPhase::Countdown, 1000);
  b.go(2000);
  TEST_ASSERT_EQUAL_UINT32(1, b.starts);
}

// --- while they play

void test_the_scores_are_added_up() {
  RoundBench b;
  b.play({kFern, kPip, kOlga}, Game::Skip);
  TEST_ASSERT_EQUAL_UINT16(4 * winLine(Game::Skip), b.round.goal());
  TEST_ASSERT_EQUAL_UINT16(0, b.round.total());
  b.round.report(3, RoundState::Playing, false);
  b.says(kFern, RoundState::Playing, 5);
  b.says(kPip, RoundState::Done, 200);  // nobody has more than 15
  b.lives[kPip].setBest(true);
  b.speak(kPip);
  b.go(100);
  TEST_ASSERT_EQUAL_UINT16(3 + 5 + 15, b.round.total());
  expectSeat(b, 0, true, RoundState::Playing, 3);
  expectSeat(b, 2, true, RoundState::Done, 15);
  TEST_ASSERT_TRUE(b.round.of(2).best);
  TEST_ASSERT_EQUAL_UINT8(3, b.table.seats[0].live.score);  // the others hear of it
  b.says(kOlga, RoundState::Left, 4);  // it keeps its points, and nobody has to play for it
  TEST_ASSERT_EQUAL_UINT16(3 * winLine(Game::Skip), b.round.goal());
  TEST_ASSERT_EQUAL_UINT16(3 + 5 + 15 + 4, b.round.total());
}

void test_whoever_is_gone_leaves_its_points_and_takes_its_share() {
  RoundBench b;
  b.play({kFern, kPip}, Game::Lift);
  b.says(kFern, RoundState::Playing, 9);
  b.says(kPip, RoundState::Playing, 10);
  b.goesHome(kFern);
  b.go(10);
  TEST_ASSERT_TRUE(b.at(1).state == SeatState::Held);
  TEST_ASSERT_EQUAL_UINT16(2 * winLine(Game::Lift), b.round.goal());
  TEST_ASSERT_EQUAL_UINT16(19, b.round.total());

  b.here[kPip] = false;  // the mist
  b.go(5000);
  TEST_ASSERT_EQUAL_UINT16(2 * winLine(Game::Lift), b.round.goal());
  b.go(4000);
  TEST_ASSERT_TRUE(b.at(2).state == SeatState::Held);
  TEST_ASSERT_EQUAL_UINT16(winLine(Game::Lift), b.round.goal());
  TEST_ASSERT_EQUAL_UINT16(19, b.round.total());
  b.here[kPip] = true;
  b.says(kPip, RoundState::Playing, 12);
  TEST_ASSERT_EQUAL_UINT16(2 * winLine(Game::Lift), b.round.goal());
  TEST_ASSERT_EQUAL_UINT16(21, b.round.total());
}

// Somebody without a part: it says that it plays, and has a score.
void test_only_players_count() {
  RoundBench b;
  b.play({kFern}, Game::Skip);
  b.here[kPip] = true;
  b.lives[kPip].score = 9;
  b.says(kPip, RoundState::Playing, 9);
  b.says(kFern, RoundState::Done, 1);
  b.round.report(2, RoundState::Done, false);
  b.go(10);
  TEST_ASSERT_EQUAL_UINT16(3, b.round.total());
  TEST_ASSERT_EQUAL_UINT16(2 * winLine(Game::Skip), b.round.goal());
  b.expectPhase(PartyPhase::Results);  // and nobody waits for it
}

// --- what a game tells the round

void test_a_report_needs_a_game_that_runs() {
  RoundBench b;
  b.round.report(9, RoundState::Done, true);  // at no table
  b.expectMine(RoundState::None);
  b.sit({kFern, kMe, kPip}, 7);
  b.accept(7);
  b.round.report(9, RoundState::Playing, true);
  b.expectMine(RoundState::Ready);
  TEST_ASSERT_EQUAL_UINT8(0, b.mine().score);
  b.go(kCountdownMs);
  b.round.report(9, RoundState::Left, false);
  b.round.report(10, RoundState::Done, true);  // it is over
  b.expectMine(RoundState::Left);
  TEST_ASSERT_EQUAL_UINT8(9, b.mine().score);
  b.go(70);
  TEST_ASSERT_TRUE(b.seat.live.roundState() == RoundState::Left);
}

// A score does not wait for the beacon, which comes 200 ms after the last frame. Without news there is only that.
void test_a_new_score_is_told_at_once() {
  RoundBench b;
  b.sit({kFern, kMe, kPip}, 7);
  b.accept(7);
  b.go(kCountdownMs);
  for (uint8_t score = 1; score < 9; ++score) {
    b.go(30);
    b.round.report(score, RoundState::Playing, false);
    b.go(kSendGapMs + 10);
    TEST_ASSERT_EQUAL_UINT8(score, b.seat.live.score);
  }
  const uint32_t sent = b.sent;
  for (int i = 0; i < 100; ++i) {
    b.go(10);
    b.round.report(8, RoundState::Playing, false);
  }
  TEST_ASSERT_LESS_OR_EQUAL_UINT32(1000 / kSendMs + 1, b.sent - sent);
}

void test_a_game_without_a_press_is_left() {
  for (uint8_t g = 0; g < kGameCount; ++g) {
    const Game game = Game(g);
    const bool waits = game == Game::Leaves || game == Game::Echo || game == Game::Skip;
    RoundBench b;
    b.go(kRestMs);  // the last press was long ago
    b.countdown({kFern}, game);
    b.go(kCountdownMs - 40);
    TEST_ASSERT_FALSE(b.round.rested(b.now));
    b.go(40);
    TEST_ASSERT_EQUAL_UINT32(1, b.starts);
    TEST_ASSERT_FALSE(b.round.rested(b.now));
    b.go(20000);
    b.round.pressed(b.now);
    b.go(kRestMs - 10);
    TEST_ASSERT_FALSE(b.round.rested(b.now));
    b.go(10);
    TEST_ASSERT_TRUE(b.round.rested(b.now) == waits);
    b.round.report(1, RoundState::Left, false);
    TEST_ASSERT_FALSE(b.round.rested(b.now));
  }
}

// I lost my table in the middle of the game. It goes on, and at another leaf nothing of it counts.
void test_a_game_goes_on_without_its_table() {
  RoundBench b;
  b.sit({kFern, kMe}, 7);
  b.accept(3);
  b.go(kCountdownMs);
  b.guest = false;
  b.go(kLostMs + 100);  // FERN is gone, and I keep the table
  TEST_ASSERT_TRUE(b.party.hosting());
  b.expectMine(RoundState::Playing);
  TEST_ASSERT_EQUAL_UINT32(1, b.starts);
  b.round.report(5, RoundState::Done, false);
  b.go(20);
  b.expectPhase(PartyPhase::Results);
  TEST_ASSERT_EQUAL_UINT16(5, b.round.total());
  b.party.leave(b.now);
  b.go(400);
  b.expectMine(RoundState::None);
  TEST_ASSERT_EQUAL_UINT16(0, b.round.total());
  TEST_ASSERT_EQUAL_UINT16(0, b.round.goal());
}

}  // namespace

void run_round_play_tests() {
  UnitySetTestFile(__FILE__);
  RUN_TEST(test_my_game_starts_at_the_time_of_all);
  RUN_TEST(test_the_host_starts_with_the_others);
  RUN_TEST(test_a_late_start_has_its_own_time);
  RUN_TEST(test_who_said_watch_does_not_start);
  RUN_TEST(test_a_late_yes_only_watches);
  RUN_TEST(test_a_yes_is_for_one_game_and_one_seed);
  RUN_TEST(test_the_results_start_no_game);
  RUN_TEST(test_a_seat_that_comes_back_in_the_countdown);
  RUN_TEST(test_no_round_starts_twice);
  RUN_TEST(test_the_scores_are_added_up);
  RUN_TEST(test_whoever_is_gone_leaves_its_points_and_takes_its_share);
  RUN_TEST(test_only_players_count);
  RUN_TEST(test_a_report_needs_a_game_that_runs);
  RUN_TEST(test_a_new_score_is_told_at_once);
  RUN_TEST(test_a_game_without_a_press_is_left);
  RUN_TEST(test_a_game_goes_on_without_its_table);
}
