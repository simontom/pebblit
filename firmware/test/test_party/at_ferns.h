// A whole visit on one board: I sit at the leaf of FERN beside PIP, and the test writes every frame that she sends.
#pragma once
#include <vector>

#include "friends_scene.h"
#include "party_bench.h"

namespace scene {

using bench::kFern;
using bench::kMe;
using bench::kOlga;
using bench::kPip;

// The frames that wait for me, and what I said last.
class Post final : public IVisitRadio {
 public:
  bool start() override { return on_ = true; }
  bool on() const override { return on_; }
  RadioState poll(uint32_t) override { return RadioState::Ready; }
  void stop() override { on_ = false; }
  PartyIdentity comeOut(uint32_t) override { return bench::Bench::identity(); }
  void deliver(uint32_t now, Party& party) override {
    for (const AirFrame& f : waiting_) party.onFrame(now, f.rxMs, f.mac, f.rssi, f.data, f.len);
    waiting_.clear();
  }
  void send(const uint8_t* data, size_t len) override {
    TableFrame t;
    SeatFrame s;
    if (decode(data, len, bench::Mac(kMe).bytes, t, s) == FrameKind::Seat) said = s;
  }
  void bring(uint32_t now, uint8_t board, TableFrame frame) {
    frame.head.seq = ++seq_;
    AirFrame out = {};
    out.len = uint8_t(encode(frame, out.data, sizeof(out.data)));
    std::copy_n(bench::Mac(board).bytes, sizeof(out.mac), out.mac);
    out.rssi = -50;
    out.rxMs = now;
    waiting_.push_back(out);
  }

  SeatFrame said;

 private:
  std::vector<AirFrame> waiting_;
  uint16_t seq_ = 0;
  bool on_ = false;
};

struct AtFerns {
  AtFerns() {
    leaf = bench::tableOf({kFern, kMe, kPip});
    leaf.gamesRev = kRev;
    for (int i = 0; i < 3; ++i) leaf.seats[i].card.games = 0x7F;
    visit.open(now, kRev);
    TableFrame free = leaf;
    free.seats[1] = {};
    go(kLoopMs);
    post.bring(now, kFern, free);
    go(kLoopMs);
    press(T::KeyJoin);
    go(kLoopMs);
    sits = true;
    go(200);
    TEST_ASSERT_EQUAL_UINT8(1, visit.party().mySeat());
  }

  void go(uint32_t ms) {
    for (uint32_t i = 0; i < ms; i += kLoopMs) {
      now += kLoopMs;
      if (sits && now % 200 == 0) tell();
      visit.step(now);
      if (board.leafShown()) visit.drawn();
    }
  }
  void tell() {
    const uint32_t left = timeReached(now, end) ? 0 : end - now;
    leaf.left10ms = leaf.phase == PartyPhase::Gather ? kNoLimit : uint16_t(left / 10);
    if (leaf.seats[1].nonce == bench::kMyNonce) leaf.seats[1].live = post.said.live;  // as she heard me last
    post.bring(now, kFern, leaf);
  }
  // She says it now, and I act on it.
  void hear() {
    tell();
    go(kLoopMs);
  }
  void phase(PartyPhase next, uint32_t ms) {
    leaf.phase = next;
    end = now + ms;
    hear();
  }
  void course(Course next, uint32_t ms) {
    leaf.course = next;
    phase(PartyPhase::Supper, ms);
  }
  // A whole supper, up to its card.
  void supper(uint32_t ms) {
    ++leaf.supper;
    course(Course::Bring, ms);
    go(ms);
    course(Course::Card, 6000);
  }
  void press(T label) {
    pressKey(visit, now, label, [this] { go(kLoopMs); });
  }
  // FERN asks for this game, all say yes, and it counts down.
  void countdown(Game game) {
    ++leaf.round;
    leaf.seed = 0x5EED;
    leaf.game = game;
    leaf.proposer = 0;
    phase(PartyPhase::Offer, kOfferMs);
    press(T::KeyPlayToo);
    go(100);
    leaf.players = 7;
    phase(PartyPhase::Countdown, kCountdownMs);
  }
  void playing(Game game = Game::Skip) {
    countdown(game);
    go(kCountdownMs);
    phase(PartyPhase::Playing, kRoundMs);
    TEST_ASSERT_TRUE(visit.playing());
  }

  uint32_t now = 5000, end = 0;  // of the phase
  Post post;
  Board board;
  FriendVisit visit{post, board};
  TableFrame leaf;
  bool sits = false;
};

}  // namespace scene
