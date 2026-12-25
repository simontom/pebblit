// Pure C++17 mini-game types and controllers. Zero Arduino or HAL dependencies.
#pragma once
#include <cstdint>

#include "pet.h"
#include "pet_interfaces.h"

namespace pet::games {

// Boards that play together tell each other this number (gamesRev in TableFrame and SeatFrame), because they share only
// the seed of a round. Raise it whenever a game changes: a rule, a speed, a length, how it scores, the order or number
// of its random draws, or what the three functions below return. Boards with different numbers have supper together,
// but do not play. The way a RoundBot plays does not count.
constexpr uint8_t kGamesRev = 1;

// The random numbers of a round, for the player's own board and for every bot. Nothing but the game may draw from them.
inline pet::Pcg32 roundRng(uint32_t seed) { return pet::Pcg32(seed); }

// Another seed for every `salt`: neighbouring salts give rounds that have nothing in common (murmur3's finalizer).
constexpr uint32_t mixSeed(uint32_t seed, uint32_t salt) {
  uint32_t h = seed ^ ((salt + 1u) * 0x9E3779B9u);
  h = (h ^ (h >> 16)) * 0x85EBCA6Bu;
  h = (h ^ (h >> 13)) * 0xC2B2AE35u;
  return h ^ (h >> 16);
}

// The seed for the friend in `seat` when the table plays `seed`. In Three Leaves and Echo Glow the first to answer
// would show the others the solution, so each seat gets answers of its own, as hard as everyone's. The other games are
// the same for all.
constexpr uint32_t seatSeed(pet::Game game, uint32_t seed, uint8_t seat) {
  return game == pet::Game::Leaves || game == pet::Game::Echo ? mixSeed(seed, seat) : seed;
}

enum class PressKind : uint8_t { Down, Short, Long };

struct ContinuousInput {
  bool leftHeld = false;
  bool rightHeld = false;
  bool hasTilt = false;
  float tiltNorm = 0.0f;  // [-1.0f .. +1.0f], calibrated and flip-adjusted
};

struct GameOutcome {
  pet::Game game = pet::Game::Leaves;
  bool finished = false;
  bool aborted = false;
  bool won = false;
  uint16_t score = 0;
  bool workout = false;
};

}  // namespace pet::games
