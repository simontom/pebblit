#include "party_news.h"

#include <algorithm>
#include <iterator>

namespace pet {
namespace {

bool present(const SeatRecord& seat) { return seat.state == SeatState::Here || seat.state == SeatState::Away; }

const SeatRecord* findPet(const SeatRecord* seats, const uint8_t mac[6]) {
  const SeatRecord* const end = seats + kPartyMax;
  const SeatRecord* const seat =
      std::find_if(seats, end, [mac](const SeatRecord& s) { return present(s) && sameMac(s.mac, mac); });
  return seat == end ? nullptr : seat;
}

}  // namespace

bool PartyNews::poll(PartyEvent& event) {
  if (count_ == 0) return false;
  event = events_[first_];
  first_ = (first_ + 1) % kNewsMax;
  --count_;
  return true;
}

void PartyNews::tell(PartyEventKind kind, const PartyCard& who) {
  PartyEvent dropped;
  if (count_ == kNewsMax) poll(dropped);
  PartyEvent& event = events_[(first_ + count_++) % kNewsMax];
  event.kind = kind;
  std::copy(std::begin(who.name), std::end(who.name), event.name);
  event.stage = who.stage;
}

void PartyNews::begin(const TableFrame& t) {
  std::copy(t.seats, t.seats + kPartyMax, seats_);
  const SeatRecord& host = t.seats[t.hostSeat];
  std::copy(std::begin(host.mac), std::end(host.mac), host_);
}

void PartyNews::compareSeat(const SeatRecord& before, const TableFrame& t, const SenderList& senders) {
  const SeatRecord* const now = findPet(t.seats, before.mac);
  if (now == nullptr) {
    // Who falls silent is in the mist first. A friend that vanishes from its seat said goodbye, though not to me.
    const bool goodbye = before.state == SeatState::Here || senders.gone(before.nonce);
    tell(goodbye ? PartyEventKind::Left : PartyEventKind::Lost, before.card);
    return;
  }
  const bool away = now->state == SeatState::Away;
  if (now->state != before.state) tell(away ? PartyEventKind::Mist : PartyEventKind::Back, now->card);
  if (now->card.stage != before.card.stage) tell(PartyEventKind::Grew, now->card);
}

void PartyNews::compare(const TableFrame& t, const uint8_t me[6], const SenderList& senders) {
  for (const SeatRecord& seat : seats_) {
    if (present(seat) && !sameMac(seat.mac, me)) compareSeat(seat, t, senders);
  }
  for (const SeatRecord* seat = t.seats; seat < t.seats + kPartyMax; ++seat) {
    const bool friendly = present(*seat) && !sameMac(seat->mac, me);
    if (friendly && findPet(seats_, seat->mac) == nullptr) tell(PartyEventKind::Joined, seat->card);
  }
  const SeatRecord& host = t.seats[t.hostSeat];
  if (host.state != SeatState::Empty && !sameMac(host.mac, host_)) {
    tell(sameMac(host.mac, me) ? PartyEventKind::YouHost : PartyEventKind::NewHost, host.card);
  }
  std::copy(t.seats, t.seats + kPartyMax, seats_);
  if (host.state != SeatState::Empty) std::copy(std::begin(host.mac), std::end(host.mac), host_);
}

}  // namespace pet
