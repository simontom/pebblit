// The side of Party that sits at somebody else's table, or knocks at it.
#include <algorithm>

#include "party.h"

namespace pet {
namespace {

bool present(const SeatRecord& seat) { return seat.state == SeatState::Here || seat.state == SeatState::Away; }

}  // namespace

// No seat for me. One that is Held for my board is free: I was lost, or restarted, in the middle of a round.
bool Party::full(const TableFrame& t) const {
  return std::none_of(t.seats, t.seats + t.seatCount, [this](const SeatRecord& seat) {
    return seat.state == SeatState::Empty || (seat.state == SeatState::Held && sameMac(seat.mac, me_.mac));
  });
}

bool Party::join(uint32_t now, uint8_t listIndex) {
  const Leaf* leaf = leaves_.at(listIndex);
  const bool free = state_ == PartyState::Looking || (hosting() && alone());
  if (!free || leaf == nullptr || leaf->full || leaf->otherVersion) return false;
  ownLeafWaits_ = hosting();
  lowestKnocker_ = 0;
  table_ = {};
  mySeat_ = kNoSeat;
  knockAt(now, linkTo(*leaf), PartyState::Joining);
  return true;
}

void Party::cancelJoin(uint32_t now) {
  if (state_ == PartyState::Joining) giveUp(now);
}

Party::HostLink Party::linkTo(const Leaf& leaf) {
  HostLink host;
  host.table = leaf.table;
  host.nonce = leaf.host;
  host.epoch = leaf.epoch;
  host.card = leaf.card;
  host.heard = leaf.heard;
  return host;
}

Party::HostLink Party::linkTo(const Rx& rx, const TableFrame& t) const {
  HostLink host;
  host.table = t.head.table;
  host.nonce = t.head.from;
  host.epoch = t.epoch;
  host.card = t.seats[t.hostSeat].card;
  host.heard = host.nonce == host_.nonce ? laterOf(rx.at, host_.heard) : rx.at;  // a frame can be from before a stall
  return host;
}

void Party::knockAt(uint32_t now, const HostLink& host, PartyState why) {
  host_ = host;
  knockingSince_ = now;
  state_ = why;
  touch();
}

// A knock that comes to nothing. A seat that was given to me meanwhile must neither pull me in nor keep me out, so
// the nonce that knocked leaves for good and I go on with a new one.
void Party::giveUp(uint32_t now) {
  sayGoodbye(now);
  me_.nonce = freshNumber();
  const bool goBack = state_ == PartyState::Joining && ownLeafWaits_;
  state_ = PartyState::Looking;
  table_ = {};
  if (goBack) keepTable(own_.table, uint8_t(own_.epoch + 1));
}

void Party::giveUp(uint32_t now, PartyEventKind why) {
  news_.tell(why, host_.card);
  giveUp(now);
}

void Party::noteKnockAtMyLeaf(const SeatFrame& s) {
  const bool forMe = ownLeafWaits_ && s.head.table == own_.table && s.to == me_.nonce;
  if (forMe && (lowestKnocker_ == 0 || s.head.from < lowestKnocker_)) lowestKnocker_ = s.head.from;
}

void Party::knockingStep(uint32_t now) {
  // In a ring of hosts that knock at each other at least one has a lower nonce than those that knock at its leaf.
  if (ownLeafWaits_ && me_.nonce < lowestKnocker_ && elapsed(now, knockingSince_) >= kRingMs) return giveUp(now);
  if (elapsed(now, knockingSince_) >= kJoinMs) giveUp(now, PartyEventKind::NoAnswer);
}

// Another board than my host keeps the table. Do I go there?
bool Party::followed(uint32_t now, const TableFrame& t) const {
  const bool newer = newerEpoch(t.epoch, host_.epoch);
  if (state_ == PartyState::Joining) return host_.gone || newer;
  if (t.epoch == host_.epoch) return t.hostSeat < table_.hostSeat && mySeatAt(t) != kNoSeat;
  return newer && (host_.gone || elapsed(now, host_.heard) >= kQuietMs);
}

// A host speaks of the table that I knock at, sit at or go back to.
void Party::onTableAsGuest(const Rx& rx, const TableFrame& t) {
  const bool myHost = t.head.from == host_.nonce;
  if (!myHost && (t.goodbye || !followed(rx.now, t))) return;
  const uint8_t seat = mySeatAt(t);
  if (t.goodbye && state_ == PartyState::Joining) {
    host_.gone = true;
    knockingSince_ = rx.now;  // its next host gets as much time to answer
    const auto friends = std::count_if(t.seats, t.seats + t.seatCount, present) - (seat == kNoSeat ? 1 : 2);
    if (friends == 0) giveUp(rx.now, PartyEventKind::NoAnswer);
    return;
  }
  if (seat != kNoSeat) sitDown(rx, t, seat);
  else stand(rx, t);
  if (t.goodbye) {
    host_.gone = true;
    host_.goneSince = rx.now;
    clearSeat(table_.hostSeat);
  }
}

// That table has no seat for me, or none any more: I knock.
void Party::stand(const Rx& rx, const TableFrame& t) {
  const bool knocking = state_ == PartyState::Joining || state_ == PartyState::Rejoining;
  const bool again = knocking && t.head.from == host_.nonce;
  host_ = linkTo(rx, t);
  if (!again) knockAt(rx.now, host_, state_ == PartyState::Joining ? PartyState::Joining : PartyState::Rejoining);
  if (full(t) && !t.goodbye) return giveUp(rx.now, PartyEventKind::LeafFull);
  if (state_ == PartyState::Joining) return;
  table_ = t;  // the others stay in sight
  mySeat_ = kNoSeat;
}

// Takes over what the host says about its table, now and with every newer frame.
void Party::sitDown(const Rx& rx, const TableFrame& t, uint8_t seat) {
  takeDeadline(rx, t);
  if (state_ != PartyState::Seated || t.head.from != host_.nonce) touch();  // this host waits for my first Sit
  if (state_ == PartyState::Joining) news_.begin(t);
  state_ = PartyState::Seated;
  host_ = linkTo(rx, t);
  table_ = t;
  mySeat_ = seat;
}

// Of one and the same course the earliest deadline counts: a delay can only make it look later than it is.
void Party::takeDeadline(const Rx& rx, const TableFrame& t) {
  const bool same = timed_ && t.head.from == host_.nonce && t.phase == table_.phase && t.course == table_.course &&
                    t.round == table_.round && t.supper == table_.supper;
  const uint32_t at = rx.at + t.left10ms * 10u;
  timed_ = t.left10ms != kNoLimit;
  if (!same || !timeReached(at, deadline_)) deadline_ = at;
}

// The seats before mine whose pets may take the table over first; without a seat I am the last. One in the mist
// counts too, or two boards could do it at once.
uint8_t Party::petsBeforeMe() const {
  uint8_t pets = 0;
  for (uint8_t i = 0; i < std::min(mySeat_, table_.seatCount); ++i) {
    if (i != table_.hostSeat && present(table_.seats[i]) && !senders_.gone(table_.seats[i].nonce)) ++pets;
  }
  return pets;
}

// Seated or Rejoining: is my host still there, and if not, who goes on?
void Party::guestStep(uint32_t now) {
  const uint32_t silent = elapsed(now, host_.heard), line = petsBeforeMe() * kClaimGapMs;
  SeatRecord& host = table_.seats[table_.hostSeat];
  if (host.state == SeatState::Here && silent >= kAwayMs) host.state = SeatState::Away;
  if (host_.gone ? elapsed(now, host_.goneSince) >= kClaimMs + line : silent >= kLostMs + line) {
    const Leaf* other = leaves_.otherHost(now, host_.table, host_.nonce);
    if (other != nullptr) knockAt(now, linkTo(*other), PartyState::Rejoining);
    else if (state_ == PartyState::Seated) takeOver(now);
    else keepTable(host_.table, uint8_t(host_.epoch + 1));
  } else if (state_ == PartyState::Rejoining && silent < kAwayMs && elapsed(now, knockingSince_) >= kLostMs) {
    giveUp(now, PartyEventKind::LostSight);
  }
}

uint8_t Party::mySeatAt(const TableFrame& t) const {
  for (uint8_t i = 0; i < t.seatCount; ++i) {
    const SeatRecord& seat = t.seats[i];
    if (present(seat) && seat.nonce == me_.nonce && sameMac(seat.mac, me_.mac)) return i;
  }
  return kNoSeat;
}

}  // namespace pet
