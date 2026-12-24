#include "party_moves.h"

#include <algorithm>
#include <cstring>

#include "party_page.h"

namespace pet {
namespace {

constexpr uint32_t kMistStepMs = 1800;  // three steps between kAwayMs and kLostMs
constexpr uint32_t kMe = 1;             // any nonce: on every seat I am the same pet

uint32_t stamp(uint32_t now) { return now ? now : 1u; }  // 0 means never

}  // namespace

PartyCard cardFor(const Pet& pet, uint8_t games) {
  PartyCard card;
  std::strncpy(card.name, pet.s.name, kCardNameLen);
  card.stage = pet.s.stage;
  card.favourite = pet.favouriteFood();
  card.sick = pet.s.sick;
  for (int i = 0; i < kMotifSteps; ++i) card.motif[i] = pet.motif(i);
  card.games = games;
  return card;
}

bool sameCard(const PartyCard& a, const PartyCard& b) {
  const auto sameStep = [](const Pet::MotifStep& x, const Pet::MotifStep& y) {
    return x.colour == y.colour && x.len == y.len;
  };
  return std::strcmp(a.name, b.name) == 0 && a.stage == b.stage && a.favourite == b.favourite && a.sick == b.sick &&
         a.games == b.games && std::equal(a.motif, a.motif + kMotifSteps, b.motif, sameStep);
}

bool HeardCount::goesUp(uint8_t count, uint8_t counts) {
  const uint8_t steps = uint8_t(count - last_) % counts;
  last_ = count;
  if (steps == 0 || steps >= counts / 2 || count == newest_) return false;
  newest_ = count;
  return true;
}

void PartyMoves::follow(uint32_t now, Seat& seat, uint32_t nonce, const PartyLive& live) {
  if (seat.nonce != nonce) {
    seat = {nonce, HeardCount(live.wave()), HeardCount(live.glow()), {}};
    return;
  }
  if (seat.wave.goesUp(live.wave(), kGestureCounts)) seat.moves.waveAt = stamp(now);
  if (seat.glow.goesUp(live.glow(), kGestureCounts)) seat.moves.glowAt = stamp(now);
}

void PartyMoves::step(uint32_t now, Party& party) {
  if (atLeaf(party)) follow(now, own_, kMe, party.live());
  else own_ = {};
  for (uint8_t i = 0; i < kWireSeats; ++i) {
    Seat& seat = seats_[i];
    const SeatRecord* record = party.seat(i);
    if (record == nullptr) {
      seat = {};
      continue;
    }
    const uint32_t awayAt = seat.nonce == record->nonce ? seat.moves.awayAt : 0;
    if (i == party.mySeat()) {  // what I press is newer than the host's word
      seat = own_;
      seat.nonce = record->nonce;
    } else {
      follow(now, seat, record->nonce, record->live);
    }
    if (record->state != SeatState::Away) seat.moves.awayAt = 0;
    else seat.moves.awayAt = awayAt ? awayAt : stamp(now);
  }
}

uint8_t PartyMoves::mist(uint32_t now, uint8_t seat) const {
  const uint32_t since = of(seat).awayAt;
  return since == 0 ? uint8_t(0) : uint8_t(1 + std::min<uint32_t>(2, elapsed(now, since) / kMistStepMs));
}

}  // namespace pet
