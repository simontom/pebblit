// A friend without a player: it takes the games of a PartyRound and really plays them (Feature 7). For the virtual
// friends of the console and for a bare board that visits a Pebblit. Pure C++17.
#pragma once
#include <cstdint>

#include "party_round.h"
#include "round_bot.h"

namespace pet::games {

class RoundPlayer {
 public:
  // Each loop, after PartyRound::step(). Skill 0-100. The bot moves once per frame of kFrameMs, as a game on a screen.
  void step(uint32_t now, PartyRound& round, uint8_t seat, uint8_t skill);
  bool playing() const { return playing_; }

 private:
  RoundBot bot_;
  bool playing_ = false;
  uint32_t frameAt_ = 0;
};

}  // namespace pet::games
