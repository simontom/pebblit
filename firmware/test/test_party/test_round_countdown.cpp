// Feature 7: the countdown to a game, and the word when nothing comes of it.
#include "party_suites.h"
#include "show_bench.h"

namespace {

using namespace bench;

template <class Case>
void asHostAndGuest(Case one) {
  for (bool host : {true, false}) one(host);
}

// --- the countdown

void test_the_countdown_is_for_everybody() {
  for (uint32_t at : {5000u, 0xFFFFE000u, 0xFFFFF000u}) {
    asHostAndGuest([at](bool host) {
      for (bool play : {true, false}) {
        ShowBench b(host, at);
        b.friendAsks(kFern, Game::Lamb);
        b.friendSays(kPip, RoundState::Ready);
        b.press(play ? T::KeyPlayToo : T::KeyWatch);
        b.countDown(play ? 7 : 5);
        b.expectPage(kNo, T::GameStarts, kNo, kNo, kNo, kNo);
        b.expectWords("Lamb Crossing in 3");
        b.go(1000);
        b.expectWords("Lamb Crossing in 2");
        b.go(1000);
        b.expectWords("Lamb Crossing in 1");
        TEST_ASSERT_FALSE(b.press(T::KeyPlay));
        b.go(900);
        b.expectWords("Lamb Crossing in 1");
        TEST_ASSERT_EQUAL_UINT32(0, b.starts);
      }
    });
  }
}

// The host counts in steps of 10 ms, and its frame needs its time.
void test_a_countdown_begins_with_three() {
  ShowBench b(false);
  b.friendAsks(kFern, Game::Lamb);
  b.press(T::KeyWatch);
  b.leaf.players = 5;
  b.tell(PartyPhase::Countdown, kCountdownMs + 20);
  b.step();
  b.expectWords("Lamb Crossing in 3");
}

// The table of the host is late, or my game begins in this loop: never `in 0`, and not the time that the game has.
void test_the_last_second_of_the_countdown() {
  ShowBench b(false);
  b.friendAsks(kFern, Game::Lamb);
  b.press(T::KeyWatch);
  b.countDown(5);
  b.guest = false;
  b.go(kCountdownMs + 200);
  b.expectWords("Lamb Crossing in 1");

  ShowBench c(true);
  c.friendAsks(kFern, Game::Lamb);
  c.friendSays(kPip, RoundState::Ready);
  c.press(T::KeyPlayToo);
  c.countDown();
  c.go(kCountdownMs - 20);
  while (c.party.table().phase == PartyPhase::Countdown) {  // the scene takes its start after this step
    c.now += 10;
    c.party.step(c.now);
    c.round.step(c.now);
    c.show.step(c.now, c.party, c.round);
  }
  c.expectPhase(PartyPhase::Playing);
  c.expectMine(RoundState::Ready);
  c.expectWords("Lamb Crossing in 1");
}

// --- nothing comes of it

void test_maybe_later_for_all_who_were_asked() {
  asHostAndGuest([](bool host) {
    for (int me = 0; me < 4; ++me) {
      ShowBench b(host);
      if (me == 0) b.iAsk(Game::Lamb);
      else b.friendAsks(kFern, Game::Lamb);
      if (me == 1) b.press(T::KeyWatch);
      if (me == 2) b.press(T::KeyPlayToo);
      b.step();
      b.backToTheLeaf();
      b.expectLeaf();
      b.expectNotice(T::MaybeLater);
      b.go(100);
      b.expectNotice(kNo);
    }
  });
}

void test_maybe_later_after_a_countdown() {
  asHostAndGuest([](bool host) {
    ShowBench b(host);
    b.friendAsks(kFern, Game::Lamb);
    b.friendSays(kPip, RoundState::Watch);
    b.press(T::KeyPlayToo);
    b.countDown(3);
    b.expectNotice(kNo);
    b.backToTheLeaf();
    b.expectLeaf();
    b.expectNotice(T::MaybeLater);
  });
}

void test_no_maybe_later_when_something_else_comes() {
  asHostAndGuest([](bool host) {
    ShowBench b(host);  // a supper
    b.friendAsks(kFern, Game::Lamb);
    if (host) TEST_ASSERT_TRUE(b.party.setPhase(b.now, PartyPhase::Supper, 4000));
    else b.tell(PartyPhase::Supper, 4000);
    b.step();
    b.expectLeaf();
    b.backToTheLeaf();
    b.expectNotice(kNo);
    ShowBench c(host);  // the game itself
    c.playing(true);
    c.round.report(3, RoundState::Done, false);
    c.backToTheLeaf();
    c.expectNotice(kNo);
  });
}

// My clock is a little ahead: my game runs when a new host cancels the start.
void test_no_maybe_later_over_my_own_game() {
  ShowBench b(false);
  b.friendAsks(kFern, Game::Lamb);
  b.press(T::KeyPlayToo);
  b.countDown();
  b.go(kCountdownMs);
  b.expectMine(RoundState::Playing);
  b.expectPhase(PartyPhase::Countdown);
  b.backToTheLeaf();
  b.expectNotice(kNo);
}

// Nobody takes my Play! up: the host does not hear me.
void test_maybe_later_when_the_host_is_deaf() {
  for (uint32_t at : {5000u, 0xFFFFF000u}) {
    ShowBench b(false, at);
    b.press(T::KeyPlay);
    b.press(T::KeyPlay);
    b.go(kProposalMs - 100);
    b.expectPage(kNo, T::AskingFriends, kNo, kNo, kNo, kNo);
    b.expectNotice(kNo);
    b.go(200);
    b.expectLeaf();
    b.expectNotice(T::MaybeLater);
  }
}

// The others play without me. Whoever wanted to watch knows that, and whoever wanted to play is told.
void test_a_play_that_comes_too_late_gets_a_word() {
  for (const T key : {T::KeyPlayToo, T::KeyWatch}) {
    ShowBench b(false);
    b.friendAsks(kFern, Game::Lamb);
    TEST_ASSERT_TRUE(b.press(key));
    b.friendSays(kPip, RoundState::Ready);
    b.countDown(5);
    b.begin();
    b.go(100);
    b.expectNotice(key == T::KeyPlayToo ? T::NextGame : kNo);
    b.go(100);
    b.expectNotice(kNo);
  }
}

// I am one of the players, but the start reaches me when it is long over.
void test_a_start_that_comes_too_late_gets_a_word() {
  ShowBench b(false);
  b.friendAsks(kFern, Game::Lamb);
  TEST_ASSERT_TRUE(b.press(T::KeyPlayToo));
  b.leaf.players = 7;
  b.tell(PartyPhase::Playing, kRoundMs - kLateMs - 1000);
  TEST_ASSERT_EQUAL_UINT32(0, b.starts);
  b.expectNotice(T::NextGame);
}

// My yes was for the round before. If I see the next offer and say nothing, there is nothing to tell. If I do not, I
// still wait for my game. After a split table the next round may have the same number.
void test_a_word_only_about_a_game_that_i_wait_for() {
  for (const bool offer : {true, false}) {
    for (const uint8_t ahead : {1, 0}) {
      ShowBench b(false);
      b.friendAsks(kFern, Game::Lamb);
      TEST_ASSERT_TRUE(b.press(T::KeyPlayToo));
      b.leaf.round = uint8_t(b.leaf.round + ahead);
      ++b.leaf.seed;
      if (offer) b.tell(PartyPhase::Offer, kOfferMs);
      b.leaf.players = 5;
      b.tell(PartyPhase::Countdown, kCountdownMs);
      b.go(100);
      b.expectNotice(offer ? kNo : T::NextGame);
      TEST_ASSERT_EQUAL_UINT32(0, b.starts);
    }
  }
}

void test_no_word_about_a_leaf_that_i_left() {
  ShowBench b(false);
  b.friendAsks(kFern, Game::Lamb);
  b.press(T::KeyPlayToo);
  b.guest = false;
  b.party.leave(b.now);
  b.go(2000);
  b.expectLeaf();
  b.expectNotice(kNo);
}

}  // namespace

void run_round_countdown_tests() {
  UnitySetTestFile(__FILE__);
  RUN_TEST(test_the_countdown_is_for_everybody);
  RUN_TEST(test_a_countdown_begins_with_three);
  RUN_TEST(test_the_last_second_of_the_countdown);
  RUN_TEST(test_maybe_later_for_all_who_were_asked);
  RUN_TEST(test_maybe_later_after_a_countdown);
  RUN_TEST(test_no_maybe_later_when_something_else_comes);
  RUN_TEST(test_no_maybe_later_over_my_own_game);
  RUN_TEST(test_maybe_later_when_the_host_is_deaf);
  RUN_TEST(test_a_play_that_comes_too_late_gets_a_word);
  RUN_TEST(test_a_start_that_comes_too_late_gets_a_word);
  RUN_TEST(test_a_word_only_about_a_game_that_i_wait_for);
  RUN_TEST(test_no_word_about_a_leaf_that_i_left);
}
