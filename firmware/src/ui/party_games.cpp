// A game that the friends around the leaf play at the same time, each on its own board (Feature 7): starts mine when
// the round says so, tells the round how it goes, and comes back to the leaf at its end. The rules are in party_round,
// what is read and pressed in round_show, the pictures in party_round_view.
#include <algorithm>

#include "party_ui.h"
#include "points.h"

namespace app {
namespace {

using pet::Game;
using pet::RoundState;

uint8_t myPoints(const AppContext& c) {
  using pet::games::pointsOf;
  switch (partyUi().game.game) {
    case Game::Leaves: return pointsOf(c.leaves);
    case Game::Echo: return pointsOf(c.echo);
    case Game::Lift: return pointsOf(c.lift);
    case Game::Dance: return pointsOf(c.dance);
    case Game::Drip: return pointsOf(c.drip);
    case Game::Skip: return pointsOf(c.skip);
    case Game::Lamb: return pointsOf(c.lamb);
  }
  return 0;
}

void startMine(AppContext& c, uint32_t now) {
  PartyUi& ui = partyUi();
  Game game;
  uint32_t seed, startMs;
  bool slowDance;
  if (!ui.round.takeStart(game, seed, startMs, slowDance)) return;
  if (c.pet->canPlay() != pet::Reaction::Ok) {
    ui.round.report(0, RoundState::Watch, false);
    ui.news.say(pet::PartyText::TooSleepy);
    return;
  }
  ui.leaveBox.close();
  swallowHeldButtons(c);  // a held MIDDLE would leave the game at once
  c.gameRng = pet::games::roundRng(pet::games::seatSeed(game, seed, ui.party.mySeat()));
  ui.game = {true, game, now};
  startGame(c, game, pet::timeReached(now, startMs) ? startMs : now, slowDance);
}

// The round hears how my game went, and the next solo game gets luck of its own again.
void finishMine(AppContext& c, uint8_t score, RoundState how, bool best) {
  PartyUi& ui = partyUi();
  ui.game.running = false;
  ui.round.report(score, how, best);
  if (how == RoundState::Left) ui.roundShow.iLeft();
  reseedGames(c);
}

}  // namespace

bool partyGameRuns(const AppContext& c) {
  const PartyUi& ui = partyUi();
  return ui.open && ui.game.running && c.scene == gameSceneOf(ui.game.game);
}

bool partyGamePress(uint32_t now) {
  if (now == partyUi().game.startedAt) return false;
  partyUi().round.pressed(now);
  return true;
}

void partyGameEnded(AppContext& c, const pet::games::GameOutcome& out, uint32_t now) {
  const uint8_t score = uint8_t(std::min<uint16_t>(out.score, 255));
  if (out.aborted) finishMine(c, myPoints(c), RoundState::Left, false);
  else finishMine(c, score, RoundState::Done, payGame(c, out, now));
  const bool cardIsGone = !partyUi().round.mineOnTable();  // the others have gone on without me
  if (!out.aborted && cardIsGone) partyUi().news.say(pet::PartyText::YouMade, score);
  showLeaf(c, now);
}

void dropPartyGame(AppContext& c) {
  if (partyUi().game.running) finishMine(c, myPoints(c), RoundState::Left, false);
}

void stepRound(AppContext& c, uint32_t now) {
  PartyUi& ui = partyUi();
  ui.round.step(now);
  if (ui.open) startMine(c, now);
  if (partyGameRuns(c)) {
    if (!ui.round.rested(now)) {
      ui.round.report(myPoints(c), RoundState::Playing, false);
    } else {
      finishMine(c, myPoints(c), RoundState::Left, false);
      ui.news.say(pet::PartyText::Rested);  // or nobody would know why the game is gone
      showLeaf(c, now);
    }
  }
  ui.roundShow.step(now, ui.party, ui.round);
}

void addRound(PartyView& view, uint32_t now) {
  const PartyUi& ui = partyUi();
  view.screen = PartyScreen::Round;
  view.rowCount = uint8_t(ui.roundShow.rows(ui.party, ui.round, view.rows));
  view.game = ui.party.table().game;
  view.total = ui.round.total();
  view.goal = ui.round.goal();
  // The two lines of the page have their place on the card. The box over it is for a question.
  const pet::PartyPage page = ui.roundShow.page(now, ui.party, ui.round);
  if (page.line1 != pet::kNoText) say(view.together, page.line1, page.args());
  if (page.line2 != pet::kNoText) say(view.cardLine, page.line2, page.args());
  if (!ui.leaveBox.open()) view.box[0][0] = view.box[1][0] = '\0';
}

}  // namespace app
