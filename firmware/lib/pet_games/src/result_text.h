// What the toast says after a game that was played alone, and how long it stays.
#pragma once
#include <cstddef>

#include "pet_games.h"

namespace pet::games {

constexpr size_t kResultTextLen = 32;  // room for the longest one

void soloResultText(const GameOutcome& out, bool newBest, char* text, size_t cap);
uint32_t soloResultMs(pet::Game game);

}  // namespace pet::games
