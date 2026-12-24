#include "result_text.h"

#include <cstdio>

#include "game_dance.h"

namespace pet::games {

void soloResultText(const GameOutcome& out, bool newBest, char* text, size_t cap) {
  const unsigned score = out.score;
  const bool best = newBest && score > 0;
  switch (out.game) {
    case Game::Leaves: std::snprintf(text, cap, out.won ? "what a game!" : "good try!"); break;
    case Game::Echo: std::snprintf(text, cap, "echoed %u glow%s%s", score, score == 1 ? "" : "s", out.won ? "!" : ""); break;
    case Game::Lift: {
      const char* lifts = score == 1 ? "lift" : "lifts";
      std::snprintf(text, cap, best ? "%u %s! new best!" : out.won ? "%u %s - so strong!" : "%u %s - nice try!", score, lifts);
      break;
    }
    case Game::Dance:
      std::snprintf(text, cap, "danced %u/%d steps%s", score, DanceGame::kNotes, out.won ? "!" : "");
      break;
    case Game::Drip:
      std::snprintf(text, cap, best ? "caught %u! new best!" : out.won ? "caught %u drips!" : "caught %u - nice try!", score);
      break;
    case Game::Skip:
      std::snprintf(text, cap, best ? "skipped %u! new best!" : out.won ? "skipped %u times!" : "skipped %u - nice try!", score);
      break;
    case Game::Lamb:
      std::snprintf(text, cap, best ? "%u across! new best!" : out.won ? "%u times across!" : "%u across - nice try!", score);
      break;
  }
}

uint32_t soloResultMs(Game game) {
  switch (game) {
    case Game::Leaves: return 1800;
    case Game::Echo:
    case Game::Dance: return 2500;
    default: return 3000;
  }
}

}  // namespace pet::games
