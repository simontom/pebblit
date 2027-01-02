#include "party_lists.h"

#include <algorithm>

namespace pet {
namespace {

bool atTable(const SeatRecord* seats, uint32_t nonce) {
  return std::any_of(seats, seats + kWireSeats,
                     [nonce](const SeatRecord& seat) { return seat.state != SeatState::Empty && seat.nonce == nonce; });
}

}  // namespace

const SenderList::Sender* SenderList::find(uint32_t nonce) const {
  for (const Sender& sender : senders_) {
    if (sender.nonce == nonce) return &sender;
  }
  return nullptr;
}

void SenderList::moveUp(uint32_t now, uint32_t gapMs) {
  for (Sender& sender : senders_) sender.heard = movedUp(now, sender.heard, gapMs);
}

void SenderList::markGone(uint32_t nonce) {
  if (Sender* sender = find(nonce)) sender->gone = true;
}

bool SenderList::gone(uint32_t nonce) const {
  const Sender* sender = find(nonce);
  return sender != nullptr && sender->gone;
}

bool SenderList::audible(uint32_t now, uint32_t nonce) const {
  const Sender* sender = find(nonce);
  return sender != nullptr && !sender->gone && elapsed(now, sender->heard) < kAwayMs;
}

uint8_t SenderList::lossPercent(uint32_t nonce) const {
  const Sender* sender = find(nonce);
  return sender == nullptr ? 0 : uint8_t(uint64_t(sender->missed) * 100u / (sender->missed + sender->received));
}

void SenderList::noteSignal(uint32_t nonce, int8_t rssi) {
  if (Sender* sender = find(nonce)) sender->rssi = rssi;
}

int8_t SenderList::rssi(uint32_t nonce) const {
  const Sender* sender = find(nonce);
  return sender == nullptr ? int8_t(0) : sender->rssi;
}

void SenderList::noteHost(uint32_t nonce, uint32_t host) {
  if (Sender* sender = find(nonce)) sender->host = host;
}

uint32_t SenderList::hostOf(uint32_t nonce) const {
  const Sender* sender = find(nonce);
  return sender == nullptr ? 0 : sender->host;
}

// A board shows up with a new nonce. False while the old one was still heard just now.
bool SenderList::retireOldNonce(uint32_t now, const uint8_t mac[6]) {
  for (Sender& sender : senders_) {
    if (sender.nonce == 0 || sender.gone || !sameMac(sender.mac, mac)) continue;
    if (elapsed(now, sender.heard) < kAwayMs) return false;
    sender.gone = true;
  }
  return true;
}

// A free place, or that of the stranger heard longest ago.
SenderList::Sender* SenderList::placeForNew(uint32_t now, const SeatRecord* seats) {
  if (Sender* free = find(0)) return free;
  Sender* oldest = nullptr;
  for (Sender& sender : senders_) {
    if (atTable(seats, sender.nonce)) continue;
    if (oldest == nullptr || elapsed(now, sender.heard) > elapsed(now, oldest->heard)) oldest = &sender;
  }
  return oldest;
}

bool SenderList::accept(uint32_t now, uint32_t rxMs, const uint8_t mac[6], const FrameHeader& head,
                        const SeatRecord* seats) {
  Sender* sender = find(head.from);
  if (sender != nullptr) {
    if (sender->gone || !sameMac(sender->mac, mac)) return false;
    if (elapsed(now, sender->heard) < kSeqMemoryMs) {
      const int ahead = int16_t(head.seq - sender->seq);
      if (ahead <= 0) return false;
      sender->missed += uint32_t(ahead - 1);
    }
  } else {
    if (!retireOldNonce(now, mac)) return false;
    sender = placeForNew(now, seats);
    if (sender == nullptr) return false;
    *sender = {};
    std::memcpy(sender->mac, mac, sizeof(sender->mac));
    sender->nonce = head.from;
    sender->heard = rxMs;
  }
  sender->seq = head.seq;
  sender->heard = laterOf(rxMs, sender->heard);  // after moveUp() a frame from before my deafness may still wait
  ++sender->received;
  return true;
}

bool isSpare(const TableFrame& t, uint8_t seat) {
  const SeatRecord& held = t.seats[seat];
  return held.state == SeatState::Held && std::any_of(t.seats, t.seats + t.seatCount, [&held](const SeatRecord& other) {
    return present(other) && sameMac(other.mac, held.mac);
  });
}

Seating::Seating(const TableFrame& t) {
  for (uint8_t i = 0; i < std::min(t.seatCount, kPartyMax); ++i) {
    const SeatRecord& seat = t.seats[i];
    if (seat.state == SeatState::Empty || isSpare(t, i)) {
      ++free_;
      continue;
    }
    isHere_[taken_] = seat.state == SeatState::Here;
    std::memcpy(macs_[taken_++], seat.mac, sizeof(macs_[0]));
  }
}

uint8_t Seating::here() const { return uint8_t(std::count(isHere_, isHere_ + taken_, true)); }

bool Seating::has(const uint8_t mac[6]) const {
  return std::any_of(macs_, macs_ + taken_, [mac](const uint8_t(&other)[6]) { return sameMac(other, mac); });
}

bool Seating::isHere(const uint8_t mac[6]) const {
  for (uint8_t i = 0; i < taken_; ++i) {
    if (isHere_[i] && sameMac(macs_[i], mac)) return true;
  }
  return false;
}

uint8_t Seating::missingFrom(const Seating& other) const {
  uint8_t missing = 0;
  for (uint8_t i = 0; i < taken_; ++i) {
    if (isHere_[i] && !other.has(macs_[i])) ++missing;
  }
  return missing;
}

const Leaf* LeafList::find(uint32_t table, uint32_t host) const {
  const Leaf* const end = leaves_ + count_;
  const Leaf* const leaf =
      std::find_if(leaves_, end, [=](const Leaf& l) { return l.table == table && l.host == host; });
  return leaf == end ? nullptr : leaf;
}

bool LeafList::deserted(const Leaf& leaf) const {
  return std::any_of(leaves_, leaves_ + count_, [&leaf](const Leaf& other) {
    return other.table == leaf.table && other.host != leaf.host && elapsed(other.heard, leaf.heard) > 0 &&
           other.seating.isHere(leaf.mac);
  });
}

void LeafList::remove(const Leaf* leaf) {
  std::copy(leaves_ + (leaf - leaves_) + 1, leaves_ + count_, leaves_ + (leaf - leaves_));
  --count_;
}

// Moves a leaf that is new or has another number of guests to its place. Equals keep their order: the list stands
// still under the player's finger.
void LeafList::sortIn(Leaf* leaf) {
  const auto before = [](const Leaf& a, const Leaf& b) {
    return a.otherVersion != b.otherVersion ? b.otherVersion : a.guests > b.guests;
  };
  for (; leaf > leaves_ && before(*leaf, leaf[-1]); --leaf) std::swap(leaf[-1], *leaf);
  for (; leaf + 1 < leaves_ + count_ && before(leaf[1], *leaf); ++leaf) std::swap(leaf[1], *leaf);
}

void LeafList::expire(uint32_t now) {
  for (uint8_t i = count_; i-- > 0;) {
    if (elapsed(now, leaves_[i].heard) >= kLobbyExpiryMs) remove(&leaves_[i]);
  }
}

void LeafList::moveUp(uint32_t now, uint32_t gapMs) {
  for (Leaf& leaf : leaves_) {
    leaf.since = movedUp(now, leaf.since, gapMs);
    leaf.heard = movedUp(now, leaf.heard, gapMs);
  }
}

// A new entry at the end of the list. When it is full a stronger signal takes the place of the weakest stranger.
Leaf* LeafList::placeForNew(int8_t rssi, uint32_t table, uint32_t home) {
  if (count_ == kLeavesMax) {
    const auto mine = [home](uint32_t id) { return home != 0 && id == home; };
    Leaf* weakest = nullptr;
    for (Leaf& leaf : leaves_) {
      if (!mine(leaf.table) && (weakest == nullptr || leaf.rssi < weakest->rssi)) weakest = &leaf;
    }
    if (weakest == nullptr || (!mine(table) && weakest->rssi >= rssi)) return nullptr;
    remove(weakest);
  }
  Leaf* const place = &leaves_[count_++];
  *place = {};
  return place;
}

void LeafList::note(uint32_t now, uint32_t rxMs, const uint8_t mac[6], int8_t rssi, const TableFrame& t,
                    uint32_t home) {
  expire(now);
  Leaf* leaf = entry(t.head.table, t.head.from);
  if (t.goodbye) {
    if (leaf != nullptr) remove(leaf);
    return;
  }
  if (leaf == nullptr) {
    leaf = placeForNew(rssi, t.head.table, home);
    if (leaf == nullptr) return;
    leaf->since = leaf->heard = rxMs;
  }
  leaf->table = t.head.table;
  leaf->host = t.head.from;
  std::memcpy(leaf->mac, mac, sizeof(leaf->mac));
  leaf->rssi = rssi;
  leaf->heard = laterOf(rxMs, leaf->heard);
  leaf->card = t.seats[t.hostSeat].card;
  leaf->epoch = t.epoch;
  leaf->seats = t.seatCount;
  leaf->guests = t.guestsHeard;
  leaf->seating = Seating(t);
  leaf->mine = leaf->seating.has(me_);
  sortIn(leaf);
}

// Its key is 0, 0: no table has that.
void LeafList::noteOtherVersion(uint32_t now, uint32_t rxMs, int8_t rssi, bool goodbye, uint32_t home) {
  expire(now);
  Leaf* leaf = entry(0, 0);
  if (goodbye) {
    if (leaf != nullptr) remove(leaf);
    return;
  }
  if (leaf == nullptr) {
    leaf = placeForNew(rssi, 0, home);
    if (leaf == nullptr) return;
    leaf->heard = rxMs;
  }
  leaf->otherVersion = true;
  leaf->rssi = rssi;
  leaf->heard = laterOf(rxMs, leaf->heard);
}

}  // namespace pet
