// What the screen has to remember about the pets around the leaf (Feature 7): when each one began to wave, to glow or
// to fade. The air only tells how often a pet has waved so far. Also the card that my own pet shows. Pure C++17.
#pragma once
#include <cstdint>

#include "party.h"

namespace pet {

PartyCard cardFor(const Pet& pet, uint8_t games);  // `games`: those that this board can play, bit int(Game)
bool sameCard(const PartyCard& a, const PartyCard& b);

constexpr uint8_t kGestureCounts = 16;  // the counters of waves and glows start again after so many

// A counter of PartyLive, as it comes in. Only a step forward is something new: a new host may tell an older count
// until the friend itself has spoken to it.
class HeardCount {
 public:
  HeardCount() = default;
  explicit HeardCount(uint8_t first) : last_(first), newest_(first) {}
  bool goesUp(uint8_t count, uint8_t counts);
  uint8_t last() const { return last_; }

 private:
  uint8_t last_ = 0, newest_ = 0;
};

struct SeatMoves {
  uint32_t waveAt = 0, glowAt = 0;  // 0: not yet
  uint32_t awayAt = 0;              // 0: it is here
};

class PartyMoves {
 public:
  void step(uint32_t now, Party& party);  // each loop, after Party::step()
  // kNoSeat: my own pet, also while it has none.
  const SeatMoves& of(uint8_t seat) const { return seat < kWireSeats ? seats_[seat].moves : own_.moves; }
  uint8_t mist(uint32_t now, uint8_t seat) const;  // 0: clear, 1 to 3: thicker and thicker

 private:
  struct Seat {
    uint32_t nonce = 0;  // who sits there, 0: nobody
    HeardCount wave, glow;
    SeatMoves moves;
  };
  static void follow(uint32_t now, Seat& seat, uint32_t nonce, const PartyLive& live);

  Seat seats_[kWireSeats] = {};
  Seat own_;
};

}  // namespace pet
