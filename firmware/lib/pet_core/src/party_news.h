// What the player is told about the friends at the leaf (Feature 7). Pure C++17.
#pragma once
#include <cstdint>

#include "party_lists.h"
#include "party_wire.h"

namespace pet {

enum class PartyEventKind : uint8_t {
  Joined,
  Left,  // said goodbye
  Mist,  // silent for a moment
  Back,
  Lost,     // silent for good
  Grew,
  NewHost,  // this friend keeps the leaf now
  YouHost,
  LeafFull,  // the three ends of a knock, with the name of the host
  NoAnswer,
  LostSight,
};

struct PartyEvent {
  PartyEventKind kind;
  char name[kCardNameLen + 1];  // of the friend it is about, "" when unnamed: then `stage` tells the form
  Stage stage;
  LeafKey leaf;  // that I knocked at, when it is about that
};

constexpr uint8_t kNewsMax = 8;  // events that wait for the screen; then the oldest is dropped

// Compares the table with what it was a moment ago, whoever keeps it. A friend is known by its MAC: a board that
// restarts, or gets another seat, is still the same friend.
class PartyNews {
 public:
  void clear() { count_ = 0; }
  void tell(PartyEventKind kind, const PartyCard& who, const LeafKey& leaf = {});
  bool poll(PartyEvent& event);  // false: no news

  const uint8_t* lastHost() const { return host_; }  // the MAC of who kept the table at the last compare()
  void begin(const TableFrame& t);  // I am new at this table: what I find there is no news
  // `me` is my MAC: I am no news to myself. `rival`: lastHost() may have gone to another host.
  void compare(uint32_t now, const TableFrame& t, const uint8_t me[6], const SenderList& senders, bool rival);

 private:
  void remember(const TableFrame& t);
  void compareSeat(const SeatRecord& before, const SeatRecord& after);
  void noteVanished(uint32_t now, uint8_t seat, bool newHost, const SenderList& senders, bool rival);
  void lookForMissing(uint32_t now, const TableFrame& t, const SenderList& senders);

  PartyEvent events_[kNewsMax] = {};
  uint8_t first_ = 0, count_ = 0;
  SeatRecord seats_[kPartyMax] = {};
  uint8_t host_[6] = {};
  // Friends that vanished with their host. They may sit down at the new one in a moment, and then it is no news.
  SeatRecord missing_[kPartyMax] = {};
  uint32_t missingSince_[kPartyMax] = {};
};

}  // namespace pet
