// One board in a game round, with what its player reads. As the host of FERN and PIP, or as a guest of FERN beside PIP.
#pragma once
#include "../pet_test_helpers.h"
#include "round_bench.h"
#include "round_show.h"

namespace bench {

using T = PartyText;
constexpr T kNo = kNoText;

struct ShowBench : RoundBench {
  explicit ShowBench(bool hosts, uint32_t at = 5000) : host(hosts) {
    now = origin = at;
    if (host) keep({kFern, kPip});
    else sit({kFern, kMe, kPip}, 7);
  }

  void step() override {
    RoundBench::step();
    show.step(now, party, round);
  }

  // --- the friends, whoever keeps the table

  uint8_t seatOfBoard(uint8_t board) const { return board == kPip ? 2 : host ? 1 : 0; }
  uint8_t mySeat() const { return host ? 0 : 1; }

  void friendSays(uint8_t board, RoundState state, uint8_t score = 0) {
    if (host) {
      says(board, state, score);
    } else {
      PartyLive& live = leaf.seats[seatOfBoard(board)].live;
      live.round = leaf.round;
      live.setRoundState(state);
      live.score = score;
      tell();
    }
    step();
  }
  void friendAsks(uint8_t board, Game game) {
    if (host) {
      proposes(board, game);
      lives[board].proposal = 0;
      step();
    } else {
      ++leaf.round;
      ++leaf.seed;
      leaf.game = game;
      leaf.proposer = seatOfBoard(board);
      tell(PartyPhase::Offer, kOfferMs);
    }
    expectPhase(PartyPhase::Offer);
    friendSays(board, RoundState::Ready);
  }
  void mark(Game game) {
    for (int i = 0; i < kGameCount && show.marked() != game; ++i) press(T::KeyDown);
    TEST_ASSERT_TRUE_MESSAGE(show.marked() == game, "no such game on the list");
  }
  // My Play! is on the table, as the host of the friends or as their guest.
  void iAsk(Game game) {
    TEST_ASSERT_TRUE(press(T::KeyPlay));
    mark(game);
    TEST_ASSERT_TRUE(press(T::KeyPlay));
    if (!host) {
      ++leaf.round;
      ++leaf.seed;
      leaf.game = game;
      leaf.proposer = 1;
      tell(PartyPhase::Offer, kOfferMs);
    }
    go(20);
    expectPhase(PartyPhase::Offer);
  }
  // Everybody has answered.
  void countDown(uint8_t players = 7) {  // of a guest; a host knows them
    if (!host) {
      leaf.players = players;
      tell(PartyPhase::Countdown, kCountdownMs);
    }
    go(20);
    expectPhase(PartyPhase::Countdown);
  }
  void begin() {
    go(kCountdownMs);
    if (!host) tell(PartyPhase::Playing, kRoundMs);
    expectPhase(PartyPhase::Playing);
  }
  // The game runs, and `me` is what I said to it.
  void playing(bool me, Game game = Game::Skip) {
    friendAsks(kFern, game);
    friendSays(kPip, RoundState::Ready);
    TEST_ASSERT_TRUE(round.answer(me));
    countDown(me ? 7 : 5);
    begin();
    friendSays(kFern, RoundState::Playing);
    friendSays(kPip, RoundState::Playing);
  }
  void results() {
    if (host) go(20);
    else tell(PartyPhase::Results, kResultsMs);
    expectPhase(PartyPhase::Results);
  }
  void backToTheLeaf() {
    if (host) TEST_ASSERT_TRUE(party.setPhase(now, PartyPhase::Gather, 0));
    else tell(PartyPhase::Gather, 0);
    step();
  }

  // --- the player

  bool press(T key, bool fit = true) { return show.press(now, key, party, round, fit); }
  PartyPage page() const { return show.page(now, party, round); }

  void expectPage(T strip, T line1, T line2, T left, T middle, T right) const {
    const PartyPage p = page();
    TEST_ASSERT_TRUE_MESSAGE(show.on(), "the leaf is on the screen");
    TEST_ASSERT_EQUAL_INT_MESSAGE(int(strip), int(p.strip), "strip");
    TEST_ASSERT_EQUAL_INT_MESSAGE(int(line1), int(p.line1), "line 1");
    TEST_ASSERT_EQUAL_INT_MESSAGE(int(line2), int(p.line2), "line 2");
    TEST_ASSERT_EQUAL_INT_MESSAGE(int(left), int(p.keys[0]), "LEFT");
    TEST_ASSERT_EQUAL_INT_MESSAGE(int(middle), int(p.keys[1]), "MIDDLE");
    TEST_ASSERT_EQUAL_INT_MESSAGE(int(right), int(p.keys[2]), "RIGHT");
  }
  void expectList() const { expectPage(T::AtTheLeaf, kNo, kNo, T::KeyUp, T::KeyPlay, T::KeyDown); }
  void expectLeaf() const { TEST_ASSERT_FALSE_MESSAGE(show.on(), "not back at the leaf"); }
  // The box as the player reads it.
  void expectWords(const char* words) const {
    const PartyPage p = page();
    TEST_ASSERT_TRUE_MESSAGE(p.line1 != kNo, words);
    char line[40];
    partyText(p.line1, p.args(), line, sizeof(line));
    TEST_ASSERT_EQUAL_STRING(words, line);
  }
  void expectNotice(T notice) {
    TEST_ASSERT_EQUAL_INT_MESSAGE(int(notice), int(show.takeNotice()), "notice");
    TEST_ASSERT_EQUAL_INT_MESSAGE(int(kNo), int(show.takeNotice()), "said twice");
  }

  RoundShow show;
  const bool host;
};

// The card with the results.
inline void expectResults(const ShowBench& b, T verdict) {
  TEST_ASSERT_TRUE(b.show.cardUp());
  b.expectPage(kNo, T::Together, verdict, T::KeyAgain, T::KeyLeaf, kNo);
}

}  // namespace bench
