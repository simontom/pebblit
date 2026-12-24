#include "party_moves.h"

#include <algorithm>
#include <cstring>

namespace pet {
namespace {

constexpr uint32_t kMistStepMs = 1800;  // three steps between kAwayMs and kLostMs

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

void PartyMoves::step(uint32_t now, Party& party) {
  for (uint8_t i = 0; i < kWireSeats; ++i) {
    Seat& seat = seats_[i];
    const SeatRecord* record = party.seat(i);
    if (record == nullptr) {
      seat = {};
      continue;
    }
    const PartyLive& live = i == party.mySeat() ? party.live() : record->live;  // mine is newer than the host's word
    if (seat.nonce != record->nonce) {
      seat = {};
      seat.nonce = record->nonce;
    } else {
      if (live.wave() != seat.wave) seat.moves.waveAt = stamp(now);
      if (live.glow() != seat.glow) seat.moves.glowAt = stamp(now);
    }
    seat.wave = live.wave();
    seat.glow = live.glow();
    if (record->state != SeatState::Away) seat.moves.awayAt = 0;
    else if (seat.moves.awayAt == 0) seat.moves.awayAt = stamp(now);
  }
}

uint8_t PartyMoves::mist(uint32_t now, uint8_t seat) const {
  const uint32_t since = of(seat).awayAt;
  return since == 0 ? uint8_t(0) : uint8_t(1 + std::min<uint32_t>(2, elapsed(now, since) / kMistStepMs));
}

}  // namespace pet
