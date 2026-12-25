// The points of a running game, as friends see them: what GameOutcome::score says at its end.
#pragma once
#include <cstdint>

#include "game_dance.h"
#include "game_drip.h"
#include "game_echo.h"
#include "game_lamb.h"
#include "game_leaves.h"
#include "game_lift.h"
#include "game_skip.h"

namespace pet::games {

inline uint8_t pointsOf(const LeavesGame& g) { return uint8_t(g.wins()); }
inline uint8_t pointsOf(const EchoGame& g) { return uint8_t(g.best()); }
inline uint8_t pointsOf(const LiftGame& g) { return uint8_t(g.lifted()); }
inline uint8_t pointsOf(const DanceGame& g) { return uint8_t(g.hits()); }
inline uint8_t pointsOf(const DripGame& g) { return uint8_t(g.caught()); }
inline uint8_t pointsOf(const SkipGame& g) { return uint8_t(g.totalSkips()); }
inline uint8_t pointsOf(const LambGame& g) { return uint8_t(g.crossings()); }

}  // namespace pet::games
