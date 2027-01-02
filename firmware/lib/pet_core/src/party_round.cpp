#include "party_round.h"

#include <algorithm>

namespace pet {
namespace {

constexpr uint8_t kAllGames = (1u << kGameCount) - 1u;

// The others stop waiting so long after the common start. Never 0, which would mean "no limit".
uint32_t leftOfRound(uint32_t now, uint32_t start) {
  const uint32_t end = start + kRoundMs;
  return timeReached(now, end) ? 1u : end - now;
}

}  // namespace

// --- what the table and the others say

bool PartyRound::missesCard() const { return !mineOnTable() || table().phase == PartyPhase::Results; }

bool PartyRound::mineOnTable() const {
  return party_->atLeaf() && table().phase >= PartyPhase::Countdown && mine_ == thisRound();
}

bool PartyRound::isHere(uint8_t seat) const {
  const SeatRecord* const record = party_->seat(seat);
  return party_->atLeaf() && record != nullptr && record->state == SeatState::Here;
}

bool PartyRound::isThere(uint8_t seat) const {
  const SeatRecord* const record = party_->seat(seat);
  return record != nullptr && record->state != SeatState::Held;
}

const PartyLive* PartyRound::liveOf(uint8_t seat) const {
  const SeatRecord* const record = party_->seat(seat);
  if (record == nullptr) return nullptr;
  return seat == party_->mySeat() ? &party_->live() : &record->live;
}

RoundSeat PartyRound::of(uint8_t seat) const {
  RoundSeat s;
  const PartyLive* const live = liveOf(seat);
  if (live == nullptr) return s;
  s.plays = ((table().players >> seat) & 1u) != 0;
  if (live->round != table().round) return s;
  s.state = live->roundState();
  s.score = std::min(live->score, scoreCap(table().game));
  s.best = live->best();
  return s;
}

bool PartyRound::busy(uint8_t seat) const {
  const PartyLive* const live = liveOf(seat);
  if (live == nullptr || live->roundState() != RoundState::Playing) return false;
  const PartyPhase phase = table().phase;
  const bool together = phase == PartyPhase::Countdown || phase == PartyPhase::Playing;
  return !together || !of(seat).plays;
}

bool PartyRound::invited(uint8_t seat) const {
  const TableFrame& t = table();
  if (t.phase != PartyPhase::Offer || !isHere(seat) || busy(seat)) return false;
  return ((party_->seat(seat)->card.games >> uint8_t(t.game)) & 1u) != 0;
}

bool PartyRound::waitsFor(uint8_t seat) const {
  const RoundState state = of(seat).state;
  return invited(seat) && state != RoundState::Ready && state != RoundState::Watch;
}

// The share of whoever has left or is gone falls away, so that it never hurts the others. Its points stay.
uint16_t PartyRound::goal() const {
  uint16_t players = 0;
  for (uint8_t i = 0; i < kPartyMax; ++i) {
    const RoundSeat s = of(i);
    if (s.plays && isThere(i) && (s.state == RoundState::Playing || s.state == RoundState::Done)) ++players;
  }
  return uint16_t(players * winLine(table().game));
}

uint16_t PartyRound::total() const {
  uint16_t sum = 0;
  for (uint8_t i = 0; i < kPartyMax; ++i) {
    if (of(i).plays) sum = uint16_t(sum + of(i).score);
  }
  return sum;
}

bool PartyRound::rulesMatch() const {
  if (!party_->atLeaf()) return true;
  if (!party_->hosting() && table().gamesRev != party_->gamesRev()) return false;
  for (uint8_t i = 0; i < kPartyMax; ++i) {
    if (isHere(i) && party_->seat(i)->card.games == 0) return false;  // the host puts it so, see Party::onGuest()
  }
  return true;
}

uint8_t PartyRound::commonGames() const {
  if (!party_->atLeaf() || !rulesMatch()) return 0;
  uint8_t games = kAllGames;
  for (uint8_t i = 0; i < kPartyMax; ++i) {
    if (isHere(i)) games &= party_->seat(i)->card.games;
  }
  return games;
}

uint8_t PartyRound::secondsLeft(uint32_t now) const {
  uint32_t end = 0;
  if (!party_->deadline(end) || timeReached(now, end)) return 0;
  return uint8_t(std::min<uint32_t>((end - now + 999u) / 1000u, 255u));
}

// --- the keys

void PartyRound::choosing(bool open) {
  if (party_->live().choosing() == open) return;
  party_->live().setChoosing(open);
  party_->touch();
}

bool PartyRound::mayPropose() const {
  if (!party_->seatIsSure()) return false;  // the list may be open still
  const uint8_t me = party_->mySeat();
  if (!isHere(me) || busy(me) || table().phase != PartyPhase::Gather || party_->live().proposal != 0) return false;
  return somebodyFree() && commonGames() != 0;
}

bool PartyRound::somebodyFree() const {
  for (uint8_t i = 0; i < kPartyMax; ++i) {
    if (i != party_->mySeat() && isHere(i) && !busy(i)) return true;
  }
  return false;
}

bool PartyRound::propose(uint32_t now, Game game) {
  if (uint8_t(game) >= kGameCount || !mayPropose() || ((commonGames() >> uint8_t(game)) & 1u) == 0) return false;
  forgetRound();
  choosing(false);
  ask(now, game);
  return true;
}

// The number tells the host that this press was meant for now, not for a round that has been meanwhile.
void PartyRound::ask(uint32_t now, Game game) {
  PartyLive& mine = party_->live();
  mine.round = table().round;
  mine.proposal = uint8_t(uint8_t(game) + 1);
  party_->touch();
  proposedAt_ = now;
  proposedIn_ = table().phase;
}

bool PartyRound::again(uint32_t now) {
  const TableFrame& t = table();
  const uint8_t me = party_->mySeat();
  if (!isHere(me) || busy(me) || t.phase != PartyPhase::Results || !somebodyFree()) return false;
  if (((commonGames() >> uint8_t(t.game)) & 1u) == 0) return false;
  if (party_->live().round != t.round) forgetRound();  // else my result stays on the card
  ask(now, t.game);
  return true;
}

PartyRound::RoundId PartyRound::thisRound() const { return {table().round, table().seed, table().game}; }

bool PartyRound::asked() const {
  return invited(party_->mySeat()) && !(mine_ == thisRound()) && !(started_ == thisRound());
}

bool PartyRound::answer(bool play) {
  if (!asked()) return false;
  forgetRound();
  mine_ = thisRound();
  party_->live().round = mine_.round;
  party_->live().setRoundState(play ? RoundState::Ready : RoundState::Watch);
  return true;
}

void PartyRound::forgetRound() {
  PartyLive& mine = party_->live();
  mine.setRoundState(RoundState::None);
  mine.setBest(false);
  mine.score = 0;
  mine.proposal = 0;
  party_->touch();
}

// --- my game

bool PartyRound::takeTooLate() {
  const bool late = tooLate_;
  tooLate_ = false;
  return late;
}

bool PartyRound::takeStart(Game& game, uint32_t& seed, uint32_t& startMs, bool& slowDance) {
  if (!due_) return false;
  due_ = false;
  started_ = mine_;
  game = mine_.game;
  seed = mine_.seed;
  startMs = pressedAt_ = startMs_;
  slowDance = table().slowDance;
  say(RoundState::Playing);
  return true;
}

bool PartyRound::rested(uint32_t now) const {
  const bool waits = mine_.game == Game::Leaves || mine_.game == Game::Echo || mine_.game == Game::Skip;
  return waits && party_->live().roundState() == RoundState::Playing && elapsed(now, pressedAt_) >= kRestMs;
}

void PartyRound::report(uint8_t score, RoundState state, bool best) {
  PartyLive& mine = party_->live();
  if (mine.roundState() != RoundState::Playing) return;
  if (state == RoundState::Playing && score == mine.score && best == mine.best()) return;
  mine.score = score;
  mine.setBest(best);
  say(state);
}

void PartyRound::say(RoundState state) {
  party_->live().setRoundState(state);
  party_->touch();
}

// --- each loop

void PartyRound::step(uint32_t now) {
  followTable();
  const bool kept = kept_;
  kept_ = party_->hosting();
  if (kept_ && !kept) takeOver(now);
  if (kept_) hostStep(now);
  followProposal(now);  // after the host in me, or I would be asked my own question for a moment
  followStart(now);
}

// What I said about a round ends with it, but not a game that still runs. A result stays until I hear of another round:
// perhaps only my own copy of the table is through with this one, and my friends still play.
void PartyRound::followTable() {
  const uint32_t id = party_->atLeaf() ? table().head.table : 0;
  const bool moved = id != table_;
  table_ = id;
  const RoundState state = party_->live().roundState();
  if (state == RoundState::Playing) return;
  if (moved) {
    mine_ = {};
    return forgetRound();
  }
  if (state == RoundState::None) return;
  const bool waiting = state == RoundState::Ready;
  if (waiting && table().phase >= PartyPhase::Countdown) return;  // mine or not: followStart() decides
  const bool otherRound = !(mine_ == thisRound()) && (waiting || party_->live().round == table().round);
  const bool result = state == RoundState::Done || state == RoundState::Left;
  if (otherRound || (!result && table().phase < PartyPhase::Offer)) forgetRound();
}

void PartyRound::followProposal(uint32_t now) {
  PartyLive& mine = party_->live();
  if (mine.proposal == 0) return;
  const TableFrame& t = table();
  const bool takenUp = t.proposer == party_->mySeat() && uint8_t(t.game) + 1 == mine.proposal;
  if (takenUp && answer(true)) return;
  if (t.phase == proposedIn_ && t.round == mine.round && elapsed(now, proposedAt_) < kProposalMs) return;
  mine.proposal = 0;
  party_->touch();
}

// I said yes: may my game start? It has the same start as all the others, unless I am late.
void PartyRound::followStart(uint32_t now) {
  due_ = tooLate_ = false;
  const TableFrame& t = table();
  const uint8_t me = party_->mySeat();
  if (party_->live().roundState() != RoundState::Ready || me == kNoSeat || t.phase < PartyPhase::Countdown) return;
  uint32_t start = 0;
  party_->deadline(start);
  if (t.phase == PartyPhase::Playing) start -= kRoundMs;
  const bool in = of(me).plays && mine_ == thisRound() && t.phase != PartyPhase::Results;
  if (in && !timeReached(now, start)) return;
  const uint32_t late = elapsed(now, start);
  if (!in || late > kLateMs) {
    tooLate_ = true;
    return say(RoundState::Watch);
  }
  due_ = true;
  startMs_ = late <= kOnTimeMs ? start : now;
}

// --- the host leads through the round

// The table was somebody else's until now. An offer ends with its host, and so does a start that is still so far ahead
// that everybody can hear of it. A friend that plays already has a clock ahead of mine: then it is too late.
void PartyRound::takeOver(uint32_t now) {
  uint32_t start = 0;
  party_->deadline(start);
  bool tooLate = timeReached(now + kCancelMs, start);
  for (uint8_t i = 0; i < kPartyMax; ++i) tooLate = tooLate || (of(i).plays && of(i).state == RoundState::Playing);
  const PartyPhase phase = table().phase;
  if (phase == PartyPhase::Offer || (phase == PartyPhase::Countdown && !tooLate)) {
    party_->setPhase(now, PartyPhase::Gather, 0);
  }
  uint32_t end = 0;
  const bool ends = party_->deadline(end) && timeReached(now + kResultsMs, end);
  if (phase == PartyPhase::Results && !ends) party_->setPhase(now, phase, kResultsMs);  // no honest host said that
}

void PartyRound::hostStep(uint32_t now) {
  uint32_t end = 0;
  const bool timeIsUp = party_->deadline(end) && timeReached(now, end);
  switch (table().phase) {
    case PartyPhase::Supper: return;
    case PartyPhase::Gather: return takeUpProposal(now);
    case PartyPhase::Offer:
      if (timeIsUp || everyoneAnswered()) closeOffer(now);
      return;
    case PartyPhase::Countdown:
      if (timeIsUp) party_->setPhase(now, PartyPhase::Playing, leftOfRound(now, end));
      else if (stillIn() < 2) party_->setPhase(now, PartyPhase::Gather, 0);
      return;
    case PartyPhase::Playing:
      if (timeIsUp || stillIn() == 0) party_->setPhase(now, PartyPhase::Results, kResultsMs);
      return;
    case PartyPhase::Results:
      if (timeIsUp) party_->setPhase(now, PartyPhase::Gather, 0);
      else takeUpProposal(now);
      return;
  }
}

// Players that will start or have not finished.
uint8_t PartyRound::stillIn() const {
  uint8_t count = 0;
  for (uint8_t i = 0; i < kPartyMax; ++i) {
    const RoundSeat s = of(i);
    if (s.plays && isThere(i) && (s.state == RoundState::Ready || s.state == RoundState::Playing)) ++count;
  }
  return count;
}

// Around the leaf any game, and under the results the same one again.
void PartyRound::takeUpProposal(uint32_t now) {
  const bool again = table().phase == PartyPhase::Results;
  const uint8_t games = again ? commonGames() & bitOf(uint8_t(table().game)) : commonGames();
  for (uint8_t i = 0; i < kPartyMax; ++i) {
    const PartyLive* const live = isHere(i) ? liveOf(i) : nullptr;
    if (live == nullptr || live->proposal == 0 || live->round != table().round) continue;
    const uint8_t game = uint8_t(live->proposal - 1);
    const bool free = again ? live->roundState() != RoundState::Playing : live->roundState() == RoundState::None;
    if (!free || ((games >> game) & 1u) == 0) continue;
    party_->offerRound(now, Game(game), i, kOfferMs);
    return;
  }
}

bool PartyRound::everyoneAnswered() const {
  for (uint8_t i = 0; i < kPartyMax; ++i) {
    if (waitsFor(i)) return false;
  }
  return true;
}

void PartyRound::closeOffer(uint32_t now) {
  uint8_t players = 0, count = 0;
  bool young = false;
  for (uint8_t i = 0; i < kPartyMax; ++i) {
    if (!invited(i) || of(i).state != RoundState::Ready) continue;
    players |= bitOf(i);
    ++count;
    young = young || party_->seat(i)->card.stage == Stage::Pebbling;
  }
  if (count < 2) party_->setPhase(now, PartyPhase::Gather, 0);
  else party_->startRound(now, players, young, kCountdownMs);
}

}  // namespace pet
