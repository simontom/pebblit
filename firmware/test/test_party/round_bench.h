// One board in a game round. The test plays everybody around it, frame by frame.
#pragma once
#include <unity.h>

#include "party_bench.h"
#include "party_round.h"

namespace bench {

constexpr uint8_t kAllGames = 0x7F, kRev = 3;
constexpr uint32_t kSeed = 0x5EED;

struct Start {
  Game game = Game::Leaves;
  uint32_t seed = 0, at = 0;
  bool slowDance = false;
};

struct RoundBench : Bench {
  RoundBench() {
    for (uint8_t board = 0; board < 8; ++board) {
      cards[board] = cardOf(board);
      cards[board].games = kAllGames;
      revs[board] = kRev;
    }
    party.setGamesRev(kRev);
    party.setCard(cards[kMe]);
  }

  // Everybody around me speaks every 100 ms, and says the same until the test changes it.
  void go(uint32_t ms) {
    for (const uint32_t end = now + ms; now != end;) {
      now += 10;
      if ((now - origin) % 100 == 0) hearAll();
      step();
    }
  }
  virtual void step() {
    party.step(now);
    round.step(now);
    Start s;
    if (!round.takeStart(s.game, s.seed, s.at, s.slowDance)) return;
    Start second;
    TEST_ASSERT_FALSE(round.takeStart(second.game, second.seed, second.at, second.slowDance));
    start = s;
    startedAt = now;
    ++starts;
  }
  void hearAll() {
    if (guest) return tell();
    for (uint8_t board = kFern; board < 8; ++board) {
      if (here[board]) speak(board);
    }
  }

  // --- I keep the table, and friends sit on the seats from 1 on

  void keep(std::initializer_list<uint8_t> friends) {
    party.setLeaf(now);
    for (uint8_t board : friends) {
      here[board] = true;
      speak(board, SeatWant::Knock);
    }
    go(200);
  }
  void speak(uint8_t board, SeatWant want = SeatWant::Sit) {
    SeatFrame s = seatOf(board, want, kMyNonce, party.table().head.table);
    s.card = cards[board];
    s.gamesRev = revs[board];
    s.live = lives[board];
    hear(board, s);
  }
  void says(uint8_t board, RoundState state, uint8_t score = 0) {
    PartyLive& live = lives[board];
    live.round = party.table().round;
    live.setRoundState(state);
    live.score = score;
    live.proposal = 0;
    speak(board);
  }
  void proposes(uint8_t board, Game game) {
    says(board, RoundState::None);
    lives[board].proposal = uint8_t(uint8_t(game) + 1);
    speak(board);
  }
  void goesHome(uint8_t board) {
    speak(board, SeatWant::Leave);
    here[board] = false;
  }

  // I ask for a game and every friend says yes: the countdown begins.
  void countdown(std::initializer_list<uint8_t> friends, Game game = Game::Skip) {
    keep(friends);
    TEST_ASSERT_TRUE(round.propose(now, game));
    go(30);
    for (uint8_t board : friends) says(board, RoundState::Ready);
    go(30);
    expectPhase(PartyPhase::Countdown);
  }
  // And then the game itself.
  void play(std::initializer_list<uint8_t> friends, Game game = Game::Skip) {
    countdown(friends, game);
    go(kCountdownMs);
    expectPhase(PartyPhase::Playing);
    for (uint8_t board : friends) says(board, RoundState::Playing);
    TEST_ASSERT_EQUAL_UINT32(1, starts);
  }

  // --- I sit at the table of FERN

  void sit(std::initializer_list<uint8_t> boards, uint8_t number) {
    leaf = tableOf(boards);
    leaf.gamesRev = kRev;
    leaf.round = number;
    leaf.seed = kSeed;
    leaf.game = Game::Skip;
    for (SeatRecord& record : leaf.seats) record.card.games = record.state == SeatState::Empty ? uint8_t(0) : kAllGames;
    sitWithFern(leaf);
    guest = true;
    go(100);
  }
  void tell() {
    const uint32_t left = timeReached(now, leafEnd) ? 0 : leafEnd - now;
    leaf.left10ms = leaf.phase == PartyPhase::Gather ? kNoLimit : uint16_t(left / 10);
    if (party.mySeat() != kNoSeat && leaf.seats[party.mySeat()].state == SeatState::Here) {
      leaf.seats[party.mySeat()].live = seat.live;  // as it heard me last
    }
    hear(kFern, leaf);
  }
  void tell(PartyPhase phase, uint32_t ms) {
    leaf.phase = phase;
    leafEnd = now + ms;
    tell();
    step();
  }
  // FERN offers a round, I say yes, and it counts down to the start.
  void accept(uint8_t players) {
    ++leaf.round;
    ++leaf.seed;
    tell(PartyPhase::Offer, kOfferMs);
    TEST_ASSERT_TRUE(round.answer(true));
    go(100);
    leaf.players = players;
    tell(PartyPhase::Countdown, kCountdownMs);
  }

  PartyLive& mine() { return party.live(); }
  void expectPhase(PartyPhase phase) const { TEST_ASSERT_EQUAL_INT(int(phase), int(party.table().phase)); }
  void expectMine(RoundState state) { TEST_ASSERT_EQUAL_INT(int(state), int(mine().roundState())); }

  PartyRound round{party};
  uint32_t starts = 0, startedAt = 0;
  Start start;  // the last one

  bool here[8] = {};
  PartyCard cards[8];
  uint8_t revs[8] = {};
  PartyLive lives[8];

  uint32_t origin = 0;  // of the beacons around me
  bool guest = false;
  TableFrame leaf;  // of FERN
  uint32_t leafEnd = 0;
};

}  // namespace bench
