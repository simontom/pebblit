// Feature 7: the card of a round, while the others play and when it is over, and the chips of the strip.
#include <cstdio>

#include "party_suites.h"
#include "show_bench.h"

namespace {

using namespace bench;

template <class Case>
void asHostAndGuest(Case one) {
  for (bool host : {true, false}) one(host);
}

void expectWatching(const ShowBench& b) {
  TEST_ASSERT_TRUE(b.show.cardUp());
  b.expectPage(kNo, T::Together, kNo, T::KeyWave, kNo, T::KeyGlow);
}
void expectResults(const ShowBench& b, T verdict) {
  TEST_ASSERT_TRUE(b.show.cardUp());
  b.expectPage(kNo, T::Together, verdict, T::KeyAgain, T::KeyLeaf, kNo);
}

// --- who sees it, and when

void test_a_watcher_sees_the_others_play() {
  asHostAndGuest([](bool host) {
    ShowBench b(host);
    b.playing(false);
    b.show.closeList(b.round);  // a held MIDDLE closes the list, and nothing else
    expectWatching(b);
    b.friendSays(kFern, RoundState::Playing, 4);
    b.friendSays(kPip, RoundState::Playing, 7);
    b.expectWords("together 11 skips");
    TEST_ASSERT_TRUE(b.show.verdict(b.round) == kNo);
    TEST_ASSERT_FALSE(b.press(T::KeyWave));  // the scene does these two
    TEST_ASSERT_FALSE(b.press(T::KeyGlow));
    TEST_ASSERT_FALSE(b.press(T::KeyAgain));  // not on this card
  });
}

void test_no_card_over_my_own_game() {
  asHostAndGuest([](bool host) {
    ShowBench b(host);
    b.playing(true);
    TEST_ASSERT_FALSE(b.show.on());
    b.round.report(6, RoundState::Playing, false);
    b.go(100);
    TEST_ASSERT_FALSE(b.show.on());
    b.round.report(8, RoundState::Done, true);
    b.go(10);
    expectWatching(b);
    b.expectWords("together 8 skips");
  });
}

// Its game has begun while the table still counts down, and the others may be done before it is.
void test_a_slow_player_sees_the_card_late() {
  ShowBench b(false);
  b.friendAsks(kFern, Game::Skip);
  b.press(T::KeyPlayToo);
  b.countDown();
  b.go(kCountdownMs);
  b.expectMine(RoundState::Playing);
  b.expectPhase(PartyPhase::Countdown);
  TEST_ASSERT_FALSE(b.show.on());
  b.tell(PartyPhase::Playing, kRoundMs);
  b.results();
  TEST_ASSERT_FALSE(b.show.on());
  b.round.report(3, RoundState::Done, false);
  b.go(10);
  TEST_ASSERT_TRUE(b.show.cardUp());
}

void test_a_friend_who_came_later_sees_the_card() {
  ShowBench b(false);
  b.leaf.round = 8;
  b.leaf.players = 5;
  b.tell(PartyPhase::Playing, 40000);
  expectWatching(b);
  b.results();
  TEST_ASSERT_TRUE(b.show.cardUp());
}

// --- the keys of the results

void test_leaf_closes_the_card_of_this_round_only() {
  asHostAndGuest([](bool host) {
    ShowBench b(host);
    for (int i = 0; i < 2; ++i) {
      b.playing(false);
      TEST_ASSERT_TRUE(b.show.cardUp());
      b.friendSays(kFern, RoundState::Done, 5);
      b.friendSays(kPip, RoundState::Done, 5);
      b.results();
      expectResults(b, T::LovelyRound);
      TEST_ASSERT_FALSE(b.press(T::KeyWave));  // not on this card
      expectResults(b, T::LovelyRound);
      TEST_ASSERT_TRUE(b.press(T::KeyLeaf));
      b.expectLeaf();
      b.go(1000);
      b.expectLeaf();
      b.backToTheLeaf();
      b.expectLeaf();
      b.expectNotice(kNo);
    }
  });
}

// A new host may use a number again, with another seed.
void test_a_new_number_or_a_new_seed_is_a_new_round() {
  for (bool number : {true, false}) {
    ShowBench b(false);
    b.playing(false);
    b.show.iLeft();
    b.step();
    b.expectLeaf();
    if (number) ++b.leaf.round;
    else ++b.leaf.seed;
    b.tell(PartyPhase::Playing, kRoundMs);
    TEST_ASSERT_TRUE(b.show.cardUp());
  }
}

void test_every_countdown_begins_with_three() {
  asHostAndGuest([](bool host) {
    ShowBench b(host);
    for (int i = 0; i < 2; ++i) {
      b.playing(false);
      b.expectWords("together 0 skips");
      b.backToTheLeaf();
      b.friendAsks(kFern, Game::Lamb);
      b.press(T::KeyWatch);
      b.friendSays(kPip, RoundState::Ready);
      b.countDown(5);
      b.expectWords("Lamb Crossing in 3");
      b.backToTheLeaf();
      b.expectNotice(T::MaybeLater);
    }
  });
}

// Somebody has my seat, and there is no other one.
// FERN gave my seat away while the card is up. It still knows which row is mine.
void test_my_row_is_mine_without_a_seat() {
  ShowBench b(false);
  b.playing(false);
  b.results();
  TEST_ASSERT_EQUAL_UINT8(1, b.party.seatOfMine());
  b.leaf.seats[1].state = SeatState::Held;
  b.tell();
  b.step();
  TEST_ASSERT_EQUAL_UINT8(kNoSeat, b.party.mySeat());
  TEST_ASSERT_EQUAL_UINT8(1, b.party.seatOfMine());
  b.leaf.seats[1] = {};
  b.tell();
  b.step();
  TEST_ASSERT_EQUAL_UINT8(kNoSeat, b.party.seatOfMine());
}

void test_no_card_without_a_seat() {
  ShowBench b(false);
  b.playing(false);
  TEST_ASSERT_TRUE(b.show.cardUp());
  b.leaf.seats[1] = recordOf(kOlga);
  b.leaf.seats[3] = recordOf(6);
  b.tell();
  b.step();
  b.expectLeaf();
}

void test_whoever_leaves_its_game_is_back_at_the_leaf() {
  asHostAndGuest([](bool host) {
    ShowBench b(host);
    b.playing(true);
    b.round.report(2, RoundState::Left, false);
    b.show.iLeft();
    b.go(100);
    b.expectLeaf();
    b.friendSays(kFern, RoundState::Done, 5);
    b.friendSays(kPip, RoundState::Done, 5);
    b.results();
    b.expectLeaf();
    b.backToTheLeaf();
    b.friendAsks(kFern, Game::Lamb);
    b.expectWords("FERN: Lamb Crossing?");
    b.press(T::KeyWatch);
    b.friendSays(kPip, RoundState::Ready);
    b.countDown(5);
    b.begin();
    TEST_ASSERT_TRUE(b.show.cardUp());
  });
}

void test_everybody_may_press_again() {
  asHostAndGuest([](bool host) {
    for (bool played : {true, false}) {
      ShowBench b(host);
      b.playing(played);
      if (played) b.round.report(9, RoundState::Done, false);
      b.friendSays(kFern, RoundState::Done, 5);
      b.friendSays(kPip, RoundState::Done, 5);
      b.results();
      TEST_ASSERT_TRUE(b.press(T::KeyAgain, false));  // too tired
      b.expectNotice(T::TooSleepy);
      TEST_ASSERT_TRUE(b.show.cardUp());
      TEST_ASSERT_FALSE(b.round.asking());
      TEST_ASSERT_TRUE(b.press(T::KeyAgain));
      b.expectPage(kNo, T::AskingFriends, kNo, kNo, kNo, kNo);
      if (!host) {
        ++b.leaf.round;
        ++b.leaf.seed;
        b.leaf.proposer = 1;
        b.tell(PartyPhase::Offer, kOfferMs);
      }
      b.go(20);
      b.expectPhase(PartyPhase::Offer);
      b.expectMine(RoundState::Ready);
      b.expectPage(kNo, T::AskingFriends, kNo, kNo, kNo, kNo);
    }
  });
}

void test_again_needs_games_with_the_same_rules() {
  ShowBench b(false);
  b.playing(false);
  b.results();
  b.leaf.seats[2].card.games = 0;
  b.tell();
  TEST_ASSERT_TRUE(b.press(T::KeyAgain));
  b.expectNotice(T::GamesUpdate);
  TEST_ASSERT_TRUE(b.show.cardUp());
}

// Somebody has sat down who cannot play that game.
void test_no_again_when_somebody_cannot_play_it() {
  ShowBench b(false);
  b.playing(false);
  b.friendSays(kFern, RoundState::Done);
  b.results();
  TEST_ASSERT_EQUAL_INT(int(T::KeyAgain), int(b.page().keys[0]));
  b.leaf.seats[2].card.games = uint8_t(1u << int(Game::Leaves));
  b.tell();
  b.step();
  TEST_ASSERT_EQUAL_INT(int(kNo), int(b.page().keys[0]));
}

// My clock is a little ahead: my game is over while the others still count down.
void test_no_countdown_after_my_own_game() {
  for (RoundState how : {RoundState::Done, RoundState::Left}) {
    ShowBench b(false);
    b.friendAsks(kFern, Game::Skip);
    b.friendSays(kPip, RoundState::Ready);
    TEST_ASSERT_TRUE(b.round.answer(true));
    b.countDown();
    b.go(kCountdownMs + 100);
    TEST_ASSERT_EQUAL_UINT32(1, b.starts);
    b.round.report(4, RoundState::Playing, false);
    b.step();
    b.round.report(4, how, false);
    b.step();
    b.expectPhase(PartyPhase::Countdown);
    TEST_ASSERT_TRUE(b.page().line1 != T::GameStarts);
  }
}

// The results are over before the host has heard my Again.
void test_an_again_that_comes_too_late() {
  ShowBench b(false);
  b.playing(false);
  b.results();
  TEST_ASSERT_EQUAL_INT(int(kNo), int(b.page().keys[0]));  // both friends still play
  b.friendSays(kFern, RoundState::Done);
  TEST_ASSERT_EQUAL_INT(int(T::KeyAgain), int(b.page().keys[0]));
  TEST_ASSERT_TRUE(b.press(T::KeyAgain));
  b.backToTheLeaf();
  b.expectLeaf();
  b.expectNotice(T::MaybeLater);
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

void run_round_card_tests() {
  UnitySetTestFile(__FILE__);
  RUN_TEST(test_a_watcher_sees_the_others_play);
  RUN_TEST(test_no_card_over_my_own_game);
  RUN_TEST(test_a_slow_player_sees_the_card_late);
  RUN_TEST(test_a_friend_who_came_later_sees_the_card);
  RUN_TEST(test_leaf_closes_the_card_of_this_round_only);
  RUN_TEST(test_a_new_number_or_a_new_seed_is_a_new_round);
  RUN_TEST(test_every_countdown_begins_with_three);
  RUN_TEST(test_my_row_is_mine_without_a_seat);
  RUN_TEST(test_no_card_without_a_seat);
  RUN_TEST(test_whoever_leaves_its_game_is_back_at_the_leaf);
  RUN_TEST(test_everybody_may_press_again);
  RUN_TEST(test_again_needs_games_with_the_same_rules);
  RUN_TEST(test_no_again_when_somebody_cannot_play_it);
  RUN_TEST(test_no_countdown_after_my_own_game);
  RUN_TEST(test_an_again_that_comes_too_late);
  RUN_TEST(test_the_rows_are_the_players_in_table_order);
  RUN_TEST(test_a_player_that_never_began_has_rested);
  RUN_TEST(test_a_goodbye_is_not_the_mist);
  RUN_TEST(test_i_am_never_in_my_own_mist);
  RUN_TEST(test_a_friend_that_was_gone_before_i_came);
  RUN_TEST(test_the_verdict_comes_with_the_results);
  RUN_TEST(test_a_round_that_nobody_finished_is_lovely);
  RUN_TEST(test_the_chips_fit_side_by_side);
}
