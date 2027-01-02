// The side of Party that keeps a table: it alone says who sits where.
#include <algorithm>
#include <cstring>

#include "party.h"

namespace pet {
namespace {

// Cards and Lives are made of single bytes, so there is no padding between them.
template <class T>
bool same(const T& a, const T& b) {
  static_assert(alignof(T) == 1, "padding would be compared too");
  return std::memcmp(&a, &b, sizeof(T)) == 0;
}

// What seat `index` shows of a pet that says `live` about itself. A pet may have changed its seat since it served
// somebody, and nobody serves itself: that bit goes. If the rest does not fit either, the last one stays.
PartyLive fitted(PartyLive live, const TableFrame& t, uint8_t index) {
  live.servedMask &= uint8_t(~bitOf(index));
  return liveFits(live, index, t.seatCount) ? live : t.seats[index].live;
}

// Numbers of suppers and rounds count from 1 and skip 0, which means "none yet".
uint8_t next(uint8_t number) { return number == 255 ? 1 : uint8_t(number + 1); }

// How much of a round this table still has: a game that runs, only its results, nothing.
int roundLeft(const TableFrame& t) {
  if (t.phase == PartyPhase::Results) return 1;
  return t.phase >= PartyPhase::Countdown ? 2 : 0;
}

}  // namespace

// The one I had before, if any: a friend may still knock there. But not when somebody else keeps it: once I took it
// over from friends, and with me it would have two hosts.
void Party::setLeaf(uint32_t now) {
  if (state_ != PartyState::Looking) return;
  const bool free = leaves_.otherHost(now, own_.table, me_.nonce) == nullptr;
  if (own_.table != 0 && free) keepTable(own_.table, uint8_t(own_.epoch + 1));
  else keepTable(freshNumber(), 1);
}

// A table with nobody but me.
void Party::keepTable(uint32_t table, uint8_t epoch) {
  table_ = {};
  table_.head.table = table;
  table_.epoch = epoch;
  noteNumbers(table, 0, 0);
  table_.round = newest_.round;
  table_.supper = newest_.supper;
  mySeat_ = 0;
  timed_ = false;
  const bool mine = state_ == PartyState::Looking;  // else I was a guest there
  becomeHost();
  if (mine) news_.begin(table_);
}

// My host is gone and I am the first in line. Phase, course and deadline go on as they are. The others have not
// spoken to me yet, but each gets a fresh time to do so.
void Party::takeOver(uint32_t now) {
  clearSeat(table_.hostSeat);
  for (uint8_t i = 0; i < table_.seatCount; ++i) {
    if (senders_.gone(table_.seats[i].nonce)) clearSeat(i);
    guestHeard_[i] = now;
  }
  if (newerEpoch(host_.epoch, table_.epoch)) table_.epoch = host_.epoch;  // I was on my way to that one
  ++table_.epoch;
  if (!roundRuns()) {
    table_.round = newest_.round;  // else the number belongs to the seed that everybody plays
    freeHeldSeats();
  }
  becomeHost();
  tookOver_ = true;
  tookOverAt_ = now;
}

void Party::becomeHost() {
  own_.table = table_.head.table;
  own_.epoch = table_.epoch;
  confirmed_ = 0;
  tookOver_ = false;
  half_ = {};
  waiting_ = {};
  table_.hostSeat = mySeat_;
  state_ = PartyState::Hosting;
  refreshMySeat();
  touch();
}

// More guests heard, then the game that still runs, then the newer epoch, then the lower nonce. Two equal ones never
// meet: a frame with my own nonce is dropped.
bool Party::outranks(const TableFrame& t) const {
  const uint8_t heard = guestsHeard();
  if (t.guestsHeard != heard) return t.guestsHeard > heard;
  if (roundLeft(t) != roundLeft(table_)) return roundLeft(t) > roundLeft(table_);
  if (newerEpoch(t.epoch, table_.epoch) || newerEpoch(table_.epoch, t.epoch)) return newerEpoch(t.epoch, table_.epoch);
  return t.head.from < me_.nonce;
}

// Another host keeps my table too. One of us goes to the other.
void Party::onRival(const Rx& rx, const TableFrame& t) {
  noteOtherHalf(rx.now, t);
  if (t.goodbye) return;
  if (!roomForUs(rx.now, Seating(t))) return;  // my guests would lose me for nothing
  const uint8_t seat = mySeatAt(t);
  const bool lowerSeat = t.epoch == table_.epoch && t.hostSeat < mySeat_;
  if (seat != kNoSeat && (lowerSeat || newerEpoch(t.epoch, table_.epoch))) return sitDown(rx, t, seat);
  if (seat != kNoSeat && t.epoch == table_.epoch) return;  // it will come to me
  if (tookOver_ && elapsed(rx.now, tookOverAt_) < kAwayMs) return;  // my guests are on their way to me
  const Leaf* rival = leaves_.find(t.head.table, t.head.from);
  if (rival == nullptr || elapsed(rx.at, rival->since) < kRivalMs) return;
  noteNumbers(t.head.table, t.round, t.supper);  // its guests will soon be mine, or I am one of them
  if (!outranks(t)) return;
  if (seat != kNoSeat) return sitDown(rx, t, seat);
  if (guestsHeard() > 0) {
    sayGoodbye(rx.now);  // so my guests follow at once
    me_.nonce = freshNumber();
  }
  stand(rx, t);
}

// Her goodbye counts too: it is then that her guests come to me.
void Party::noteOtherHalf(uint32_t now, const TableFrame& t) {
  half_.seating = Seating(t);
  half_.heard = now;
  for (const SeatRecord& seat : t.seats) {
    if (present(seat)) rememberFriend(seat.mac);
  }
}

// The two halves are about to meet, and need all my free seats. A stranger that is faster would part old friends. But
// they may never come, so it gets its seat while it still knocks.
bool Party::mustWait(uint32_t now, const uint8_t mac[6]) {
  const Seating mine(table_);
  if (half_.seating.missingFrom(mine) != mine.free()) return false;
  if (mine.has(mac) || isFriend(mac)) return false;
  if (!waiting_.any) waiting_ = {true, now, now};
  waiting_.heard = now;
  return elapsed(now, waiting_.since) < kHoldSeatsMs;
}

void Party::rememberFriend(const uint8_t mac[6]) {
  if (isFriend(mac)) return;
  if (friends_.table != table_.head.table) friends_ = {};
  friends_.table = table_.head.table;
  std::memcpy(friends_.macs[friends_.next], mac, sizeof(friends_.macs[0]));
  friends_.next = uint8_t((friends_.next + 1) % kRecent);
}

bool Party::isFriend(const uint8_t mac[6]) const {
  return friends_.table == table_.head.table &&
         std::any_of(friends_.macs, friends_.macs + kRecent,
                     [mac](const uint8_t(&other)[6]) { return sameMac(other, mac); });
}

bool Party::alone() const {
  return std::count_if(table_.seats, table_.seats + table_.seatCount,
                       [](const SeatRecord& seat) { return seat.state != SeatState::Empty; }) == 1;
}

// Somebody is gone. The points of a player count until the results are over, and its seat waits as long.
void Party::clearSeat(uint8_t seat) {
  if (present(table_.seats[seat])) rememberFriend(table_.seats[seat].mac);
  if (roundRuns() && ((table_.players >> seat) & 1u) != 0) table_.seats[seat].state = SeatState::Held;
  else table_.seats[seat] = {};
}

// The lowest free seat, or kNoSeat. The one of a friend that has asked for a game and is gone comes last, or the
// newcomer would seem to have asked. A board that I know gives its old seat up first: nobody sits there twice. When
// that one is Held, a player that kept another table meanwhile gets it back. One that restarted knows nothing of the
// round: it takes the Held seat only if there is no other, and its points are gone.
uint8_t Party::seatNewGuest(const Rx& rx, const SeatFrame& s) {
  const uint8_t asker = table_.phase == PartyPhase::Offer ? table_.proposer : kNoSeat;
  uint8_t free = kNoSeat, held = kNoSeat, spare = kNoSeat;
  for (uint8_t i = table_.seatCount; i-- > 0;) {
    const SeatRecord& seat = table_.seats[i];
    if (seat.state != SeatState::Empty && sameMac(seat.mac, rx.mac)) clearSeat(i);
    if (seat.state == SeatState::Empty && (i != asker || free == kNoSeat)) free = i;
    if (seat.state == SeatState::Held && sameMac(seat.mac, rx.mac)) held = i;
    else if (isSpare(table_, i)) spare = i;
  }
  const bool goesOn = held != kNoSeat && s.live.round == table_.round && s.live.roundState() != RoundState::None;
  if (goesOn || free == kNoSeat) free = held;
  if (free == kNoSeat) free = spare;
  if (free == kNoSeat) return kNoSeat;
  if (!goesOn) table_.players &= uint8_t(~bitOf(free));
  SeatRecord& seat = table_.seats[free];
  seat = {};
  std::memcpy(seat.mac, rx.mac, sizeof(seat.mac));
  seat.nonce = s.head.from;
  return free;
}

// A Knock or a Sit. Both ask for a seat: a guest that I let go may not know it yet.
void Party::onGuest(const Rx& rx, const SeatFrame& s) {
  if (s.head.table != table_.head.table || s.to != me_.nonce) return;
  noteNumbers(s.head.table, s.newestRound, s.live.supper);
  const auto known = std::find_if(table_.seats, table_.seats + table_.seatCount, [&s](const SeatRecord& seat) {
    return seat.state != SeatState::Empty && seat.nonce == s.head.from;
  });
  uint8_t i = uint8_t(known - table_.seats);
  if (i == table_.seatCount) {
    if (mustWait(rx.now, rx.mac)) return;
    i = seatNewGuest(rx, s);
    if (i == kNoSeat) return;
    guestHeard_[i] = rx.at;
  } else if (known->state == SeatState::Held && boardIsHere(rx.mac)) {
    return;  // it restarted, and this is an old frame: nobody sits there twice
  }
  SeatRecord& seat = table_.seats[i];
  const PartyLive live = fitted(s.live, table_, i);
  PartyCard card = s.card;
  if (s.gamesRev != gamesRev_) card.games = 0;  // its games have other rules: there is none that all of us can play
  if (seat.state != SeatState::Here || !same(seat.card, card) || !same(seat.live, live)) touch();
  seat.state = SeatState::Here;
  seat.card = card;
  seat.live = live;
  guestHeard_[i] = laterOf(rx.at, guestHeard_[i]);
  if (elapsed(rx.now, rx.at) < kAwayMs) confirmed_ |= bitOf(i);  // an older one waited while I was deaf
}

bool Party::boardIsHere(const uint8_t mac[6]) const {
  return std::any_of(table_.seats, table_.seats + table_.seatCount,
                     [mac](const SeatRecord& seat) { return present(seat) && sameMac(seat.mac, mac); });
}

void Party::hostStep(uint32_t now) {
  if (elapsed(now, half_.heard) >= kAwayMs) half_.seating = {};
  if (elapsed(now, waiting_.heard) >= kJoinMs) waiting_.any = false;  // it has given up, and the next one waits anew
  for (uint8_t i = 0; i < table_.seatCount; ++i) {
    SeatRecord& seat = table_.seats[i];
    if (i == mySeat_ || !present(seat)) continue;
    const uint32_t silent = elapsed(now, guestHeard_[i]);
    if (senders_.gone(seat.nonce) || silent >= kLostMs) {
      clearSeat(i);
      touch();
    } else if (seat.state == SeatState::Here && silent >= kAwayMs) {
      seat.state = SeatState::Away;
      touch();
    }
  }
  refreshMySeat();
}

bool Party::confirmed(uint8_t seat) const {
  if (!hosting() || seat >= table_.seatCount || table_.seats[seat].state != SeatState::Here) return false;
  return seat == mySeat_ || ((confirmed_ >> seat) & 1u) != 0;
}

uint8_t Party::guestsHeard() const {
  uint8_t heard = 0;
  for (uint8_t i = 0; i < table_.seatCount; ++i) {
    if (i != mySeat_ && confirmed(i)) ++heard;
  }
  return heard;
}

void Party::refreshMySeat() {
  SeatRecord& me = table_.seats[mySeat_];
  me.state = SeatState::Here;
  std::memcpy(me.mac, me_.mac, sizeof(me.mac));
  me.nonce = me_.nonce;
  me.card = card_;
  me.live = fitted(live_, table_, mySeat_);
}

void Party::setEnd(uint32_t now, uint32_t lengthMs) {
  timed_ = lengthMs > 0;
  deadline_ = now + lengthMs;
  touch();
}

bool Party::setPhase(uint32_t now, PartyPhase phase, uint32_t lengthMs) {
  const bool supper = phase == PartyPhase::Supper, offer = phase == PartyPhase::Offer;
  if (!hosting() || ((supper || offer) && !readyToStart(now))) return false;
  if (supper) table_.supper = next(newest_.supper);
  if (offer) table_.round = next(newest_.round);
  noteNumbers(table_.head.table, table_.round, table_.supper);
  table_.phase = phase;
  table_.course = Course::Hello;
  if (!roundRuns()) freeHeldSeats();
  setEnd(now, phase == PartyPhase::Gather ? 0 : lengthMs);
  return true;
}

bool Party::offerRound(uint32_t now, Game game, uint8_t proposer, uint32_t lengthMs) {
  if (!setPhase(now, PartyPhase::Offer, lengthMs)) return false;
  table_.game = game;
  table_.proposer = proposer;
  table_.seed = freshNumber();
  table_.slowDance = false;
  return true;
}

bool Party::startRound(uint32_t now, uint8_t players, bool slowDance, uint32_t lengthMs) {
  if (!hosting() || table_.phase != PartyPhase::Offer) return false;
  table_.players = players;
  table_.slowDance = slowDance;
  return setPhase(now, PartyPhase::Countdown, lengthMs);
}

bool Party::setCourse(uint32_t now, Course course, uint32_t lengthMs) {
  if (!hosting() || table_.phase != PartyPhase::Supper) return false;
  table_.course = course;
  setEnd(now, lengthMs);
  return true;
}

bool Party::readyToStart(uint32_t now) const {
  if (!hosting()) return false;
  if (!tookOver_ || elapsed(now, tookOverAt_) >= kConfirmMs) return true;
  for (uint8_t i = 0; i < table_.seatCount; ++i) {
    if (table_.seats[i].state == SeatState::Here && !confirmed(i)) return false;
  }
  return true;
}

void Party::freeHeldSeats() {
  table_.players = 0;
  for (SeatRecord& seat : table_.seats) {
    if (seat.state == SeatState::Held) seat = {};
  }
}

// What the frame says besides the seats.
void Party::refreshTable(uint32_t now) {
  table_.head.from = me_.nonce;
  table_.goodbye = false;
  table_.gamesRev = gamesRev_;
  const uint32_t left = timeReached(now, deadline_) ? 0 : deadline_ - now;
  table_.left10ms = timed_ ? uint16_t(std::min<uint32_t>(left / 10, kNoLimit - 1u)) : kNoLimit;
  table_.guestsHeard = guestsHeard();
}

}  // namespace pet
