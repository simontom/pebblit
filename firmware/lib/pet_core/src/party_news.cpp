#include "party_news.h"

#include <algorithm>
#include <iterator>

#include "time_math.h"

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
  for (SeatRecord& seat : missing_) seat = {};
  remember(t);
}

void PartyNews::remember(const TableFrame& t) {
  std::copy(t.seats, t.seats + kPartyMax, seats_);
  const SeatRecord& host = t.seats[t.hostSeat];
  std::copy(std::begin(host.mac), std::end(host.mac), host_);
}

void PartyNews::compareSeat(const SeatRecord& before, const SeatRecord& after) {
  const bool away = after.state == SeatState::Away;
  if (after.state != before.state) tell(away ? PartyEventKind::Mist : PartyEventKind::Back, after.card);
  if (after.card.stage != before.card.stage) tell(PartyEventKind::Grew, after.card);
}

// The friend on that seat is no longer at the table. Did it go home?
void PartyNews::noteVanished(uint32_t now, uint8_t seat, bool newHost, const SenderList& senders, bool rival) {
  const SeatRecord& before = seats_[seat];
  const bool joinsRival = rival && sameMac(before.mac, host_);  // a host says goodbye for that, too
  if (joinsRival || (newHost && before.state == SeatState::Here && !senders.gone(before.nonce))) {
    missing_[seat] = before;
    missingSince_[seat] = now;
    return;
  }
  // Who falls silent is in the mist first. Else the host heard its goodbye, though I did not.
  const bool goodbye = before.state == SeatState::Here || senders.gone(before.nonce);
  tell(goodbye ? PartyEventKind::Left : PartyEventKind::Lost, before.card);
}

void PartyNews::lookForMissing(uint32_t now, const TableFrame& t, const SenderList& senders) {
  for (uint8_t i = 0; i < kPartyMax; ++i) {
    SeatRecord& before = missing_[i];
    if (before.state == SeatState::Empty) continue;
    const SeatRecord* const after = findPet(t.seats, before.mac);
    if (after == nullptr && elapsed(now, missingSince_[i]) < kLostMs) continue;
    if (after != nullptr) compareSeat(before, *after);
    else tell(senders.gone(before.nonce) ? PartyEventKind::Left : PartyEventKind::Lost, before.card);
    before = {};
  }
}

void PartyNews::compare(uint32_t now, const TableFrame& t, const uint8_t me[6], const SenderList& senders,
                        bool rival) {
  const SeatRecord& host = t.seats[t.hostSeat];
  const bool newHost = host.state != SeatState::Empty && !sameMac(host.mac, host_);
  for (uint8_t i = 0; i < kPartyMax; ++i) {
    if (!present(seats_[i]) || sameMac(seats_[i].mac, me)) continue;
    const SeatRecord* const after = findPet(t.seats, seats_[i].mac);
    if (after != nullptr) compareSeat(seats_[i], *after);
    else noteVanished(now, i, newHost, senders, rival);
  }
  for (const SeatRecord* seat = t.seats; seat < t.seats + kPartyMax; ++seat) {
    const bool friendly = present(*seat) && !sameMac(seat->mac, me);
    const bool known = findPet(seats_, seat->mac) != nullptr || findPet(missing_, seat->mac) != nullptr;
    if (friendly && !known) tell(PartyEventKind::Joined, seat->card);
  }
  lookForMissing(now, t, senders);
  if (newHost) tell(sameMac(host.mac, me) ? PartyEventKind::YouHost : PartyEventKind::NewHost, host.card);
  remember(t);
}

}  // namespace pet
