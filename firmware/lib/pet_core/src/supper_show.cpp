#include "supper_show.h"

#include <algorithm>
#include <iterator>

namespace pet {
namespace {

using T = PartyText;

constexpr uint8_t kServeCounts = 32;  // the counter of serves starts again after so many
constexpr uint32_t kHungryLineMs = 3000;  // the card first says what the supper has brought

constexpr uint8_t bit(uint8_t seat) { return uint8_t(1u << seat); }

bool atTable(const Party& party) { return atLeaf(party) && party.mySeat() != kNoSeat; }

const PartyLive& liveOf(Party& party, uint8_t seat, const SeatRecord& record) {
  return seat == party.mySeat() ? party.live() : record.live;  // mine is newer than the host's word
}

bool servable(const Party& party, const Supper& supper, uint8_t seat) {
  const SeatRecord* const record = party.seat(seat);
  return record != nullptr && seat != party.mySeat() && record->state == SeatState::Here && supper.eats(seat);
}

uint8_t friendsToServe(const Party& party, const Supper& supper) {
  uint8_t friends = 0;
  for (uint8_t i = 0; i < kPartyMax; ++i) friends += servable(party, supper, i);
  return friends;
}

bool isFavourite(const PartyCard& card, Dish dish) {
  return dish == (card.favourite == Food::Raindrop ? Dish::Raindrop : Dish::Cracker);
}

T tasteOf(const PartyCard& guest, Dish dish) {
  if (guest.sick) return T::TeaFor;
  if (dish == Dish::Berry) return T::BerryTreat;
  return isFavourite(guest, dish) ? T::FavouriteDish : kNoText;
}

uint8_t kindsBrought(const Supper& supper) {
  uint8_t dishes = 0;
  for (uint8_t i = 0; i < kPartyMax; ++i) dishes |= bit(uint8_t(supper.broughtBy(i)));
  uint8_t kinds = 0;
  for (const Dish dish : {Dish::Cracker, Dish::Raindrop, Dish::Berry}) kinds += (dishes & bit(uint8_t(dish))) != 0;
  return kinds;
}

uint8_t portraits(const Party& party) {  // also of a pet in the mist, and of mine while it knocks again
  uint8_t pets = party.mySeat() == kNoSeat ? 1 : 0;
  for (uint8_t i = 0; i < kPartyMax; ++i) pets += party.seat(i) != nullptr;
  return pets;
}

void nameOf(const Party& party, uint8_t seat, const SeatRecord& record, char out[kCardNameLen + 1]) {
  if (seat == party.mySeat()) ownName(record.card, out);
  else friendName(record.card, out);
}

T stripOf(Course course, uint8_t kinds) {
  switch (course) {
    case Course::Hello: return T::Hello;
    case Course::Bring: return T::Bring;
    case Course::Look: return lookText(kinds);
    case Course::Serve: return T::Serve;
    case Course::Thanks: return T::Thanks;
    case Course::Finale: return T::Finale;
    case Course::Card: break;
  }
  return T::CardTitle;
}

void setKeys(PartyPage& page, T left, T middle, T right) {
  page.keys[0] = left;
  page.keys[1] = middle;
  page.keys[2] = right;
}

}  // namespace

void SupperShow::step(uint32_t time, Party& party, const Supper& supper) {
  const uint32_t now = stamp(time);  // 0 means "not yet" in all that it keeps
  for (uint8_t i = 0; i < kPartyMax; ++i) followPet(now, party, supper, i);
  followCourse(now, party, supper);
  keepPick(party, supper);
}

void SupperShow::followCourse(uint32_t now, const Party& party, const Supper& supper) {
  const TableFrame& t = party.table();
  const bool dining = atTable(party) && t.phase == PartyPhase::Supper && t.course != Course::Card;
  if (!supper.cardUp()) closed_ = false;
  card_ = supper.cardUp() && !closed_;
  const bool wasOn = on_;
  on_ = dining || card_;
  const Course course = dining ? t.course : Course::Card;
  if (!on_ || (wasOn && course == course_)) return;
  course_ = course;
  courseAt_ = now;
  said_[0] = said_[1] = Line();
  uint32_t end = now;
  party.deadline(end);
  lengthMs_ = std::max(courseTime(course, supper.eaters()).maxMs, elapsed(end, now));
  if (course == Course::Hello) {
    for (SupperActs& acts : acts_) acts.hopAt = now;
  }
  if (course == Course::Thanks) showRiver(now, party, supper);
}

void SupperShow::followPet(uint32_t now, Party& party, const Supper& supper, uint8_t seat) {
  const SeatRecord* const record = party.seat(seat);
  const uint32_t nonce = record == nullptr ? 0 : record->nonce;
  Seen& seen = seen_[seat];
  if (seen.nonce != nonce) {  // another pet, and it has not moved yet
    acts_[seat] = {};
    seen = {};
    seen.nonce = nonce;
  }
  if (!supper.eats(seat)) {
    seen.supper = 0;
    return;
  }
  const PartyLive& live = liveOf(party, seat, *record);
  if (seen.supper != live.supper) {  // what it did before I looked is no news
    seen = {nonce, live.supper, live.servedMask, HeardCount(live.serves()), live.thanks()};
    return;
  }
  const uint8_t first = uint8_t(live.servedMask & ~seen.servedMask);
  const uint8_t again = seen.serves.goesUp(live.serves(), kServeCounts) ? bit(live.servedSeat()) : uint8_t(0);
  for (uint8_t guest = 0; guest < kPartyMax; ++guest) {
    if (((first | again) & bit(guest)) == 0) continue;
    const bool mine = seat == party.mySeat() || guest == party.mySeat();
    showServe(now, party, seat, guest, live.brought(), mine || (first & bit(guest)) != 0);
  }
  seen.servedMask |= live.servedMask;
  if (seen.thanks != ThankYou::None) return;
  seen.thanks = live.thanks();
  if (seen.thanks == ThankYou::Splash) acts_[seat].splashAt = now;
  if (seen.thanks == ThankYou::Glow) acts_[seat].glowAt = now;
  if (seen.thanks == ThankYou::Hop) acts_[seat].hopAt = now;
}

void SupperShow::showServe(uint32_t now, const Party& party, uint8_t server, uint8_t guest, Dish dish, bool tell) {
  const SeatRecord* const from = party.seat(server);
  const SeatRecord* const to = party.seat(guest);
  if (from == nullptr || to == nullptr) return;
  SupperActs& acts = acts_[guest];
  acts.chewAt = now;
  const T taste = tasteOf(to->card, dish);
  if (taste == T::FavouriteDish) acts.hopAt = now;
  if (taste == T::BerryTreat) acts.sparkleAt = now;
  if (!tell) return;
  saidAt_ = now;
  said_[0].what = T::Feeds;
  nameOf(party, server, *from, said_[0].a);
  nameOf(party, guest, *to, said_[0].b);
  said_[1].what = taste;
  nameOf(party, guest, *to, said_[1].a);
}

// Nobody has served them, so the river does: a berry each.
void SupperShow::showRiver(uint32_t now, const Party& party, const Supper& supper) {
  for (uint8_t i = 0; i < kPartyMax; ++i) {
    const SeatRecord* const guest = party.seat(i);
    if (guest == nullptr || !supper.eats(i) || supper.served(i)) continue;
    acts_[i].chewAt = acts_[i].sparkleAt = now;
    saidAt_ = now;
    said_[0].what = T::RiverServes;
    nameOf(party, i, *guest, said_[0].a);
  }
}

// --- whom Serve would feed

void SupperShow::pick(const Party& party, const Supper& supper, int step) {
  if (picked_ == kNoSeat) return;
  for (int k = 1; k <= kPartyMax; ++k) {
    const uint8_t seat = uint8_t(((picked_ + step * k) % kPartyMax + kPartyMax) % kPartyMax);
    if (!servable(party, supper, seat)) continue;
    picked_ = seat;
    return;
  }
}

void SupperShow::keepPick(const Party& party, const Supper& supper) {
  if (!on_ || course_ != Course::Serve || !supper.eating()) {
    picked_ = kNoSeat;
    return;
  }
  const uint8_t serves = seen_[party.mySeat() % kPartyMax].serves.last();
  const bool served = serves != myServes_;
  myServes_ = serves;
  if (picked_ != kNoSeat && !served && servable(party, supper, picked_)) return;
  const uint8_t from = picked_ == kNoSeat ? party.mySeat() : picked_;
  const uint8_t hungry = supper.nextUnserved(from);
  if (hungry != kNoSeat) {
    picked_ = hungry;
  } else if (picked_ == kNoSeat || !servable(party, supper, picked_)) {
    picked_ = from;
    pick(party, supper, 1);
    if (!servable(party, supper, picked_)) picked_ = kNoSeat;
  }
}

// --- words and keys

PartyPage SupperShow::page(Party& party, const Supper& supper) const {
  PartyPage page;
  if (!on_) return page;
  page.strip = stripOf(course_, kindsBrought(supper));
  page.n = party.hereCount();
  setKeys(page, T::KeyWave, kNoText, T::KeyGlow);
  const bool eating = supper.eating();
  if (!eating && (course_ == Course::Serve || course_ == Course::Thanks)) page.strip = T::NextIsYours;
  switch (course_) {
    case Course::Bring:
      if (eating && party.live().brought() == Dish::None) setKeys(page, T::KeyCracker, T::KeyDrop, T::KeyBerry);
      break;
    case Course::Serve:
      if (picked_ == kNoSeat) break;
      if (friendsToServe(party, supper) > 1) setKeys(page, T::KeyLeft, T::KeyServe, T::KeyRight);
      else setKeys(page, kNoText, T::KeyServe, kNoText);
      break;
    case Course::Thanks:
      if (eating && party.live().thanks() == ThankYou::None) setKeys(page, T::KeySplash, T::KeyGlow, T::KeyHop);
      break;
    case Course::Finale: setKeys(page, kNoText, kNoText, kNoText); break;
    case Course::Card:
      page.n = portraits(party);
      if (page.n == 1) page.strip = T::CardAlone;
      setKeys(page, kNoText, T::KeyOk, kNoText);
      break;
    default: break;
  }
  return page;
}

uint16_t SupperShow::timeLeft(uint32_t now, const Party& party) const {
  uint32_t end = 0;
  if (!on_ || !party.deadline(end)) return 0xFFFF;
  return uint16_t(std::min<uint32_t>(1000, elapsed(end, now) * 1000 / std::max<uint32_t>(1, lengthMs_)));
}

void SupperShow::text(uint32_t now, char* out, size_t cap) const {
  const Line& line = said_[elapsed(now, saidAt_) < kLineMs ? 0 : 1];
  partyText(line.what, {line.a, line.b, 0, 0}, out, cap);
}

CardLine SupperShow::cardLine(uint32_t now, const Supper& supper, const SupperPay& pay, bool hungry) const {
  if (!on_ || course_ != Course::Card) return CardLine::NotYet;
  if (hungry && elapsed(now, courseAt_) >= kHungryLineMs) return CardLine::StillHungry;
  return supper.cardLine(pay.fedBefore, pay.gain);
}

PartyText cardText(CardLine line) {
  switch (line) {
    case CardLine::LovelyEvening: return T::LovelyEvening;
    case CardLine::HappyAgain: return T::HappyAgain;
    case CardLine::NextIsYours: return T::NextIsYours;
    case CardLine::StillHungry: return T::StillHungry;
    case CardLine::Gain:
    case CardLine::NotYet: break;
  }
  return kNoText;
}

}  // namespace pet
