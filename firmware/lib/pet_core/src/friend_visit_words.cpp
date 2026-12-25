// What a visit shows: the words of the page, the news over them, the two cards, and the pets.
#include "friend_visit.h"

#include "time_math.h"

namespace pet {
namespace {

using T = PartyText;

void say(ShownLine& line, T what, const TextArgs& args = {}) {
  if (what == kNoText) return;
  line.what = what;
  partyText(what, args, line.text, sizeof(line.text));
}

}  // namespace

void FriendVisit::preparePage(uint32_t now) {
  if (supperShow_.on()) page_ = supperShow_.page(party_, supper_);
  else if (roundShow_.on()) page_ = roundShow_.page(now, party_, round_);
  else page_ = lobby_.page(now, radioState(now), party_);
  leaveBox_.cover(page_, party_);
  if (guard_.follow(now, page_)) board_.letGoOfKeys();
  if (!toldLate_ && party_.atLeaf() && board_.pet().inQuietHours(board_.epoch())) {
    toldLate_ = true;
    news_.say(T::StayingUp);
  }
  const T notice = roundShow_.takeNotice();
  if (notice != kNoText) news_.say(notice);
  news_.step(now, party_, page_);
}

PartyScreen FriendVisit::screen() const {
  if (supperShow_.on()) return PartyScreen::Supper;
  return roundShow_.cardUp() ? PartyScreen::Round : PartyScreen::Table;
}

VisitWords FriendVisit::words(uint32_t now) const {
  VisitWords out;
  writePage(out);
  writeNews(now, out);
  if (screen() == PartyScreen::Supper) writeSupperCard(now, out);
  if (screen() == PartyScreen::Round) writeRoundCard(now, out);
  return out;
}

void FriendVisit::writePage(VisitWords& out) const {
  say(out.strip, page_.strip, page_.args());
  say(out.box[0], page_.line1, page_.args());
  say(out.box[1], page_.line2, page_.args());
  for (int i = 0; i < 3; ++i) say(out.keys[i], page_.keys[i]);
}

void FriendVisit::writeNews(uint32_t now, VisitWords& out) const {
  if (leaveBox_.open() && news_.aboutMyKnock()) return;  // the box asks something else
  ShownLine& line = news_.aboutMyKnock() ? out.box[0] : out.strip;
  if (news_.showing()) line.what = news_.text(line.text, sizeof(line.text));
  else if (supperShow_.on() && supperShow_.telling(now))
    out.strip.what = supperShow_.text(now, out.strip.text, sizeof(out.strip.text));
}

CardLine FriendVisit::cardLine(uint32_t now) const {
  return supperShow_.cardLine(now, supper_, pay_, board_.pet().s.full < rules::kCallBelow);
}

void FriendVisit::writeSupperCard(uint32_t now, VisitWords& out) const {
  const CardLine line = cardLine(now);
  if (line == CardLine::Gain) gainLine(pay_.gain, out.cardLine.text, sizeof(out.cardLine.text));
  else say(out.cardLine, cardText(line));
}

// The two lines of the page have their place on the card. The box over it is for a question.
void FriendVisit::writeRoundCard(uint32_t now, VisitWords& out) const {
  const PartyPage page = roundShow_.page(now, party_, round_);
  say(out.together, page.line1, page.args());
  say(out.cardLine, page.line2, page.args());
  if (!leaveBox_.open()) out.box[0] = out.box[1] = {};
}

int FriendVisit::pets(uint32_t now, ShownPet (&out)[kShownPets]) const {
  int n = 0;
  const bool friends = party_.atLeaf(), card = roundShow_.cardUp();
  const uint8_t mine = card ? party_.seatOfMine() : party_.mySeat();
  if (!friends || (mine == kNoSeat && !card))  // the card shows players only
    out[n++] = {0, false, &card_, true, 0, moves_.of(kNoSeat).waveAt, glowAt(kNoSeat)};
  for (uint8_t i = 0; friends && i < kPartyMax; ++i) {
    const SeatRecord* seat = party_.seat(i);
    if (seat == nullptr) continue;
    if (seat->state == SeatState::Held && !card) continue;  // only its points are still here
    out[n++] = {i, true, &seat->card, i == mine, moves_.mist(now, i), moves_.of(i).waveAt, glowAt(i)};
  }
  return n;
}

uint32_t FriendVisit::glowAt(uint8_t seat) const {
  const uint32_t greeted = moves_.of(seat).glowAt;
  const uint32_t thanked = seat == kNoSeat ? 0 : supperShow_.of(seat).glowAt;
  if (greeted == 0 || thanked == 0) return greeted | thanked;
  return timeReached(greeted, thanked) ? greeted : thanked;
}

}  // namespace pet
