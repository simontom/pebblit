// What a board remembers about the frames around it (Feature 7): who sent them, and which tables are near. Pure C++17.
#pragma once
#include <cstdint>
#include <cstring>
#include <utility>

#include "party_wire.h"
#include "time_math.h"

namespace pet {

constexpr uint8_t kRecent = 8;             // senders that are remembered
constexpr uint32_t kAwayMs = 2500;         // silent for longer: in the mist, and no longer audible
constexpr uint32_t kLostMs = 8000;         // silent for longer: let go
constexpr uint32_t kSeqMemoryMs = 600000;  // a frame counter is compared with one that is at most this old

inline bool sameMac(const uint8_t a[6], const uint8_t b[6]) { return std::memcmp(a, b, 6) == 0; }

// The last senders. Every valid frame passes it before any other rule, so a duplicate, a late frame or a replay
// never reaches the session.
class SenderList {
 public:
  // May this frame be used? `seats` (kWireSeats of them) is the table I keep or sit at: nobody on it is forgotten.
  bool accept(uint32_t now, uint32_t rxMs, const uint8_t mac[6], const FrameHeader& head, const SeatRecord* seats);
  // I was deaf for `gapMs`: nobody else was silent then.
  void moveUp(uint32_t now, uint32_t gapMs);
  // It said goodbye: none of its frames counts any more.
  void markGone(uint32_t nonce);
  bool gone(uint32_t nonce) const;
  bool audible(uint32_t now, uint32_t nonce) const;  // I hear it myself, whatever a host says about it
  uint8_t lossPercent(uint32_t nonce) const;  // from the gaps in its frame counter
  void noteSignal(uint32_t nonce, int8_t rssi);
  void noteHost(uint32_t nonce, uint32_t host);  // a guest speaks to that host
  uint32_t hostOf(uint32_t nonce) const;  // the last one; 0: none
  int8_t rssi(uint32_t nonce) const;  // of its last frame; 0: never heard

 private:
  struct Sender {
    uint8_t mac[6] = {};
    uint32_t nonce = 0;  // 0: a free place
    uint16_t seq = 0;    // of its newest frame
    bool gone = false;
    int8_t rssi = 0;
    uint32_t host = 0;
    uint32_t heard = 0;
    uint32_t received = 0, missed = 0;
  };
  const Sender* find(uint32_t nonce) const;
  Sender* find(uint32_t nonce) { return const_cast<Sender*>(std::as_const(*this).find(nonce)); }
  Sender* placeForNew(uint32_t now, const SeatRecord* seats);
  bool retireOldNonce(uint32_t now, const uint8_t mac[6]);

  Sender senders_[kRecent] = {};
};

constexpr uint8_t kLeavesMax = 4;
constexpr uint32_t kLobbyExpiryMs = 3000;  // a leaf is listed for that long after its last frame

// Which leaf: a table can have two hosts for a while. 0, 0: none.
struct LeafKey {
  uint32_t table = 0, host = 0;
  bool operator==(const LeafKey& other) const { return table == other.table && host == other.host; }
  bool operator!=(const LeafKey& other) const { return !(*this == other); }
};

// A board that restarted during a round and sits on another seat now. Its old one is kept for its points only, and goes
// to somebody who finds no other.
bool isSpare(const TableFrame& t, uint8_t seat);

// Who has a seat at a table, and how many seats nobody has.
class Seating {
 public:
  Seating() = default;
  explicit Seating(const TableFrame& t);
  uint8_t free() const { return free_; }
  uint8_t here() const;
  // Also one from before that board restarted or was lost: it gets that one again.
  bool has(const uint8_t mac[6]) const;
  bool isHere(const uint8_t mac[6]) const;  // its host heard that board just now
  bool fullFor(const uint8_t mac[6]) const { return free_ == 0 && !has(mac); }
  uint8_t missingFrom(const Seating& other) const;  // boards that are here and have no seat there

 private:
  uint8_t macs_[kPartyMax][6] = {};
  bool isHere_[kPartyMax] = {};
  uint8_t taken_ = 0, free_ = 0;
};

// A table near by, as its host last described it.
struct Leaf {
  uint32_t table = 0, host = 0;
  LeafKey key() const { return {table, host}; }
  uint8_t mac[6] = {};           // of the host
  PartyCard card;                // of the host
  uint8_t epoch = 0;
  uint8_t seats = 0;
  uint8_t guests = 0;  // that the host hears
  Seating seating;
  bool mine = false;  // one of the seats is
  bool full() const { return seating.free() == 0 && !mine; }  // for me
  bool otherVersion = false;  // one entry for all of them, and nothing else is known
  int8_t rssi = 0;
  uint32_t since = 0, heard = 0;  // its first and its last frame
};

// The list of leaves, most guests first.
class LeafList {
 public:
  void setMe(const uint8_t mac[6]) { std::memcpy(me_, mac, sizeof(me_)); }
  // `home` is the table I keep or sit at (0: none). Its hosts take the place of a stranger even with a weaker signal,
  // and never lose theirs to one.
  void note(uint32_t now, uint32_t rxMs, const uint8_t mac[6], int8_t rssi, const TableFrame& t, uint32_t home);
  void noteOtherVersion(uint32_t now, uint32_t rxMs, int8_t rssi, bool goodbye, uint32_t home);
  void expire(uint32_t now);
  void moveUp(uint32_t now, uint32_t gapMs);  // as SenderList::moveUp()
  uint8_t size() const { return count_; }
  const Leaf* at(uint8_t index) const { return index < count_ ? &leaves_[index] : nullptr; }
  const Leaf* find(uint32_t table, uint32_t host) const;
  // Its host went to another one without a word: that one lists it, and was heard later.
  bool deserted(const Leaf& leaf) const;
  // A host of `table` that I can hear, other than `host`.
  const Leaf* otherHost(uint32_t now, uint32_t table, uint32_t host) const {
    return otherHost(now, table, host, [](const Leaf&) { return true; });
  }
  // The first of them that `fits`.
  template <class Fits>
  const Leaf* otherHost(uint32_t now, uint32_t table, uint32_t host, Fits fits) const {
    for (uint8_t i = 0; i < count_; ++i) {
      const Leaf& leaf = leaves_[i];
      if (leaf.table == table && leaf.host != host && elapsed(now, leaf.heard) < kAwayMs && fits(leaf)) return &leaf;
    }
    return nullptr;
  }

 private:
  Leaf* entry(uint32_t table, uint32_t host) { return const_cast<Leaf*>(find(table, host)); }
  Leaf* placeForNew(int8_t rssi, uint32_t table, uint32_t home);
  void remove(const Leaf* leaf);
  void sortIn(Leaf* leaf);

  uint8_t me_[6] = {0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF};  // no board has that one
  Leaf leaves_[kLeavesMax] = {};
  uint8_t count_ = 0;
};

}  // namespace pet
