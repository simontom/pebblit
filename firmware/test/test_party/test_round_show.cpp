// Feature 7: what the player reads and may press from the list of games to the start of a game.
#include "party_suites.h"
#include "show_bench.h"

namespace {

using namespace bench;

constexpr uint8_t bit(Game game) { return uint8_t(1u << int(game)); }

template <class Case>
void asHostAndGuest(Case one) {
  for (bool host : {true, false}) one(host);
}

// Everybody around me can play these games.
void setMask(ShowBench& b, uint8_t games) {
  b.cards[kPip].games = games;
  b.leaf.seats[2].card.games = games;
  if (b.host) b.speak(kPip);
  else b.tell();
  b.step();
}

// --- the list of games

void test_play_opens_the_list() {
  asHostAndGuest([](bool host) {
    ShowBench b(host);
    b.expectLeaf();
    TEST_ASSERT_FALSE(b.press(T::KeyWave));  // the scene does that
    TEST_ASSERT_TRUE(b.press(T::KeyPlay));
    TEST_ASSERT_TRUE(b.show.listOpen());
    b.expectList();
    TEST_ASSERT_EQUAL_UINT8(3, b.page().n);
    TEST_ASSERT_EQUAL_UINT8(kAllGames, b.show.games());
    TEST_ASSERT_TRUE(b.mine().choosing());  // no supper starts by itself meanwhile
    b.go(1000);
    b.expectList();
    b.show.closeList(b.round);
    b.expectLeaf();
    TEST_ASSERT_FALSE(b.mine().choosing());
    b.expectNotice(kNo);
  });
}

void test_play_says_why_it_opens_nothing() {
  asHostAndGuest([](bool host) {
    ShowBench b(host);
    TEST_ASSERT_TRUE(b.press(T::KeyPlay, false));
    b.expectLeaf();
    b.expectNotice(T::TooSleepy);
    setMask(b, bit(Game::Lamb));
    b.party.setCard([&b] {
      PartyCard card = b.cards[kMe];
      card.games = bit(Game::Leaves);
      return card;
    }());
    b.leaf.seats[1].card.games = bit(Game::Leaves);
    b.go(100);
    TEST_ASSERT_TRUE(b.press(T::KeyPlay));  // there is no game that all of us can play
    b.expectLeaf();
    b.expectNotice(kNo);
    setMask(b, 0);
    TEST_ASSERT_TRUE(b.press(T::KeyPlay, false));
    b.expectLeaf();
    b.expectNotice(T::GamesUpdate);
    TEST_ASSERT_FALSE(b.mine().choosing());
  });
}

void test_the_list_is_only_for_the_leaf_with_a_friend() {
  ShowBench b(true);
  TEST_ASSERT_TRUE(b.party.setPhase(b.now, PartyPhase::Supper, 4000));
  b.press(T::KeyPlay, false);
  b.expectLeaf();
  b.expectNotice(kNo);
  TEST_ASSERT_TRUE(b.party.setPhase(b.now, PartyPhase::Gather, 0));
  b.goesHome(kFern);
  b.goesHome(kPip);
  b.go(20);
  b.press(T::KeyPlay, false);
  b.expectLeaf();
  b.expectNotice(kNo);
}

void test_the_mark_goes_round() {
  ShowBench b(true);
  b.press(T::KeyPlay);
  TEST_ASSERT_TRUE(b.show.marked() == Game::Leaves);
  TEST_ASSERT_TRUE(b.press(T::KeyUp));
  TEST_ASSERT_TRUE(b.show.marked() == Game::Lamb);
  TEST_ASSERT_TRUE(b.press(T::KeyDown));
  TEST_ASSERT_TRUE(b.show.marked() == Game::Leaves);
  setMask(b, bit(Game::Leaves) | bit(Game::Lift) | bit(Game::Skip));
  for (Game next : {Game::Lift, Game::Skip, Game::Leaves}) {
    b.press(T::KeyDown);
    TEST_ASSERT_TRUE(b.show.marked() == next);
  }
  for (Game next : {Game::Skip, Game::Lift, Game::Leaves}) {
    b.press(T::KeyUp);
    TEST_ASSERT_TRUE(b.show.marked() == next);
  }
}

void test_the_mark_stays_on_its_game() {
  ShowBench b(false);
  b.press(T::KeyPlay);
  b.mark(Game::Dance);
  setMask(b, bit(Game::Dance) | bit(Game::Drip));  // fewer above it
  TEST_ASSERT_EQUAL_UINT8(bit(Game::Dance) | bit(Game::Drip), b.show.games());
  TEST_ASSERT_TRUE(b.show.marked() == Game::Dance);
  setMask(b, bit(Game::Echo) | bit(Game::Dance));
  TEST_ASSERT_TRUE(b.show.marked() == Game::Dance);
  setMask(b, bit(Game::Echo) | bit(Game::Skip) | bit(Game::Lamb));  // it goes itself
  TEST_ASSERT_TRUE(b.show.marked() == Game::Skip);
  setMask(b, bit(Game::Echo) | bit(Game::Lift));  // and there is none after it
  TEST_ASSERT_TRUE(b.show.marked() == Game::Echo);
  b.show.closeList(b.round);
  setMask(b, bit(Game::Lift) | bit(Game::Lamb));
  b.press(T::KeyPlay);
  TEST_ASSERT_TRUE(b.show.marked() == Game::Lift);
}

// A friend cannot play the marked game, so the mark jumps: what Play means has changed without a press of mine.
void test_a_mark_that_jumps_is_something_new() {
  asHostAndGuest([](bool host) {
    ShowBench b(host);
    b.press(T::KeyPlay);
    const uint32_t before = b.page().about;
    b.press(T::KeyDown);
    TEST_ASSERT_EQUAL_UINT32(before, b.page().about);  // that was my own press
    setMask(b, bit(Game::Lift) | bit(Game::Skip));
    TEST_ASSERT_TRUE(b.show.marked() == Game::Lift);
    TEST_ASSERT_TRUE(before != b.page().about);
  });
}

// One invitation follows the other, and the second one is for another game.
void test_another_invitation_is_something_new() {
  ShowBench b(false);
  b.friendAsks(kFern, Game::Lamb);
  const uint32_t before = b.page().about;
  b.friendAsks(kFern, Game::Lift);
  TEST_ASSERT_TRUE(before != b.page().about);
}

// The round is over for all but FERN, and she is the only friend here.
void test_play_asks_for_patience_while_the_only_friend_plays() {
  ShowBench b(true);
  b.playing(false);
  b.friendSays(kPip, RoundState::Done, 3);
  b.goesHome(kPip);
  b.go(kRoundMs + kResultsMs + 1000);
  b.expectPhase(PartyPhase::Gather);
  TEST_ASSERT_TRUE(b.press(T::KeyPlay));
  b.expectLeaf();
  b.expectNotice(T::OneMoment);
}

void test_what_closes_the_list() {
  asHostAndGuest([](bool host) {
    for (int why = 0; why < 5; ++why) {
      if (host && why == 1) continue;  // a host has its seat
      ShowBench b(host);
      TEST_ASSERT_TRUE(b.press(T::KeyPlay));
      switch (why) {
        case 0: setMask(b, 0); break;
        case 1:
          b.leaf.seats[1] = {};
          b.tell();
          b.step();
          break;
        case 2: b.friendAsks(kFern, Game::Lamb); break;
        case 3:
          if (host) TEST_ASSERT_TRUE(b.party.setPhase(b.now, PartyPhase::Supper, 4000));
          else b.tell(PartyPhase::Supper, 4000);
          b.step();
          break;
        default:  // both friends are in the mist
          b.here[kFern] = b.here[kPip] = false;
          b.leaf.seats[2].state = SeatState::Away;
          if (!host) b.tell();
          b.guest = false;
          b.go(3000);
      }
      TEST_ASSERT_FALSE(b.show.listOpen());
      TEST_ASSERT_FALSE(b.mine().choosing());
      TEST_ASSERT_TRUE(b.show.on() == (why == 2));  // the invitation takes its place
      b.expectNotice(kNo);
    }
  });
}

// --- I ask

void test_i_ask_and_wait_for_all() {
  asHostAndGuest([](bool host) {
    ShowBench b(host);
    b.press(T::KeyPlay);
    b.press(T::KeyDown);
    TEST_ASSERT_TRUE(b.press(T::KeyPlay));
    b.expectPage(kNo, T::AskingFriends, kNo, kNo, kNo, kNo);  // at once
    b.step();
    b.expectPage(kNo, T::AskingFriends, kNo, kNo, kNo, kNo);  // and nobody is asked by itself
    b.expectWords("asking friends...");
    TEST_ASSERT_FALSE(b.mine().choosing());
    if (!host) TEST_ASSERT_EQUAL_UINT8(int(Game::Echo) + 1, b.mine().proposal);
    TEST_ASSERT_FALSE(b.press(T::KeyPlay));  // no key does anything
    if (!host) {
      b.leaf.round = 8;
      b.leaf.game = Game::Echo;
      b.leaf.proposer = 1;
      b.tell(PartyPhase::Offer, kOfferMs);
    }
    b.go(100);
    b.expectPhase(PartyPhase::Offer);
    b.expectPage(kNo, T::AskingFriends, kNo, kNo, kNo, kNo);
    b.friendSays(kFern, RoundState::Ready);
    b.expectPage(kNo, T::AskingFriends, kNo, kNo, kNo, kNo);
    b.friendSays(kPip, RoundState::Ready);
    b.countDown();
    b.expectNotice(kNo);
  });
}

void test_a_tired_pet_asks_for_nothing() {
  ShowBench b(false);
  b.press(T::KeyPlay);
  TEST_ASSERT_TRUE(b.press(T::KeyPlay, false));  // it was fit when the list opened
  b.expectLeaf();
  b.expectNotice(T::TooSleepy);
  TEST_ASSERT_EQUAL_UINT8(0, b.mine().proposal);
  TEST_ASSERT_FALSE(b.mine().choosing());
}

// --- a friend asks

void test_an_invitation() {
  asHostAndGuest([](bool host) {
    for (bool play : {true, false}) {
      ShowBench b(host);
      b.friendAsks(kFern, Game::Lamb);
      b.expectPage(kNo, T::Invitation, kNo, T::KeyWatch, T::KeyPlayToo, kNo);
      b.expectWords("FERN: Lamb Crossing?");
      TEST_ASSERT_FALSE(b.press(T::KeyPlay));
      TEST_ASSERT_TRUE(b.press(play ? T::KeyPlayToo : T::KeyWatch));
      b.expectMine(play ? RoundState::Ready : RoundState::Watch);
      b.expectPage(kNo, T::WaitingFor, kNo, T::KeyWave, kNo, T::KeyGlow);
      b.expectWords("waiting for PIP");
      TEST_ASSERT_FALSE(b.press(T::KeyWave));  // the scene does these two
      TEST_ASSERT_FALSE(b.press(T::KeyGlow));
      b.expectNotice(kNo);
    }
  });
}

void test_a_tired_pet_watches() {
  asHostAndGuest([](bool host) {
    ShowBench b(host);
    b.friendAsks(kPip, Game::Drip);
    b.expectWords("PIP: Drip Catch?");
    TEST_ASSERT_TRUE(b.press(T::KeyPlayToo, false));
    b.expectMine(RoundState::Watch);
    b.expectNotice(T::TooSleepy);
    b.expectWords("waiting for FERN");
    ShowBench c(host);
    c.friendAsks(kPip, Game::Drip);
    TEST_ASSERT_TRUE(c.press(T::KeyWatch, false));  // it did not want to play
    c.expectNotice(kNo);
  });
}

// The table of my host still says Offer when everybody has answered: then I wait for the host.
void test_the_names_of_those_i_wait_for() {
  ShowBench b(false);
  b.friendAsks(kFern, Game::Lamb);
  b.leaf.seats[2].card.name[0] = '\0';
  b.tell();
  b.press(T::KeyWatch);
  b.expectWords("waiting for Cobble");
  b.friendSays(kPip, RoundState::Watch);
  b.expectWords("waiting for FERN");
  ShowBench c(false);
  c.friendAsks(kPip, Game::Lamb);
  c.leaf.seats[2] = {};  // the one who asked goes home
  c.tell();
  c.step();
  c.expectWords("a friend: Lamb Crossing?");
}

// Not asked: it plays another game than those that it knows, or it is not there yet.
void test_who_is_not_asked_stays_at_the_leaf() {
  ShowBench b(false);
  b.leaf.seats[1].card.games = bit(Game::Drip);
  b.friendAsks(kFern, Game::Lamb);
  b.expectLeaf();
  b.backToTheLeaf();
  b.expectNotice(kNo);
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

void run_round_show_tests() {
  UnitySetTestFile(__FILE__);
  RUN_TEST(test_play_opens_the_list);
  RUN_TEST(test_play_says_why_it_opens_nothing);
  RUN_TEST(test_the_list_is_only_for_the_leaf_with_a_friend);
  RUN_TEST(test_the_mark_goes_round);
  RUN_TEST(test_the_mark_stays_on_its_game);
  RUN_TEST(test_a_mark_that_jumps_is_something_new);
  RUN_TEST(test_another_invitation_is_something_new);
  RUN_TEST(test_play_asks_for_patience_while_the_only_friend_plays);
  RUN_TEST(test_what_closes_the_list);
  RUN_TEST(test_i_ask_and_wait_for_all);
  RUN_TEST(test_a_tired_pet_asks_for_nothing);
  RUN_TEST(test_an_invitation);
  RUN_TEST(test_a_tired_pet_watches);
  RUN_TEST(test_the_names_of_those_i_wait_for);
  RUN_TEST(test_who_is_not_asked_stays_at_the_leaf);
  RUN_TEST(test_the_countdown_is_for_everybody);
  RUN_TEST(test_a_countdown_begins_with_three);
  RUN_TEST(test_no_maybe_later_over_my_own_game);
  RUN_TEST(test_the_last_second_of_the_countdown);
  RUN_TEST(test_maybe_later_for_all_who_were_asked);
  RUN_TEST(test_maybe_later_after_a_countdown);
  RUN_TEST(test_no_maybe_later_when_something_else_comes);
  RUN_TEST(test_maybe_later_when_the_host_is_deaf);
  RUN_TEST(test_no_word_about_a_leaf_that_i_left);
}
