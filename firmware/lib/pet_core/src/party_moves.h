// What the screen has to remember about the pets around the leaf (Feature 7): when each one began to wave, to glow or
// to fade. The air only tells how often a pet has waved so far. Also the card that my own pet shows. Pure C++17.
#pragma once
#include <cstdint>

#include "party.h"

namespace pet {

PartyCard cardFor(const Pet& pet, uint8_t games);  // `games`: those that this board can play, bit int(Game)
bool sameCard(const PartyCard& a, const PartyCard& b);

struct SeatMoves {
  uint32_t waveAt = 0, glowAt = 0;  // 0: not yet
  uint32_t awayAt = 0;              // 0: it is here
};

class PartyMoves {
 public:
  void step(uint32_t now, Party& party);  // each loop, after Party::step()
  const SeatMoves& of(uint8_t seat) const { return seats_[seat < kWireSeats ? seat : 0].moves; }
  uint8_t mist(uint32_t now, uint8_t seat) const;  // 0: clear, 1 to 3: thicker and thicker

 private:
  struct Seat {
    uint32_t nonce = 0;  // who sits there, 0: nobody
    uint8_t wave = 0, glow = 0;
    SeatMoves moves;
  };
  Seat seats_[kWireSeats] = {};
};

}  // namespace pet
