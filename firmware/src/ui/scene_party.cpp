// The Friends scene (Feature 7): passes the keys on to the visit, and puts what it shows into the picture. What is
// shown when is decided in friend_visit; party_view draws it.
#include <Arduino.h>

#include <algorithm>

#include "party_ui.h"
#include "party_view.h"
#include "pet_games.h"
#include "ui_internal.h"

namespace app {
namespace {

PartyView view;

pet::Press pressOf(Kind kind) {
  switch (kind) {
    case Kind::Down: return pet::Press::Down;
    case Kind::Short: return pet::Press::Short;
    case Kind::Long: return pet::Press::Long;
    case Kind::Repeat: return pet::Press::Repeat;
    case Kind::HoldStart: return pet::Press::NuzzleStart;
    case Kind::HoldEnd: return pet::Press::NuzzleEnd;
  }
  return pet::Press::Up;
}

// What one pet brought, has and does at the supper.
void addPlate(PartyMember& member, uint32_t now) {
  const pet::Supper& supper = friendVisit().supper();
  const pet::SupperShow& show = friendVisit().supperShow();
  const pet::SupperActs& acts = show.of(member.seat);
  member.brought = supper.broughtBy(member.seat);
  member.plate = supper.plateOf(member.seat, member.tea);
  member.watching = !supper.eats(member.seat);
  member.highlighted = member.seat == show.picked();
  member.acts.hop = msSince(now, acts.hopAt);
  member.acts.splash = msSince(now, acts.splashAt);
  member.acts.chew = msSince(now, acts.chewAt);
  member.acts.sparkle = msSince(now, acts.sparkleAt);
}

void addPets(uint32_t now) {
  pet::ShownPet pets[pet::kShownPets];
  const int n = friendVisit().pets(now, pets);
  for (int i = 0; i < n; ++i) {
    PartyMember& member = view.add(pets[i].seat, *pets[i].card);
    member.own = pets[i].own;
    member.mist = pets[i].mist;
    member.acts.wave = msSince(now, pets[i].waveAt);
    member.acts.glow = msSince(now, pets[i].glowAt);
    if (pets[i].seated && friendVisit().supperShow().on()) addPlate(member, now);
  }
}

void addSupper(uint32_t now) {
  const pet::SupperShow& show = friendVisit().supperShow();
  view.course = show.course();
  view.timeLeft = show.timeLeft(now, friendVisit().party());
  if (view.course == pet::Course::Finale) view.finaleMs = msSince(now, show.courseAt());
}

void addRound() {
  const pet::FriendVisit& visit = friendVisit();
  view.rowCount = uint8_t(visit.roundShow().rows(visit.party(), visit.round(), view.rows));
  view.game = visit.party().table().game;
  view.total = visit.round().total();
  view.goal = visit.round().goal();
}

}  // namespace

bool partyOpen() { return friendVisit().isOpen(); }

bool partyGlows(const AppContext& c, uint32_t now) {
  const pet::FriendVisit& visit = friendVisit();
  return c.scene == Scene::Party && visit.party().atLeaf() &&
         pet::motifAt(visit.card().motif, msSince(now, visit.myGlowAt())).on;
}

void openFriends(AppContext& c, uint32_t now) {
  if (c.pet->canVisit() == pet::Reaction::Asleep) {
    c.pet->wake();
    markDirty(true);
  }
  const pet::Reaction welcome = c.pet->canVisit();
  if (welcome == pet::Reaction::Ok) return friendVisit().open(now, pet::games::kGamesRev);
  c.scene = Scene::Home;
  if (welcome == pet::Reaction::Refused) showToast(c, "let it hatch first", now);
  else react(c, welcome, Anim::None, now);
}

void partyStep(uint32_t now) { friendVisit().step(now); }

void handleParty(AppContext& c, const Ev& e, uint32_t now) {
  if (!friendVisit().key(now, pet::Button(uint8_t(e.b)), pressOf(e.k))) c.midDown = false;  // holding on fills no bar
}

void drawFriends(AppContext& c, uint32_t now) {
  pet::FriendVisit& visit = friendVisit();
  view.clear();
  view.screen = visit.screen();
  view.leafOut = visit.party().atLeaf();
  view.need = c.pet->topNeed();
  view.wornOut = c.pet->s.energy == 0;
  view.words = visit.words(now);
  addPets(now);
  if (view.screen == pet::PartyScreen::Supper) addSupper(now);
  if (view.screen == pet::PartyScreen::Round) addRound();
  drawParty(c, view, now);
  if (visit.roundShow().listOpen()) {
    pet::Game list[pet::kGameCount];
    const int n = listGames(visit.roundShow().games(), list);
    drawGameList(list, n, int(std::find(list, list + n, visit.roundShow().marked()) - list));
  }
  if (view.screen == pet::PartyScreen::Table) c.pet->markShown(view.need);
  visit.drawn();
}

// ---------------------------------------------------------------- a game that all play at the same time
bool partyGameRuns() { return friendVisit().playing(); }

bool partyGamePress(uint32_t now) { return friendVisit().gameKey(now); }

void partyGameEnded(AppContext& c, const pet::games::GameOutcome& out, uint32_t now) {
  if (out.aborted) return friendVisit().gameLeft(now);
  friendVisit().gameEnded(now, uint8_t(std::min<uint16_t>(out.score, 255)), payGame(c, out, now));
}

}  // namespace app
