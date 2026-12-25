// Feature 7: the rows of the result card, its verdict, and the chips over a running game.
#include <cstdio>

#include "party_suites.h"
#include "show_bench.h"

namespace {

using namespace bench;

template <class Case>
void asHostAndGuest(Case one) {
  for (bool host : {true, false}) one(host);
}

// --- the rows

void expectRow(const ShowBench& b, int place, uint8_t seat, T what, uint8_t score, bool best = false) {
  RoundRow rows[kPartyMax];
  const int count = b.show.rows(b.party, b.round, rows);
  TEST_ASSERT_LESS_THAN_INT_MESSAGE(count, place, "no such row");
  TEST_ASSERT_EQUAL_UINT8(seat, rows[place].seat);
  TEST_ASSERT_EQUAL_INT(int(what), int(rows[place].what));
  TEST_ASSERT_EQUAL_UINT8(score, rows[place].score);
  TEST_ASSERT_TRUE(rows[place].best == best);
}
int rowsOf(const ShowBench& b) {
  RoundRow rows[kPartyMax];
  return b.show.rows(b.party, b.round, rows);
}

void test_the_rows_are_the_players_in_table_order() {
  asHostAndGuest([](bool host) {
    ShowBench b(host);
    b.playing(true);
    b.round.report(9, RoundState::Done, true);
    b.friendSays(kPip, RoundState::Done, 12);
    b.friendSays(kFern, RoundState::Playing, 2);
    b.go(10);
    TEST_ASSERT_EQUAL_INT(3, rowsOf(b));
    expectRow(b, b.mySeat(), b.mySeat(), kNo, 9, true);
    expectRow(b, 1 - b.mySeat(), uint8_t(1 - b.mySeat()), T::StillPlaying, 2);
    expectRow(b, 2, 2, kNo, 12);
    b.friendSays(kFern, RoundState::Left, 2);
    expectRow(b, 1 - b.mySeat(), uint8_t(1 - b.mySeat()), T::Rested, 2);
    ShowBench c(host);
    c.playing(false);
    TEST_ASSERT_EQUAL_INT(2, rowsOf(c));  // I only watch
    expectRow(c, 0, host ? 1 : 0, T::StillPlaying, 0);
    expectRow(c, 1, 2, T::StillPlaying, 0);
  });
}

// It said yes, but it was too tired, or too late, when the game began.
void test_a_player_that_never_began_has_rested() {
  ShowBench b(false);
  b.playing(false);
  b.friendSays(kPip, RoundState::Watch);
  expectRow(b, 1, 2, T::Rested, 0);
  b.leaf.seats[2].live = {};  // it restarted
  b.tell();
  b.step();
  expectRow(b, 1, 2, T::Rested, 0);
  b.friendSays(kPip, RoundState::Ready);  // its game begins any moment
  expectRow(b, 1, 2, T::StillPlaying, 0);
}

// A goodbye comes from a friend that is here. Whoever is lost was in the mist before.
void test_a_goodbye_is_not_the_mist() {
  asHostAndGuest([](bool host) {
    ShowBench b(host);
    b.playing(false);
    b.friendSays(kPip, RoundState::Playing, 4);
    if (host) {
      b.goesHome(kPip);
    } else {
      b.leaf.seats[2].state = SeatState::Held;
      b.tell();
    }
    b.step();
    TEST_ASSERT_TRUE(b.at(2).state == SeatState::Held);
    expectRow(b, 1, 2, T::Rested, 4);
    b.go(1000);
    expectRow(b, 1, 2, T::Rested, 4);

    ShowBench c(host);
    c.playing(false);
    c.friendSays(kPip, RoundState::Playing, 4);
    c.here[kPip] = false;
    c.leaf.seats[2].state = SeatState::Away;
    c.go(3000);
    TEST_ASSERT_TRUE(c.at(2).state == SeatState::Away);
    expectRow(c, 1, 2, T::InTheMist, 4);
    c.leaf.seats[2].state = SeatState::Held;
    c.go(kLostMs);
    TEST_ASSERT_TRUE(c.at(2).state == SeatState::Held);
    expectRow(c, 1, 2, T::InTheMist, 4);
    if (host) return;
    c.leaf.seats[2].state = SeatState::Here;  // it comes back
    c.tell();
    c.step();
    expectRow(c, 1, 2, T::StillPlaying, 4);
  });
}

// My host does not hear me: that is no mist for myself.
void test_i_am_never_in_my_own_mist() {
  ShowBench b(false);
  b.playing(true);
  b.leaf.seats[1].state = SeatState::Away;
  b.tell();
  b.step();
  expectRow(b, 1, 1, T::StillPlaying, 0);
  b.round.report(3, RoundState::Done, false);
  b.go(10);
  expectRow(b, 1, 1, kNo, 3);
}

// I sat down after it had gone: only what it said last is known.
void test_a_friend_that_was_gone_before_i_came() {
  for (RoundState last : {RoundState::Left, RoundState::Playing}) {
    RoundBench b;
    RoundShow show;
    b.leaf = tableOf({kFern, kMe, kPip});
    b.leaf.round = 8;
    b.leaf.seed = kSeed;
    b.leaf.players = 5;
    b.leaf.phase = PartyPhase::Playing;
    b.leaf.left10ms = 5000;
    b.leaf.seats[2].state = SeatState::Held;
    b.leaf.seats[2].live.round = 8;
    b.leaf.seats[2].live.setRoundState(last);
    b.sitWithFern(b.leaf);
    b.round.step(b.now);
    show.step(b.now, b.party, b.round);
    RoundRow rows[kPartyMax];
    TEST_ASSERT_EQUAL_INT(2, show.rows(b.party, b.round, rows));
    TEST_ASSERT_TRUE(rows[1].what == (last == RoundState::Left ? T::Rested : T::InTheMist));
  }
}

// --- the verdict

void test_the_verdict_comes_with_the_results() {
  asHostAndGuest([](bool host) {
    for (uint8_t score : {uint8_t(6), uint8_t(5)}) {  // the goal is 6 skips each
      ShowBench b(host);
      b.playing(false);
      b.friendSays(kFern, RoundState::Done, 6);
      b.friendSays(kPip, RoundState::Playing, score);
      TEST_ASSERT_TRUE(b.show.verdict(b.round) == kNo);
      b.friendSays(kPip, RoundState::Done, score);
      b.results();
      expectResults(b, score == 6 ? T::WhatATeam : T::LovelyRound);
      TEST_ASSERT_TRUE(b.show.verdict(b.round) == (score == 6 ? T::WhatATeam : T::LovelyRound));
    }
  });
}

// Then there is no goal that they could have reached.
void test_a_round_that_nobody_finished_is_lovely() {
  ShowBench b(true);
  b.playing(false);
  b.friendSays(kFern, RoundState::Left, 6);
  b.friendSays(kPip, RoundState::Left, 6);
  b.results();
  expectResults(b, T::LovelyRound);
}

// --- the chips

void test_the_chips_fit_side_by_side() {
  const struct {
    int players;
    const char* few;
    const char* many;
  } kCases[] = {{1, "WWWWWWWW 3", "WWWWWWWW 60"},
                {2, "WWWWWWWW 3", "WWWWWWWW 60"},
                {3, "WWWWW 3", "WWWWW 60"},
                {4, "WWW 3", "WWW 60"}};
  for (const auto& c : kCases) {
    char chip[kChipChars + 1];
    chipText("WWWWWWWW", 3, c.players, chip, sizeof(chip));
    TEST_ASSERT_EQUAL_STRING(c.few, chip);
    chipText("WWWWWWWW", 60, c.players, chip, sizeof(chip));
    TEST_ASSERT_EQUAL_STRING(c.many, chip);
    // A block of 3 pixels in the colour of the seat, a pixel of air on both sides, 6 pixels a letter.
    TEST_ASSERT_LESS_OR_EQUAL_UINT32(160u / unsigned(c.players), 5 + 6 * std::strlen(chip) - 1);
  }
  char chip[kChipChars + 1];
  chipText("PIP", 0, 4, chip, sizeof(chip));
  TEST_ASSERT_EQUAL_STRING("PIP 0", chip);
  chipText("PIP", 12, 4, chip, 5);
  TEST_ASSERT_EQUAL_STRING("PIP ", chip);
}

}  // namespace

void run_round_rows_tests() {
  UnitySetTestFile(__FILE__);
  RUN_TEST(test_the_rows_are_the_players_in_table_order);
  RUN_TEST(test_a_player_that_never_began_has_rested);
  RUN_TEST(test_a_goodbye_is_not_the_mist);
  RUN_TEST(test_i_am_never_in_my_own_mist);
  RUN_TEST(test_a_friend_that_was_gone_before_i_came);
  RUN_TEST(test_the_verdict_comes_with_the_results);
  RUN_TEST(test_a_round_that_nobody_finished_is_lovely);
  RUN_TEST(test_the_chips_fit_side_by_side);
}
