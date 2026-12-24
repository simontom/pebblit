#include "party.h"

#include <algorithm>

namespace pet {

void Party::open(uint32_t now, const PartyIdentity& me, const PartyCard& card) {
  if (state_ != PartyState::Off && state_ != PartyState::Parting) return;
  next_ = me;
  card_ = card;
  if (state_ == PartyState::Parting) openAgain_ = true;
  else start(now);
}

void Party::start(uint32_t now) {
  me_ = next_;
  rng_ = Pcg32(me_.seed);
  live_ = {};
  senders_ = {};
  leaves_ = {};
  guestNear_ = false;
  table_ = {};
  mySeat_ = kNoSeat;
  own_ = {};
  newest_ = {};
  timed_ = false;
  news_.clear();
  farewell_ = {};
  lastSent_ = now - kSendGapMs;
  awakeAt_ = now;
  openAgain_ = false;
  state_ = PartyState::Looking;
}

void Party::leave(uint32_t now) {
  openAgain_ = false;
  if (state_ == PartyState::Off || state_ == PartyState::Parting) return;
  if (speaking()) sayGoodbye(now);
  partingSince_ = now;
  state_ = PartyState::Parting;
}

void Party::setCard(const PartyCard& card) {
  card_ = card;
  touch();
}

bool Party::leafNear(uint32_t now) const { return guestNear_ && elapsed(now, guestHeardAt_) < kLobbyExpiryMs; }

const SeatRecord* Party::seat(uint8_t index) const {
  if (index >= table_.seatCount || table_.seats[index].state == SeatState::Empty) return nullptr;
  return &table_.seats[index];
}

uint8_t Party::hereCount() const {
  return uint8_t(std::count_if(table_.seats, table_.seats + table_.seatCount,
                               [](const SeatRecord& seat) { return seat.state == SeatState::Here; }));
}

uint8_t Party::confirmedFriends(uint32_t now) const {
  if (hosting()) return guestsHeard(now);
  return state_ == PartyState::Seated && !host_.gone && elapsed(now, host_.heard) < kAwayMs ? 1 : 0;
}

Reception Party::reception(uint8_t index) const {
  const SeatRecord* record = seat(index);
  return record == nullptr ? Reception{} : senders_.reception(record->nonce);
}

bool Party::deadline(uint32_t& at) const {
  at = deadline_;
  return timed_;
}

// For a nonce, a table or a seed. 0 means "none" on the air.
uint32_t Party::freshNumber() {
  uint32_t number = 0;
  while (number == 0) number = rng_.next();
  return number;
}

void Party::onFrame(uint32_t now, uint32_t rxMs, const uint8_t mac[6], int8_t rssi, const uint8_t* data,
                    size_t len) {
  if (state_ == PartyState::Off || state_ == PartyState::Parting) return;
  wake(now);
  TableFrame t;
  SeatFrame s;
  FrameKind kind = decode(data, len, mac, t, s);
  if (kind == FrameKind::Bad) return;
  const FrameHeader head = kind == FrameKind::Seat ? s.head : t.head;
  if (sameMac(mac, me_.mac) || head.from == me_.nonce) return;  // an echo or a replay of my own
  if (!senders_.accept(now, rxMs, mac, head, table_.seats)) return;
  senders_.noteSignal(head.from, rssi);
  const Rx rx = {now, rxMs, mac};
  if (kind == FrameKind::Seat) {
    if (s.want == SeatWant::Leave) {
      senders_.markGone(head.from);
      return;
    }
    guestNear_ = true;
    guestHeardAt_ = rxMs;
    if (hosting()) onGuest(rx, s);
    else if (state_ == PartyState::Joining) noteKnockAtMyLeaf(s);
    return;
  }
  if (t.goodbye) senders_.markGone(head.from);
  if (kind == FrameKind::OtherVersionTable || t.seatCount > kPartyMax) {
    leaves_.noteOtherVersion(now, rxMs, rssi, t.goodbye, table_.head.table);
    return;
  }
  leaves_.note(now, rxMs, mac, rssi, t, table_.head.table);
  if (!speaking() || head.table != (hosting() ? table_.head.table : host_.table)) return;
  noteNumbers(head.table, t.round, t.supper);
  if (hosting()) onRival(rx, t);
  else onTableAsGuest(rx, t);
}

void Party::step(uint32_t now) {
  if (state_ == PartyState::Off) return;
  wake(now);
  leaves_.expire(now);
  if (hosting()) hostStep(now);
  else if (state_ == PartyState::Joining) knockingStep(now);
  else if (state_ == PartyState::Seated || state_ == PartyState::Rejoining) guestStep(now);
  if (hosting() || state_ == PartyState::Seated || state_ == PartyState::Rejoining) {
    news_.compare(table_, me_.mac, senders_);
  }
  sendWhenDue(now);
  if (state_ == PartyState::Parting && elapsed(now, partingSince_) >= kPartMs) {
    state_ = PartyState::Off;
    table_ = {};
    mySeat_ = kNoSeat;
    if (openAgain_) start(now);
  }
}

// After a stall every last-heard time moves up by the gap. My guests may have left me meanwhile: they count again when
// I hear them.
void Party::wake(uint32_t now) {
  const uint32_t gap = elapsed(now, awakeAt_);
  awakeAt_ = now;
  if (gap <= kStallMs) return;
  senders_.moveUp(now, gap);
  leaves_.moveUp(now, gap);
  for (uint32_t* stamp : {&guestHeardAt_, &host_.heard, &host_.goneSince, &knockingSince_}) {
    *stamp = movedUp(now, *stamp, gap);
  }
  for (uint32_t& heard : guestHeard_) heard = movedUp(now, heard, gap);
  confirmed_ = 0;
}

void Party::noteNumbers(uint32_t table, uint8_t round, uint8_t supper) {
  // They wrap, and 0 is older than any other: "none yet".
  const auto newer = [](uint8_t a, uint8_t b) { return a != 0 && (b == 0 || int8_t(a - b) > 0); };
  if (table != newest_.table) newest_ = {table, 0, 0};
  if (newer(round, newest_.round)) newest_.round = round;
  if (newer(supper, newest_.supper)) newest_.supper = supper;
}

void Party::sendWhenDue(uint32_t now) {
  if (elapsed(now, lastSent_) < kSendGapMs) return;
  if (farewell_.left > 0) {
    --farewell_.left;
    if (farewell_.toGuests) send(farewell_.table);
    else send(farewell_.seat);
  } else if (speaking() && (changed_ || timeReached(now, nextSend_))) {
    if (hosting()) {
      refreshTable(now);
      send(table_);
    } else {
      SeatFrame s = seatFrame(state_ == PartyState::Seated ? SeatWant::Sit : SeatWant::Knock);
      send(s);
    }
    changed_ = false;
    nextSend_ = now + kSendMs + rng_.below(kSendJitterMs);
  } else {
    return;
  }
  lastSent_ = now;
}

template <class Frame>
void Party::send(Frame& frame) {
  frame.head.seq = ++seq_;
  uint8_t bytes[kFrameMax];
  air_->send(bytes, encode(frame, bytes, sizeof(bytes)));
}

SeatFrame Party::seatFrame(SeatWant want) const {
  SeatFrame s;
  s.head = {0, host_.table, me_.nonce};
  s.to = host_.nonce;
  s.want = want;
  s.epoch = host_.epoch;
  s.newestRound = newestRound(host_.table);
  s.card = card_;
  s.live = live_;
  return s;
}

// Before I leave a table for good, as its host or as a guest.
void Party::sayGoodbye(uint32_t now) {
  farewell_.left = kGoodbyes;
  farewell_.toGuests = hosting();
  if (hosting()) {
    refreshTable(now);
    farewell_.table = table_;
    farewell_.table.goodbye = true;
  } else {
    farewell_.seat = seatFrame(SeatWant::Leave);
  }
}

}  // namespace pet
