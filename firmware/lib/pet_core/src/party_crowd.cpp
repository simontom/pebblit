#include "party_crowd.h"

#include <algorithm>
#include <cstring>

namespace pet {
namespace {

struct Mac {
  uint8_t bytes[6];
};
constexpr uint8_t kSkill[kCrowdMax] = {60, 40, 75};  // different, or they would play alike
constexpr Mac macOf(uint8_t who) { return {{2, 'P', 'b', 'G', 0, who}}; }  // 2: no maker's address

// A leaf that only beacons. Its pets are nobody that the player meets: they never answer.
struct ExtraLeaf {
  const char* host;
  uint8_t pets;
};
constexpr ExtraLeaf kExtra[kExtraLeaves] = {{"PIP", 3}, {"REED", 2}, {"HAZEL", 1}, {"TARN", 2}};
constexpr uint8_t kExtraMac = 16;  // of the first of them; kPartyMax for each leaf
constexpr int8_t kExtraRssi = -70;  // farther away than the friends, so that these always find a place in the list
constexpr uint32_t kExtraTable = 0x1EAF0000, kExtraNonce = 0x1EAF1000;

SeatRecord extraPet(uint8_t leaf, uint8_t seat) {
  const uint8_t number = uint8_t(kExtraMac + leaf * kPartyMax + seat);
  SeatRecord pet;
  pet.state = SeatState::Here;
  std::memcpy(pet.mac, macOf(number).bytes, sizeof(pet.mac));
  pet.nonce = kExtraNonce + number;
  pet.card = friendCard(seat);
  if (seat == 0) std::strncpy(pet.card.name, kExtra[leaf].host, kCardNameLen);
  return pet;
}

}  // namespace

bool isVirtualFriend(const uint8_t mac[6]) {
  const Mac any = macOf(0);
  return std::memcmp(mac, any.bytes, sizeof(any.bytes) - 1) == 0;  // all but the last byte, its number
}

PartyCrowd::PartyCrowd(uint8_t friends, uint8_t lossPercent, uint32_t seed)
    : size_(friends < kCrowdMax ? friends : kCrowdMax),
      lossPercent_(lossPercent),
      rng_(seed),
      air_(packets_, kPackets, seed) {
  AirQuality quality;
  quality.lossPercent = lossPercent_;
  air_.setQuality(quality);
  for (uint8_t i = 0; i < size_; ++i) renew(i, {friendCard(i), false, false, true, kSkill[i]});
  for (uint8_t nobody = uint8_t(size_ + 1); nobody < kAirBoards; ++nobody) {
    for (uint8_t from = 0; from <= size_; ++from) air_.cut(from, nobody, true);  // who never listens keeps the packets
  }
}

// Nobody steps a friend between two visits, for weeks perhaps, so its old session has no idea what time it is.
PartyFriend& PartyCrowd::renew(uint8_t index, const Look& look) {
  PartyFriend& f = friends_[index].emplace(air_.port(uint8_t(index + 1)));
  f.setCard(look.card);
  f.setOldVersion(look.oldVersion);
  f.setOtherRules(look.otherRules);
  f.setPlaysAlong(look.playsAlong);
  f.setSkill(look.skill);
  f.setGamesRev(gamesRev_);
  f.setsLeaf(index == 0);
  return f;
}

void PartyCrowd::open(uint32_t now, const uint8_t playerMac[6]) {
  leaves_ = nextLeaf_ = 0;
  beaconAt_ = now;
  air_.setBoard(kPlayer, playerMac);
  air_.advance(now);
  AirFrame old;
  for (uint8_t i = 0; i <= size_; ++i) {
    while (air_.receive(i, old)) {}  // of the last visit
  }
  for (uint8_t i = 0; i < size_; ++i) {
    PartyIdentity id = {};
    std::memcpy(id.mac, macOf(i).bytes, sizeof(id.mac));
    id.nonce = rng_.next() | 1u;  // never 0
    id.seed = rng_.next();
    air_.setBoard(uint8_t(i + 1), id.mac);
    const PartyFriend& f = *friends_[i];
    const Look look = {f.card(), f.oldVersion(), f.otherRules(), f.playsAlong(), f.skill()};
    renew(i, look).open(now, id, look.card);
  }
}

void PartyCrowd::step(uint32_t now) {
  if (timeReached(now, beaconAt_)) {
    beaconAt_ = now + kSendMs;
    nextLeaf_ = 0;
  }
  air_.advance(now);
  AirFrame f;
  for (uint8_t i = 0; i < size_; ++i) {
    while (air_.receive(uint8_t(i + 1), f)) friends_[i]->onFrame(now, f.rxMs, f.mac, f.rssi, f.data, f.len);
    friends_[i]->step(now);
  }
}

bool PartyCrowd::receive(uint32_t now, AirFrame& out) {
  if (air_.receive(kPlayer, out)) return true;
  while (nextLeaf_ < leaves_) {
    beacon(now, nextLeaf_++, out);
    if (rng_.below(100) >= lossPercent_) return true;
  }
  return false;
}

PartyFriend* PartyCrowd::who(uint8_t number) {
  return number >= 1 && number <= size_ ? &*friends_[number - 1] : nullptr;
}

void PartyCrowd::setLeaves(uint8_t count, bool full) {
  leaves_ = nextLeaf_ = std::min(count, kExtraLeaves);
  leavesFull_ = full;
}

void PartyCrowd::beacon(uint32_t now, uint8_t leaf, AirFrame& out) {
  TableFrame t;
  const uint8_t pets = leavesFull_ ? kPartyMax : kExtra[leaf].pets;
  for (uint8_t i = 0; i < pets; ++i) t.seats[i] = extraPet(leaf, i);
  t.head = {++leafSeq_[leaf], kExtraTable + leaf, t.seats[0].nonce};
  t.guestsHeard = uint8_t(pets - 1);
  std::memcpy(out.mac, t.seats[0].mac, sizeof(out.mac));
  out.len = uint8_t(encode(t, out.data, sizeof(out.data)));
  out.rssi = kExtraRssi;
  out.rxMs = now;
}

PartyFriend* PartyCrowd::friendWith(const uint8_t mac[6]) {
  for (uint8_t i = 0; i < size_; ++i) {
    if (sameMac(mac, macOf(i).bytes)) return &*friends_[i];
  }
  return nullptr;
}

PartyFriend* PartyCrowd::hostOf(const Party& player) {
  const TableFrame& t = player.table();
  if (player.mySeat() != kNoSeat) return friendWith(t.seats[t.hostSeat].mac);
  for (uint8_t i = 0; const Leaf* leaf = player.leaves().at(i); ++i) {
    if (PartyFriend* host = friendWith(leaf->mac)) return host;
  }
  return nullptr;
}

bool PartyCrowd::hostGone(uint32_t now, const Party& player) {
  PartyFriend* host = hostOf(player);
  if (host != nullptr) host->mute(now, kHostGoneMs);
  return host != nullptr;
}

}  // namespace pet
