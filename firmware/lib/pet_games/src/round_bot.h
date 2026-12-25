// A player for the virtual friends of the console: it really plays a round of one of the seven games, as well as its
// skill allows. Pure C++17, no heap, under 200 bytes. It knows nothing of the pet, so it can never touch the pet's own
// random numbers.
#pragma once
#include <cstdint>
#include <variant>

#include "game_dance.h"
#include "game_drip.h"
#include "game_echo.h"
#include "game_lamb.h"
#include "game_leaves.h"
#include "game_lift.h"
#include "game_skip.h"

namespace pet::games {

class RoundBot {
 public:
  // `seed` is what the board of this friend would play with: seatSeed() of the table's seed. Skill 0-100, more counts
  // as 100. Two bots started alike play alike, so friends at one table need different skills. No step() may come
  // before `now`: a round of Lamb Crossing would be over at once.
  void start(pet::Game game, uint32_t seed, uint32_t now, uint8_t skill, bool slowDance);
  bool step(uint32_t now);  // once per frame; false when the round is over
  uint8_t score() const;    // so far, and still there after the round

  // The game it plays, for tests; nullptr while it plays another one.
  template <class G>
  const G* playing() const {
    return std::get_if<G>(&game_);
  }

 private:
  // What the bot does in one frame of a running game.
  void think(uint32_t now);
  void act(LeavesGame& g, uint32_t now);
  void act(EchoGame& g, uint32_t now);
  void act(LiftGame& g, uint32_t now);
  void act(SkipGame& g, uint32_t now);
  void act(DanceGame& g, uint32_t now);
  void act(DripGame& g, uint32_t now);
  void act(LambGame& g, uint32_t now);

  void plan(uint32_t at);
  bool due(uint32_t now);  // true once per plan, in the first frame at or after its time
  int32_t timing();  // how many ms off the next press is
  uint32_t aim(uint32_t now, int mark, uint32_t periodMs);
  pet::Button choose(pet::Button right, uint32_t slipPermille);

  std::variant<LeavesGame, EchoGame, LiftGame, DanceGame, DripGame, SkipGame, LambGame> game_;
  pet::Pcg32 round_;  // only the games draw from it, so the bot gets the round that everybody plays
  pet::Pcg32 hands_;  // the bot's own luck
  uint32_t actAt_ = 0;
  bool planned_ = false;
  uint8_t goalX_ = 0;  // where it walks to in Drip Catch
  uint8_t next_ = 0;   // the stone (Echo) or note (Dance) to press next
  uint8_t lack_ = 0;   // 100 - skill
  bool running_ = false;
};

}  // namespace pet::games
