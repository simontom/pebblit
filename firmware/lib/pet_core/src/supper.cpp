#include "supper.h"

#include <algorithm>
#include <iterator>

namespace pet {

Dish favouriteDish(const PartyCard& card) {
  return card.favourite == Food::Raindrop ? Dish::Raindrop : Dish::Cracker;
}

namespace {

// Numbers of suppers wrap, and 0 means "none yet": nobody eats a supper with that number.
bool newer(uint8_t a, uint8_t b) { return a != 0 && (b == 0 || int8_t(a - b) > 0); }
bool atSupper(const TableFrame& t, const PartyLive& live) {
  return t.phase == PartyPhase::Supper && t.supper != 0 && live.supper == t.supper;
}

}  // namespace

CourseTime courseTime(Course course, uint8_t pets) {
  const uint32_t more = pets > 2 ? pets - 2u : 0u;  // each further pet has one more friend to serve
  switch (course) {
    case Course::Hello: return {4000, 4000};
    case Course::Bring: return {6000, 12000};
    case Course::Look: return {2500, 2500};
    case Course::Serve: return {6000 + 4000 * more, 12000 + 6000 * more};
    case Course::Thanks: return {4000, 10000};
    case Course::Finale: return {8000, 8000};
    case Course::Card: break;
  }
  return {kCardMs, kCardMs};
}

void Supper::step(uint32_t now) {
  followTable();
  if (party_->live().fedToday() != fedToday_) {
    party_->live().setFedToday(fedToday_);
    party_->touch();
  }
  followSeats(now);
  countTime(now);
  settle(now);  // the last supper, before the next one starts
  followCourse(now);
  noteServes();
  actAlone(now);
  if (party_->hereCount() >= 2) companyAt_ = now;
  if (party_->hosting()) hostStep(now);
  settle(now);  // so the first picture of the card already knows what the pet got
}

// --- what the table says

bool Supper::in(Course course) const {
  const TableFrame& t = party_->table();
  return party_->atLeaf() && t.phase == PartyPhase::Supper && t.course == course;
}

const PartyLive& Supper::liveOf(uint8_t seat) const {
  return seat == party_->mySeat() ? party_->live() : party_->seat(seat)->live;
}

bool Supper::eating() const { return party_->atLeaf() && atSupper(party_->table(), party_->live()); }

bool Supper::eats(uint8_t seat) const {
  return party_->seat(seat) != nullptr && atSupper(party_->table(), liveOf(seat));
}

// Numbers of suppers and seats belong to a table: what I ate or served at another one means nothing here. This has to
// be gone before I sit down, because the host does not listen to a pet that says it has served its own seat.
void Supper::followTable() {
  const uint32_t table = party_->atLeaf() ? party_->table().head.table : 0;
  if (table == table_) return;
  table_ = table;
  party_->live().supper = 0;
  party_->live().servedMask = 0;
  cardMissed_ = false;  // also when I come back to the same table: the strip has told what that supper gave
}

// Another pet on a seat has an empty plate, whoever sat there before. Every board takes back what it served there.
void Supper::followSeats(uint32_t now) {
  PartyLive& mine = party_->live();
  for (uint8_t i = 0; i < kPartyMax; ++i) {
    const SeatRecord* const seat = party_->seat(i);
    if (seat != nullptr && seat->nonce != nonce_[i]) {
      nonce_[i] = seat->nonce;
      plates_[i] = {};
      noted_[i] = 0;
      heard_ &= uint8_t(~bitOf(i));
      if ((mine.servedMask & bitOf(i)) != 0) party_->touch();
      mine.servedMask &= uint8_t(~bitOf(i));
    }
    if (seat == nullptr || !party_->hosting()) heard_ &= uint8_t(~bitOf(i));
    if (!party_->confirmed(i) || (heard_ & bitOf(i)) != 0) continue;
    heard_ |= bitOf(i);
    heardAt_[i] = gatherAt_ = now;
  }
}

void Supper::followCourse(uint32_t now) {
  const TableFrame& t = party_->table();
  if (t.phase != phase_ || t.course != course_ || t.supper != supper_) {
    if (t.supper != supper_) {
      std::fill(std::begin(plates_), std::end(plates_), Plate{});
      std::fill(std::begin(noted_), std::end(noted_), uint8_t(0));
    }
    phase_ = t.phase;
    course_ = t.course;
    supper_ = t.supper;
    courseAt_ = pressedAt_ = gatherAt_ = now;
  }
  const bool inTime = t.phase == PartyPhase::Supper && t.course < Course::Serve;
  const bool seated = party_->atLeaf() && party_->mySeat() != kNoSeat;
  if (seated && inTime && newer(t.supper, party_->live().supper)) joinSupper(now);
}

void Supper::joinSupper(uint32_t now) {
  PartyLive& mine = party_->live();
  mine.supper = party_->table().supper;
  mine.setBrought(Dish::None);
  mine.setThanks(ThankYou::None);
  mine.servedMask = 0;
  party_->touch();
  serveAgainAt_ = now;
  if (mealTable_ == table_ && !newer(mine.supper, meal_)) return;  // I was here before: it goes on
  mealTable_ = table_;
  meal_ = mine.supper;
  sharedMs_ = 0;
  company_ = {};
  settled_ = false;
  teaCame_ = teaWaits_ = false;
}

// --- plates

// The first serve that a board hears of fills the plate. Each one counts once: when a new pet sits there, its server
// may still say that it has served that seat, also when that server was away meanwhile.
void Supper::noteServes() {
  for (uint8_t server = 0; server < kPartyMax; ++server) {
    if (!eats(server)) continue;
    const PartyLive& live = liveOf(server);
    noted_[server] &= live.servedMask;  // what it took back may come again
    for (uint8_t i = 0; i < kPartyMax; ++i) {
      if ((live.servedMask & ~noted_[server] & bitOf(i)) == 0 || !eats(i)) continue;  // who only watches was not meant
      noted_[server] |= bitOf(i);
      const bool sick = party_->seat(i)->card.sick;
      if (plates_[i].dish == Dish::None) plates_[i] = {live.brought(), sick};
      if (i != party_->mySeat() || !sick || teaCame_) continue;
      teaCame_ = teaWaits_ = true;
    }
  }
}

Dish Supper::broughtBy(uint8_t seat) const { return eats(seat) ? liveOf(seat).brought() : Dish::None; }

bool Supper::served(uint8_t seat) const { return eats(seat) && plates_[seat].dish != Dish::None; }

bool Supper::hungry(uint8_t seat) const {
  return eats(seat) && party_->seat(seat)->state == SeatState::Here && !served(seat);
}

uint8_t Supper::nextUnserved(uint8_t from) const {
  for (uint8_t k = 1; k <= kPartyMax; ++k) {
    const uint8_t seat = uint8_t((from + k) % kPartyMax);
    if (seat != party_->mySeat() && hungry(seat)) return seat;
  }
  return kNoSeat;
}

Dish Supper::plateOf(uint8_t seat, bool& tea) const {
  tea = false;
  if (!eats(seat)) return Dish::None;
  if (!served(seat)) return party_->table().course > Course::Serve ? Dish::Berry : Dish::None;
  tea = plates_[seat].tea;
  return plates_[seat].dish;
}

bool Supper::takeTea() {
  const bool tea = teaWaits_;
  teaWaits_ = false;
  return tea;
}

// --- the end

// Time counts while a friend is heard, and not while my own loop stood still. Whoever came last has only a little
// more than 20 s left with the card, so the time goes on there.
void Supper::countTime(uint32_t now) {
  const uint32_t gap = elapsed(now, steppedAt_);
  steppedAt_ = now;
  if (eating() && gap <= kStallMs && party_->confirmedFriends(now) > 0) {
    sharedMs_ += gap;
    for (uint8_t i = 0; i < kPartyMax; ++i) {
      const SeatRecord* const seat = party_->seat(i);
      if (i != party_->mySeat() && eats(i) && seat->state == SeatState::Here) company_.add(*seat, gap);
    }
  }
  if (elapsed(now, settledAt_) >= kCardMs) cardMissed_ = false;
}

void Supper::settle(uint32_t now) {
  const bool over = !eating() || in(Course::Card);
  if (!over || settled_ || sharedMs_ < kSharedSupperMs) return;
  settled_ = settlementWaits_ = true;
  settledWith_ = company_;
  settledAt_ = now;
  cardMissed_ = !in(Course::Card);
}

bool Supper::takeSettlement() {
  const bool settlement = settlementWaits_;
  settlementWaits_ = false;
  return settlement;
}

bool Supper::cardUp() const {
  if (!party_->atLeaf()) return false;
  return party_->table().phase == PartyPhase::Supper ? in(Course::Card) : cardMissed_;
}

CardLine Supper::cardLine(bool fedBefore, const SupperGain& gain) const {
  if (in(Course::Card) && !eating()) return CardLine::NextIsYours;
  if (fedBefore) return CardLine::HappyAgain;
  if (gain.joy != 0 || gain.dew != 0) return CardLine::Gain;
  return settled_ ? CardLine::LovelyEvening : CardLine::NotYet;
}

// --- what my pet does

void Supper::choose(uint32_t now, Dish dish) {
  party_->live().setBrought(dish);
  party_->touch();
  pressedAt_ = now;
}

bool Supper::bring(uint32_t now, Dish dish) {
  if (!in(Course::Bring) || !eating() || dish == Dish::None || party_->live().brought() != Dish::None) return false;
  choose(now, dish);
  return true;
}

bool Supper::serve(uint32_t now, uint8_t seat) {
  const uint8_t me = party_->mySeat();
  const bool mayServe = in(Course::Serve) && eats(me) && timeReached(now, serveAgainAt_);
  if (!mayServe || seat == me || !eats(seat) || party_->seat(seat)->state != SeatState::Here) return false;
  PartyLive& mine = party_->live();
  if (mine.brought() == Dish::None) return false;
  mine.setServes(uint8_t(mine.serves() + 1));
  mine.setServedSeat(seat);
  mine.servedMask |= bitOf(seat);
  party_->touch();
  serveAgainAt_ = now + kServeGapMs;
  pressedAt_ = now;
  noteServes();
  return true;
}

bool Supper::thank(uint32_t now, ThankYou thanks) {
  PartyLive& mine = party_->live();
  if (!in(Course::Thanks) || !eating() || thanks == ThankYou::None || mine.thanks() != ThankYou::None) return false;
  mine.setThanks(thanks);
  party_->touch();
  pressedAt_ = now;
  return true;
}

// Nobody can hold the table up, and a pet that is left alone still takes part.
void Supper::actAlone(uint32_t now) {
  const SeatRecord* const me = party_->seat(party_->mySeat());
  if (me == nullptr || !eating()) return;
  const Course course = party_->table().course;
  if (course > Course::Bring && party_->live().brought() == Dish::None) choose(now, favouriteDish(me->card));
  if (elapsed(now, pressedAt_) < kIdleActMs) return;
  if (course == Course::Bring) bring(now, favouriteDish(me->card));
  if (course == Course::Serve) serve(now, nextUnserved(party_->mySeat()));
  if (course == Course::Thanks) thank(now, ThankYou::Glow);
}

// --- the host leads through the evening

bool Supper::start(uint32_t now) {
  if (party_->table().phase != PartyPhase::Gather || party_->hereCount() < 2) return false;
  if (!party_->setPhase(now, PartyPhase::Supper, courseTime(Course::Hello, 2).maxMs)) return false;
  followCourse(now);
  return true;
}

bool Supper::waitedFor(uint32_t now, uint8_t seat) const {
  if (!party_->confirmed(seat) || !eats(seat)) return false;
  if (seat == party_->mySeat()) return true;
  return liveOf(seat).roundState() != RoundState::Playing && elapsed(now, heardAt_[seat]) >= kNewGuestMs;
}

bool Supper::hasActed(uint8_t seat) const {
  const PartyLive& live = liveOf(seat);
  switch (party_->table().course) {
    case Course::Bring: return live.brought() != Dish::None;
    case Course::Thanks: return live.thanks() != ThankYou::None;
    case Course::Serve: break;
    default: return true;
  }
  if (live.servedMask != 0) return true;
  for (uint8_t i = 0; i < kPartyMax; ++i) {
    if (i != seat && hungry(i)) return false;
  }
  return true;  // nobody is left for it to serve
}

bool Supper::everyoneActed(uint32_t now) const {
  for (uint8_t seat = 0; seat < kPartyMax; ++seat) {
    if (waitedFor(now, seat) && !hasActed(seat)) return false;
  }
  return true;
}

uint8_t Supper::eaters() const {
  uint8_t pets = 0;
  for (uint8_t seat = 0; seat < kPartyMax; ++seat) {
    if (eats(seat) && party_->seat(seat)->state == SeatState::Here) ++pets;
  }
  return pets;
}

void Supper::nextCourse(uint32_t now) {
  const Course course = party_->table().course;
  if (course == Course::Card) {
    party_->setPhase(now, PartyPhase::Gather, 0);
  } else {
    const Course next = Course(uint8_t(course) + 1);
    party_->setCourse(now, next, courseTime(next, eaters()).maxMs);
  }
  followCourse(now);
}

// Around the leaf: a supper starts by itself when somebody has had none today.
void Supper::waitForSupper(uint32_t now) {
  uint8_t choosing = 0;
  bool wanted = false, busy = false;
  for (uint8_t i = 0; i < kPartyMax; ++i) {
    const SeatRecord* const seat = party_->seat(i);
    if (seat != nullptr && seat->state == SeatState::Away) choosing |= uint8_t(choosing_ & bitOf(i));  // back: no news
    if (seat == nullptr || seat->state != SeatState::Here) continue;
    const PartyLive& live = liveOf(i);
    if (live.choosing()) choosing |= bitOf(i);
    if (live.roundState() == RoundState::Playing) busy = true;  // the last game was over without it
    if (!live.fedToday()) wanted = true;
  }
  if ((choosing & ~choosing_) != 0) gatherAt_ = now;
  choosing_ = choosing;
  const uint32_t waitMs = kAutoSupperMs + (choosing != 0 ? kChoosingMs : 0u);
  if (wanted && !busy && elapsed(now, gatherAt_) >= waitMs) start(now);
}

void Supper::hostStep(uint32_t now) {
  const PartyPhase phase = party_->table().phase;
  if (phase == PartyPhase::Gather) return waitForSupper(now);
  if (phase != PartyPhase::Supper) return;
  const bool tooFew = elapsed(now, companyAt_) >= kTooFewMs;
  if (tooFew && party_->table().course != Course::Card) {  // the last one here still reads its card
    party_->setPhase(now, PartyPhase::Gather, 0);
    return followCourse(now);
  }
  uint32_t end = 0;
  const Course course = party_->table().course;
  const uint32_t lasted = elapsed(now, courseAt_);
  const bool timeIsUp = (party_->deadline(end) && timeReached(now, end)) ||
                        lasted >= courseTime(course, kPartyMax).maxMs;  // the last host may have sent no end
  if (timeIsUp || (lasted >= courseTime(course, eaters()).minMs && everyoneActed(now))) nextCourse(now);
}

bool Supper::skip(uint32_t now) {
  if (!party_->hosting() || party_->table().phase != PartyPhase::Supper) return start(now);
  nextCourse(now);
  return true;
}

}  // namespace pet
