// The virtual friends of the console (Feature 7, `party sim`): up to three of them and the air between them and the
// player, so that one board alone can have a whole party on its screen. It also makes the leaves of `party table`,
// which only beacon. Pure C++17, and nothing is allocated: whoever makes a crowd pays for all of it at once.
//
//   crowd.open(now, myMac);           // when the player's visit opens; its session sends into crowd.air()
//   each loop: crowd.step(now), then the player takes its frames from crowd.receive()
#pragma once
#include <cstdint>
#include <optional>

#include "party_air.h"
#include "party_friend.h"

namespace pet {

constexpr uint8_t kCrowdMax = kPartyMax - 1;
constexpr uint8_t kExtraLeaves = 4;          // as many as the list of leaves shows
bool isVirtualFriend(const uint8_t mac[6]);  // also of one that another crowd made
constexpr uint32_t kHostGoneMs = 15000;      // silent for longer than the last in line waits before it takes over

class PartyCrowd {
 public:
  PartyCrowd(uint8_t friends, uint8_t lossPercent, uint32_t seed);
  PartyCrowd(const PartyCrowd&) = delete;  // the friends speak through its air
  PartyCrowd& operator=(const PartyCrowd&) = delete;

  // A new visit: they all come out, also one that was sent home. The console's changes to them stay.
  void open(uint32_t now, const uint8_t playerMac[6]);
  void step(uint32_t now);
  IPartyAir& air() { return air_.port(kPlayer); }  // what the player sends into
  bool receive(uint32_t now, AirFrame& out);       // what the player hears; false: nothing is waiting

  uint8_t size() const { return size_; }
  uint8_t lossPercent() const { return lossPercent_; }
  uint32_t dropped() const { return air_.overrun(); }  // frames lost for lack of memory: there should be none
  PartyFriend* who(uint8_t number);                   // 1 to size(); nullptr: there is none
  void setGamesRev(uint8_t rev) { gamesRev_ = rev; }  // the rules of the games on this board, from the next visit on

  void setLeaves(uint8_t count, bool full);  // until the next visit. Only the player hears them
  PartyFriend* hostOf(const Party& player);  // the friend whose leaf the player sits at or sees; nullptr: none
  bool hostGone(uint32_t now, const Party& player);  // it falls silent for a while; false: there is none

 private:
  static constexpr uint8_t kPlayer = 0;  // board number in the air; the friends follow
  static constexpr size_t kPackets = 8;  // each board says at most one thing per loop, and all is heard in the next

  struct Look {
    PartyCard card;
    bool oldVersion = false, otherRules = false;
    bool playsAlong = true;
    uint8_t skill = 50;
  };
  PartyFriend& renew(uint8_t index, const Look& look);
  PartyFriend* friendWith(const uint8_t mac[6]);
  void beacon(uint32_t now, uint8_t leaf, AirFrame& out);

  uint8_t size_, lossPercent_;
  uint8_t gamesRev_ = 0;
  Pcg32 rng_;
  AirPacket packets_[kPackets] = {};
  FakeAir air_;
  std::optional<PartyFriend> friends_[kCrowdMax];  // new ones for each visit

  uint8_t leaves_ = 0, nextLeaf_ = 0;  // how many extra leaves there are, and which speaks next; as many: none now
  bool leavesFull_ = false;
  uint32_t beaconAt_ = 0;
  uint16_t leafSeq_[kExtraLeaves] = {};
};

}  // namespace pet
