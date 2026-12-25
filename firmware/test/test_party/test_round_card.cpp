// Feature 7: the card of a round, while the others play and when it is over, and its keys.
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

// Somebody has my seat, and there is no other one.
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
  b.friendSays(kFern, RoundState::Done);
  b.results();
  b.leaf.seats[2].card.games = 0;
  b.tell();
  TEST_ASSERT_EQUAL_INT(int(T::KeyAgain), int(b.page().keys[0]));  // it is there to say why not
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

// The results of the other half of a split table take the place of mine, and Again would ask for their game.
void test_the_results_of_another_round_are_something_new() {
  ShowBench b(false);
  b.playing(false);
  b.friendSays(kFern, RoundState::Done);
  b.results();
  const uint32_t before = b.page().about;
  ++b.leaf.seed;
  b.tell();
  b.step();
  TEST_ASSERT_TRUE(b.show.cardUp());
  TEST_ASSERT_TRUE(before != b.page().about);
}

void test_the_card_counts_one_as_one() {
  ShowBench b(true);
  b.playing(false);
  b.friendSays(kFern, RoundState::Done, 1);
  b.friendSays(kPip, RoundState::Done, 0);
  b.results();
  b.expectWords("together 1 skip");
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
  RUN_TEST(test_the_results_of_another_round_are_something_new);
  RUN_TEST(test_the_card_counts_one_as_one);
  RUN_TEST(test_no_countdown_after_my_own_game);
  RUN_TEST(test_an_again_that_comes_too_late);
}
