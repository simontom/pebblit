// Pure C++17 mini-game types and controllers. Zero Arduino or HAL dependencies.
#pragma once
#include <cstdint>

#include "pet.h"
#include "pet_interfaces.h"

namespace pet::games {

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
