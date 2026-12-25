#include "round_show.h"

#include <algorithm>
#include <cstdio>

namespace pet {
namespace {

using T = PartyText;

constexpr int kScreenWide = 160, kLetterWide = 6;

constexpr uint8_t bit(uint8_t place) { return uint8_t(1u << place); }

// A guest that has lost its seat for a moment still sees its table.
bool atTable(const Party& party) {
  const PartyState state = party.state();
  return state == PartyState::Hosting || state == PartyState::Seated || state == PartyState::Rejoining;
}

bool answered(RoundState state) { return state == RoundState::Ready || state == RoundState::Watch; }

void setKeys(PartyPage& page, T left, T middle, T right) {
  page.keys[0] = left;
  page.keys[1] = middle;
  page.keys[2] = right;
}

void nameOf(const Party& party, uint8_t seat, char out[kCardNameLen + 1]) {
  const SeatRecord* const record = party.seat(seat);
  if (record != nullptr) friendName(record->card, out);
  else std::snprintf(out, kCardNameLen + 1, "a friend");  // it asked, and went home
}

// Again asks for the same game, so all must be able to play it. With other rules the key says that.
bool mayAgain(const Party& party, const PartyRound& round) {
  const bool common = (round.commonGames() & bit(uint8_t(party.table().game))) != 0;
  return round.somebodyFree() && (common || !round.rulesMatch());
}

// The first friend whose answer is missing. When there is none, my host has yet to tell me.
uint8_t whoIsWaitedFor(const Party& party, const PartyRound& round) {
  for (uint8_t i = 0; i < kPartyMax; ++i) {
    if (round.waitsFor(i)) return i;
  }
  return party.table().hostSeat;
}

}  // namespace

// --- what is on the screen

void RoundShow::step(uint32_t now, const Party& party, PartyRound& round) {
  const TableFrame& t = party.table();
  if (t.round != round_ || t.seed != seed_) {
    closed_ = false;
    seconds_ = kLongest;
  }
  round_ = t.round;
  seed_ = t.seed;
  over_ = t.phase == PartyPhase::Results;
  if (t.phase == PartyPhase::Countdown) seconds_ = std::min(seconds_, round.secondsLeft(now));
  noteSeats(party);
  look(party, round);
  tellTheEnd(party, round);
}

void RoundShow::look(const Party& party, PartyRound& round) {
  if (listOpen()) {
    games_ = round.commonGames();
    if (!round.mayPropose()) closeList(round);
    else if ((games_ & bit(uint8_t(marked_))) == 0) {
      move(1);
      ++jumps_;
    }
  }
  view_ = viewOf(party, round);
  if (view_ == View::Asking || view_ == View::Asked) hoping_ = true;
}

RoundShow::View RoundShow::viewOf(const Party& party, const PartyRound& round) const {
  if (!atTable(party) || round.playing()) return View::Leaf;
  const TableFrame& t = party.table();
  const RoundState mine = round.of(party.mySeat()).state;
  switch (t.phase) {
    case PartyPhase::Supper: return View::Leaf;
    case PartyPhase::Gather: return round.asking() ? View::Asking : listOpen() ? View::List : View::Leaf;
    case PartyPhase::Offer:
      if (round.asked()) return View::Asked;
      if (!answered(mine)) return View::Leaf;  // not invited
      return t.proposer == party.mySeat() ? View::Asking : View::Waiting;
    case PartyPhase::Countdown:
      if (mine == RoundState::Done || mine == RoundState::Left) break;  // a very short game: the others begin only now
      return View::Countdown;
    case PartyPhase::Playing:
      if (mine == RoundState::Ready) return View::Countdown;  // my game begins in this loop
      break;
    case PartyPhase::Results:
      if (round.asking()) return View::Asking;
      break;
  }
  return closed_ ? View::Leaf : View::Card;
}

// Did something come of it? Everybody hears it when the others do not want to play.
void RoundShow::tellTheEnd(const Party& party, const PartyRound& round) {
  const PartyPhase phase = party.table().phase;
  if (!hoping_ || round.asking() || phase == PartyPhase::Offer || phase == PartyPhase::Countdown) return;
  if (phase == PartyPhase::Gather && atTable(party) && !round.playing()) notice_ = T::MaybeLater;
  hoping_ = false;
}

T RoundShow::takeNotice() {
  const T notice = notice_;
  notice_ = kNoText;
  return notice;
}

// --- words and keys

PartyPage RoundShow::page(uint32_t, const Party& party, const PartyRound& round) const {
  PartyPage page;
  const TableFrame& t = party.table();
  page.word = gameName(t.game);
  switch (view_) {
    case View::Leaf: break;
    case View::List:
      page.about = jumps_;
      page.strip = T::AtTheLeaf;
      page.n = party.hereCount();
      setKeys(page, T::KeyUp, T::KeyPlay, T::KeyDown);
      break;
    case View::Asking: page.line1 = T::AskingFriends; break;
    case View::Asked:
      page.about = t.seed;
      page.line1 = T::Invitation;
      nameOf(party, t.proposer, page.name);
      setKeys(page, T::KeyWatch, T::KeyPlayToo, kNoText);
      break;
    case View::Waiting:
      page.line1 = T::WaitingFor;
      nameOf(party, whoIsWaitedFor(party, round), page.name);
      setKeys(page, T::KeyWave, kNoText, T::KeyGlow);
      break;
    case View::Countdown:
      page.line1 = T::GameStarts;
      page.n = t.phase == PartyPhase::Countdown ? std::max<uint8_t>(1, seconds_) : uint8_t(1);
      break;
    case View::Card:
      page.line1 = T::Together;
      page.line2 = verdict(round);
      page.word = unitName(t.game, round.total());
      page.n = uint8_t(round.total());  // four times 60 at the most, see scoreCap()
      if (t.phase != PartyPhase::Results) setKeys(page, T::KeyWave, kNoText, T::KeyGlow);
      else setKeys(page, mayAgain(party, round) ? T::KeyAgain : kNoText, T::KeyLeaf, kNoText);
      break;
  }
  return page;
}

bool RoundShow::press(uint32_t now, T key, const Party& party, PartyRound& round, bool fit) {
  bool mine = false;
  switch (view_) {
    case View::Leaf:
      mine = key == T::KeyPlay;
      if (mine) openList(party, round, fit);
      break;
    case View::List: mine = pressInList(now, key, round, fit); break;
    case View::Asked: mine = pressAsked(key, round, fit); break;
    case View::Card: mine = pressOnCard(now, key, round, fit); break;
    default: break;
  }
  if (mine) look(party, round);
  return mine;
}

// --- the list of games

void RoundShow::openList(const Party& party, PartyRound& round, bool fit) {
  if (!atTable(party) || party.table().phase != PartyPhase::Gather || party.hereCount() < 2) return;
  if (!round.rulesMatch()) {
    notice_ = T::GamesUpdate;
  } else if (!fit) {
    notice_ = T::TooSleepy;
  } else if (round.mayPropose()) {
    round.choosing(true);
    view_ = View::List;
  } else if (!round.somebodyFree()) {
    notice_ = T::OneMoment;  // the others still play
  }
}

void RoundShow::closeList(PartyRound& round) {
  if (!listOpen()) return;
  round.choosing(false);
  view_ = View::Leaf;
}

void RoundShow::move(int step) {
  for (int i = 0; i < kGameCount; ++i) {
    marked_ = Game((int(marked_) + step + kGameCount) % kGameCount);
    if (games_ & bit(uint8_t(marked_))) return;
  }
}

bool RoundShow::pressInList(uint32_t now, T key, PartyRound& round, bool fit) {
  if (key == T::KeyUp) {
    move(-1);
  } else if (key == T::KeyDown) {
    move(1);
  } else if (key != T::KeyPlay) {
    return false;
  } else if (fit) {
    round.propose(now, marked_);
  } else {
    notice_ = T::TooSleepy;
    closeList(round);
  }
  return true;
}

// --- an invitation

bool RoundShow::pressAsked(T key, PartyRound& round, bool fit) {
  if (key != T::KeyWatch && key != T::KeyPlayToo) return false;
  const bool wants = key == T::KeyPlayToo;
  if (wants && !fit) notice_ = T::TooSleepy;
  round.answer(wants && fit);
  return true;
}

// --- the card

bool RoundShow::pressOnCard(uint32_t now, T key, PartyRound& round, bool fit) {
  if (!over_) return false;
  if (key == T::KeyLeaf) {
    closed_ = true;
  } else if (key != T::KeyAgain) {
    return false;
  } else if (!round.rulesMatch()) {
    notice_ = T::GamesUpdate;
  } else if (!fit) {
    notice_ = T::TooSleepy;
  } else {
    round.again(now);
  }
  return true;
}

// The table says only that a seat is held for its points. A goodbye comes from a pet that is here, and whoever is lost
// has been in the mist before.
void RoundShow::noteSeats(const Party& party) {
  for (uint8_t i = 0; i < kPartyMax; ++i) {
    const SeatRecord* const seat = party.seat(i);
    const SeatState state = seat != nullptr ? seat->state : SeatState::Empty;
    if (state != SeatState::Held) wentHome_ &= uint8_t(~bit(i));
    else if (seats_[i] == SeatState::Here) wentHome_ |= bit(i);
    seats_[i] = state;
  }
}

T RoundShow::rowText(const Party& party, const PartyRound& round, uint8_t seat) const {
  const RoundState state = round.of(seat).state;
  if (seat != party.mySeat()) {
    if (seats_[seat] == SeatState::Away) return T::InTheMist;
    const bool left = (wentHome_ & bit(seat)) != 0 || state == RoundState::Left;
    if (seats_[seat] == SeatState::Held) return left ? T::Rested : T::InTheMist;
  }
  if (state == RoundState::Done) return kNoText;
  return state == RoundState::Ready || state == RoundState::Playing ? T::StillPlaying : T::Rested;
}

int RoundShow::rows(const Party& party, const PartyRound& round, RoundRow (&out)[kPartyMax]) const {
  int count = 0;
  for (uint8_t i = 0; i < kPartyMax; ++i) {
    const RoundSeat seat = round.of(i);
    if (!seat.plays) continue;
    const T what = rowText(party, round, i);
    out[count++] = {i, what, seat.score, what == kNoText && seat.best};
  }
  return count;
}

T RoundShow::verdict(const PartyRound& round) const {
  if (!over_) return kNoText;
  const uint16_t goal = round.goal();  // 0: nobody finished
  return goal > 0 && round.total() >= goal ? T::WhatATeam : T::LovelyRound;
}

// The name is as long with one digit as with two: it does not jump when a score reaches 10.
void chipText(const char* name, uint8_t score, int players, char* out, size_t cap) {
  const int wide = kScreenWide / std::max(players, 1) - 4;  // 3 pixels in the colour of the seat, and air
  const int letters = std::min(int(kChipChars), wide / kLetterWide);
  std::snprintf(out, cap, "%.*s %u", letters - 3, name, unsigned(score));
}

}  // namespace pet
