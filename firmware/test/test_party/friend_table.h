// Friends without a player around one leaf, each on a board of its own.
#pragma once
#include <unity.h>

#include <cstring>
#include <optional>

#include "party_air.h"
#include "party_bench.h"
#include "party_friend.h"

namespace bench {

inline AirPacket g_friendPackets[64];  // static: the loop stack of the board is small

class FriendTable {
 public:
  explicit FriendTable(uint8_t friends, uint32_t seed, uint8_t lossPercent = 0)
      : friends_(friends), air_(g_friendPackets, 64, seed) {
    air_.setQuality({lossPercent, 20, 100, 50});
    for (uint8_t i = 0; i < friends_; ++i) {
      air_.setBoard(i, Mac(uint8_t(i + 1)).bytes);
      PartyIdentity me = {};
      std::memcpy(me.mac, Mac(uint8_t(i + 1)).bytes, sizeof(me.mac));
      me.nonce = 1000 * seed + i + 1;
      me.seed = 77 * seed + i;
      friend_[i].emplace(air_.port(i));
      friend_[i]->setGamesRev(1);
      friend_[i]->open(now, me, friendCard(i));
    }
    friend_[0]->setsLeaf(true);
    until(20000, [this] {
      for (uint8_t i = 0; i < friends_; ++i) {
        if (!friend_[i]->round().mayPropose() || friend_[i]->party().hereCount() != friends_) return false;
      }
      return true;
    });
  }

  PartyFriend& at(uint8_t i) { return *friend_[i]; }
  PartyRound& round(uint8_t i) { return friend_[i]->round(); }
  PartyPhase phase() const { return friend_[0]->party().table().phase; }  // as its host has it

  void tick() {
    now += 20;
    air_.advance(now);
    AirFrame f = {};
    for (uint8_t i = 0; i < friends_; ++i) {
      while (air_.receive(i, f)) friend_[i]->onFrame(now, f.rxMs, f.mac, f.rssi, f.data, f.len);
      friend_[i]->step(now);
    }
  }
  // Milliseconds until `done()`. After each loop the friends play their games.
  template <class Done, class Play>
  uint32_t until(uint32_t limitMs, Done done, Play play) {
    const uint32_t since = now;
    while (!done()) {
      TEST_ASSERT_TRUE_MESSAGE(now - since < limitMs, "it never happens");
      tick();
      play();
    }
    return now - since;
  }
  template <class Done>
  uint32_t until(uint32_t limitMs, Done done) {
    return until(limitMs, done, [] {});
  }
  uint32_t untilPhase(PartyPhase wanted, uint32_t limitMs) {
    return until(limitMs, [this, wanted] { return phase() == wanted; });
  }

  uint32_t now = 0xFFFFF000u;  // wraps after 4 s

 private:
  uint8_t friends_;
  FakeAir air_;
  std::optional<PartyFriend> friend_[kAirBoards];
};

}  // namespace bench
