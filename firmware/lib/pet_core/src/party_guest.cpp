// The side of Party that sits at somebody else's table, or knocks at it.
#include <algorithm>

#include "party.h"

namespace pet {

bool Party::join(uint32_t now, uint8_t listIndex) {
  const Leaf* leaf = leaves_.at(listIndex);
  const bool free = state_ == PartyState::Looking || (hosting() && alone());
  if (!free || leaf == nullptr || leaf->full() || leaf->otherVersion) return false;
  ownLeafWaits_ = hosting();
  lowestKnocker_ = 0;
  forgetTable();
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
  forgetTable();
  if (goBack) keepTable(own_.table, uint8_t(own_.epoch + 1));
}

void Party::giveUp(uint32_t now, PartyEventKind why) {
  news_.tell(why, host_.card, hostKey());
  giveUp(now);
}

void Party::noteKnockAtMyLeaf(const SeatFrame& s) {
  if (s.head.table != own_.table) return;
  if (lowestKnocker_ == 0 || s.head.from < lowestKnocker_) lowestKnocker_ = s.head.from;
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

// A guest that goes where I go: one of my own, or one that loses its host together with me. Only one that I hear
// myself: the table still shows those who went silent with the host.
bool Party::goesWithMe(uint32_t now, uint8_t seat) const {
  if (mySeat_ == kNoSeat) return false;  // the table that I see is not mine
  const SeatRecord& other = table_.seats[seat];
  const bool myHost = !hosting() && other.nonce == host_.nonce;  // or the one that I am on my way to
  return seat != mySeat_ && !myHost && present(other) && senders_.audible(now, other.nonce) &&
         !satDownElsewhere(now, other);
}

// It was faster than me, and another half has it now. Not when it keeps that half itself: then it may come to us. And
// what it says itself counts for more than a list, which can be from before it came to us.
bool Party::satDownElsewhere(uint32_t now, const SeatRecord& who) const {
  if (senders_.hostOf(who.nonce) == table_.head.from) return false;
  return leaves_.otherHost(now, table_.head.table, table_.head.from, [&who](const Leaf& leaf) {
    return leaf.seating.isHere(who.mac) && !sameMac(leaf.mac, who.mac);
  }) != nullptr;
}

// With nobody to stay for, the list of leaves is better than an empty leaf.
bool Party::withOtherGuests(uint32_t now) const {
  for (uint8_t i = 0; i < table_.seatCount; ++i) {
    if (goesWithMe(now, i)) return true;
  }
  return false;
}

// A half without a seat for each of us is no place to go: we stay together, and the first of us keeps this half.
bool Party::roomForUs(uint32_t now, const Seating& there) const {
  uint8_t needed = there.has(me_.mac) ? 0 : 1;
  for (uint8_t i = 0; i < table_.seatCount; ++i) {
    if (goesWithMe(now, i) && !there.has(table_.seats[i].mac)) ++needed;
  }
  return needed <= there.free();
}

// Its host went to another one without a word, and speaks to that one now.
bool Party::deserted(const Leaf& leaf) const {
  const uint32_t host = senders_.hostOf(leaf.host);
  return host != 0 && host != leaf.host;
}

const Leaf* Party::halfForUs(uint32_t now) const {
  return leaves_.otherHost(now, host_.table, host_.nonce,
                           [this, now](const Leaf& leaf) {
                             return roomForUs(now, leaf.seating) && !deserted(leaf);
                           });
}

// A host speaks of the table that I knock at, sit at or go back to.
void Party::onTableAsGuest(const Rx& rx, const TableFrame& t) {
  const bool myHost = t.head.from == host_.nonce;
  if (!myHost && (t.goodbye || !followed(rx.now, t))) return;
  const uint8_t seat = mySeatAt(t);
  if (!myHost && withOtherGuests(rx.now) && !roomForUs(rx.now, Seating(t))) return;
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
    if (table_.hostSeat != mySeat_) clearSeat(table_.hostSeat);  // mine: I kept our table until now
  }
}

// That table has no seat for me, or none any more: I knock.
void Party::stand(const Rx& rx, const TableFrame& t) {
  const bool knocking = state_ == PartyState::Joining || state_ == PartyState::Rejoining;
  const bool again = knocking && t.head.from == host_.nonce;
  const bool full = Seating(t).fullFor(me_.mac) && !t.goodbye;
  host_ = linkTo(rx, t);
  noteNumbers(t.head.table, t.round, t.supper, kHostAhead);
  if (t.head.from == table_.head.from) mySeat_ = kNoSeat;  // my own host gave it away: the others there stay
  if (!again) knockAt(rx.now, host_, state_ == PartyState::Joining ? PartyState::Joining : PartyState::Rejoining);
  // Until my friends sit there too, our own table and its deadline stay: we may have to go on with them.
  if (state_ != PartyState::Joining && !withOtherGuests(rx.now)) {
    takeDeadline(rx, t);
    table_ = t;  // the others stay in sight
    mySeat_ = kNoSeat;
  }
  if (full) onFull(rx.now);
}

// Somebody was faster than me. Another half may have room, or friends of mine are still where I come from. I say no
// Leave to the full one: it would end my nonce for those friends, too.
void Party::onFull(uint32_t now) {
  if (state_ == PartyState::Rejoining) {
    if (const Leaf* other = halfForUs(now)) return knockAt(now, linkTo(*other), PartyState::Rejoining);
    if (withOtherGuests(now)) return takeOver(now);
  }
  giveUp(now, PartyEventKind::LeafFull);
}

// Takes over what the host says about its table, now and with every newer frame.
void Party::sitDown(const Rx& rx, const TableFrame& t, uint8_t seat) {
  takeDeadline(rx, t);
  noteNumbers(t.head.table, t.round, t.supper, kHostAhead);
  if (state_ != PartyState::Seated || t.head.from != host_.nonce) touch();  // this host waits for my first Sit
  if (state_ == PartyState::Joining) news_.begin(t);
  state_ = PartyState::Seated;
  host_ = linkTo(rx, t);
  table_ = t;
  mySeat_ = seat;
}

// Of one and the same course the earliest deadline counts: a delay can only make it look later than it is.
void Party::takeDeadline(const Rx& rx, const TableFrame& t) {
  const bool same = timed_ && t.head.from == deadlineFrom_ && t.phase == table_.phase && t.course == table_.course &&
                    t.round == table_.round && t.supper == table_.supper;
  const uint32_t at = rx.at + t.left10ms * 10u;
  timed_ = t.left10ms != kNoLimit;
  deadlineFrom_ = t.head.from;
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
  if (table_.hostSeat != mySeat_ && host.state == SeatState::Here && silent >= kAwayMs) host.state = SeatState::Away;
  if (host_.gone ? elapsed(now, host_.goneSince) >= kClaimMs + line : silent >= kLostMs + line) {
    const Leaf* other = halfForUs(now);
    const bool together = withOtherGuests(now);
    if (other == nullptr && !together) other = leaves_.otherHost(now, host_.table, host_.nonce);
    if (other != nullptr) knockAt(now, linkTo(*other), PartyState::Rejoining);
    else if (state_ == PartyState::Seated || together) takeOver(now);
    else keepTable(host_.table, uint8_t(host_.epoch + 1));
  } else if (state_ == PartyState::Rejoining && silent < kAwayMs && elapsed(now, knockingSince_) >= kLostMs) {
    if (withOtherGuests(now)) takeOver(now);
    else giveUp(now, PartyEventKind::LostSight);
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
