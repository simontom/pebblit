// The board around a visit to friends (Feature 7): what the visit asks for, done with the pet, the save, the scenes and
// the games of this firmware. It decides nothing; the rules are in friend_visit.
#include "hal/save.h"
#include "party_ui.h"
#include "pet_games.h"
#include "points.h"
#include "ui_internal.h"

namespace app {
namespace {

using pet::Game;

class PartyBoard final : public pet::IVisitBoard {
 public:
  pet::Pet& pet() override { return *ctx().pet; }
  uint32_t epoch() const override { return nowEpoch(); }
  void petChanged() override { markDirty(); }
  void savePet() override { forceSave(); }
  void loadPals(pet::Pals& out) override { save::loadPals(out); }
  bool storePals(const pet::Pals& pals) override { return save::storePals(pals); }
  void loadKnown(pet::KnownFriends& out) override { save::loadKnown(out); }
  bool storeKnown(const pet::KnownFriends& known) override { return save::storeKnown(known); }

  bool leafShown() const override { return ctx().scene == Scene::Party; }
  bool gameShown(Game game) const override { return ctx().scene == gameSceneOf(game); }
  void showLeaf(uint32_t) override { setScene(ctx(), Scene::Party, true); }
  void showHome(uint32_t now, const char* goodbye) override {
    setScene(ctx(), Scene::Home, true);
    if (goodbye[0] != '\0') showToast(ctx(), goodbye, now, 2500);
  }
  void letGoOfKeys() override { swallowHeldButtons(ctx()); }

  void startGame(const pet::MyGame& mine) override {
    AppContext& c = ctx();
    c.gameRng = pet::games::roundRng(pet::games::seatSeed(mine.game, mine.seed, mine.seat));
    app::startGame(c, mine.game, mine.startMs, mine.slowDance);
  }
  uint8_t pointsSoFar(Game game) const override {
    using pet::games::pointsOf;
    const AppContext& c = ctx();
    switch (game) {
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
  void gameOver() override { reseedGames(ctx()); }
};

PartyRadio radio;
PartyBoard board;
pet::FriendVisit visit(radio, board);

}  // namespace

PartyRadio& partyRadio() { return radio; }
pet::FriendVisit& friendVisit() { return visit; }

}  // namespace app
