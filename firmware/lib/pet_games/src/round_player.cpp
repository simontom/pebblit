#include "round_player.h"

#include "pet_games.h"
#include "time_math.h"

namespace pet::games {
namespace {

constexpr uint32_t kFrameMs = 40;

}  // namespace

void RoundPlayer::step(uint32_t now, PartyRound& round, uint8_t seat, uint8_t skill) {
  pet::Game game = pet::Game::Leaves;
  uint32_t seed = 0, start = 0;
  bool slowDance = false;
  if (round.takeStart(game, seed, start, slowDance)) {
    frameAt_ = start;  // which has passed, so no frame comes before it
    bot_.start(game, seatSeed(game, seed, seat), start, skill, slowDance);
    playing_ = true;
  }
  playing_ = playing_ && round.playing();
  if (!playing_ || pet::elapsed(now, frameAt_) < kFrameMs) return;
  frameAt_ = now;
  playing_ = bot_.step(now);
  round.report(bot_.score(), playing_ ? RoundState::Playing : RoundState::Done, false);
}

}  // namespace pet::games
