// The Friends scene (Feature 7): opens the radio and the session, follows both, and does what the keys say. What is
// shown when is decided by the pure code in party_page and party_life; party_view draws it.
#include <Arduino.h>

#include <algorithm>

#include "hal/save.h"
#include "party_ui.h"
#include "ui_internal.h"

namespace app {
namespace {

using pet::PartyState;
using T = pet::PartyText;

PartyUi ui;

// ---------------------------------------------------------------- the radio
void askForRadio(uint32_t now) {
  ui.drawn = false;
  ui.request = pet::RadioRequest(now);
  if (ui.radio.on()) ui.request.got();  // the goodbye of the last visit is still going out
}

void retryRadio(uint32_t now) {
  ui.radio.stop();  // its start has failed
  askForRadio(now);
}

pet::RadioState radioState(uint32_t now) {
  return ui.radio.on() ? ui.radio.poll(now) : ui.request.state();
}

pet::PartyIdentity newIdentity() {
  pet::PartyIdentity me = {};
  net::partyMac(me.mac);
  me.nonce = esp_random() | 1u;  // never 0
  me.seed = esp_random();
  return me;
}

// Frames that my friends sent, then my own turn. Also after the way home, until the goodbye is out.
void stepSession(AppContext& c, uint32_t now) {
  if (ui.open && !ui.met) {
    ui.met = true;
    ui.radio.comeOut(now);
    ui.party.open(now, newIdentity(), ui.card);
    ui.party.setGamesRev(pet::games::kGamesRev);
    ui.lobby.open(now);
  } else if (!pet::sameCard(ui.card, ui.told)) {  // it grew up, or a sniffle came
    ui.party.setCard(ui.card);
  }
  ui.told = ui.card;
  ui.radio.step(now);
  net::PartyFrame frame = {};
  pet::takeFrames(now, ui.party, frame, [now](net::PartyFrame& next) { return ui.radio.receive(now, next); });
  ui.party.step(now);
  stepRound(c, now);
  stepSupper(c, now);
  ui.moves.step(now, ui.party);
}

void stepRadio(AppContext& c, uint32_t now) {
  if (ui.open && !ui.radio.on() && ui.drawn && ui.request.ask(now) && ui.radio.start()) ui.request.got();
  if (!ui.radio.on()) return;
  if (radioState(now) == pet::RadioState::Ready) stepSession(c, now);
  if (!ui.open && ui.party.state() == PartyState::Off) ui.radio.stop();
}

// ---------------------------------------------------------------- leaving
pet::SupperGain endVisit(AppContext& c, uint32_t now) {
  dropPartyGame(c);
  ui.open = false;
  ui.party.leave(now);
  return stepSupper(c, now);
}

void goHome(AppContext& c, uint32_t now, T words) {
  const pet::SupperGain gain = endVisit(c, now);
  setScene(c, Scene::Home, now, true);
  char line[pet::kBoxChars + 1];
  pet::goodbyeLine(words, gain, line, sizeof(line));
  if (line[0] != '\0') showToast(c, line, now, 2500);
}

// ---------------------------------------------------------------- what the screen says
void preparePage(AppContext& c, uint32_t now) {
  if (ui.show.on()) ui.page = ui.show.page(ui.party, ui.supper);
  else if (ui.roundShow.on()) ui.page = ui.roundShow.page(now, ui.party, ui.round);
  else ui.page = ui.lobby.page(now, radioState(now), ui.party);
  ui.leaveBox.cover(ui.page, ui.party);
  if (ui.guard.follow(now, ui.page)) swallowHeldButtons(c);
  if (!ui.toldLate && ui.party.atLeaf() && c.pet->inQuietHours(nowEpoch())) {
    ui.toldLate = true;
    ui.news.say(T::StayingUp);
  }
  const T notice = ui.roundShow.takeNotice();
  if (notice != pet::kNoText) ui.news.say(notice);
  ui.news.step(now, ui.party, ui.page);
}

void addGestures(PartyMember& member, uint8_t seat, uint32_t now) {
  member.acts.wave = msSince(now, ui.moves.of(seat).waveAt);
  member.acts.glow = msSince(now, glowStart(seat));
}

void addPets(uint32_t now) {
  const bool friends = ui.party.atLeaf();
  const uint8_t mine = ui.roundShow.cardUp() ? ui.party.seatOfMine() : ui.party.mySeat();
  if (!friends || (mine == pet::kNoSeat && !ui.roundShow.cardUp())) {  // the card shows players only
    PartyMember& own = ui.view.add(0, ui.card);
    own.own = true;
    addGestures(own, pet::kNoSeat, now);
  }
  for (uint8_t i = 0; friends && i < pet::kPartyMax; ++i) {
    const pet::SeatRecord* seat = ui.party.seat(i);
    if (seat == nullptr) continue;
    if (seat->state == pet::SeatState::Held && !ui.roundShow.cardUp()) continue;  // only its points are still here
    PartyMember& member = ui.view.add(i, seat->card);
    member.own = i == mine;
    member.mist = ui.moves.mist(now, i);
    addGestures(member, i, now);
    if (ui.show.on()) addPlate(member, now);
  }
}

void writeWords(uint32_t now) {
  const pet::PartyPage& page = ui.page;
  const T keys[3] = {page.keys[0], page.keys[1], page.keys[2]};
  if (page.strip != pet::kNoText) say(ui.view.strip, page.strip, page.args());
  if (page.line1 != pet::kNoText) say(ui.view.box[0], page.line1, page.args());
  if (page.line2 != pet::kNoText) say(ui.view.box[1], page.line2, page.args());
  for (int i = 0; i < 3; ++i)
    if (keys[i] != pet::kNoText) say(ui.view.keys[i], keys[i]);
  if (ui.leaveBox.open() && ui.news.aboutMyKnock()) return;  // the box asks something else
  if (!ui.news.showing()) {
    if (ui.show.on() && ui.show.telling(now)) ui.show.text(now, ui.view.strip, sizeof(ui.view.strip));
    return;
  }
  if (ui.news.aboutMyKnock()) ui.news.text(ui.view.box[0], sizeof(ui.view.box[0]));
  else ui.news.text(ui.view.strip, sizeof(ui.view.strip));
}

// ---------------------------------------------------------------- keys
void wave() {
  pet::PartyLive& live = ui.party.live();
  live.setWave(uint8_t(live.wave() + 1));
  ui.party.touch();
}

void glow() {
  pet::PartyLive& live = ui.party.live();
  live.setGlow(uint8_t(live.glow() + 1));
  ui.party.touch();
}

void press(AppContext& c, T key, uint32_t now) {
  if (key != pet::kNoText) ui.news.keyActs();
  if (pressSupper(key, now)) return;
  if (ui.roundShow.press(now, key, ui.party, ui.round, c.pet->canPlay() == pet::Reaction::Ok)) return;
  switch (key) {
    case T::KeyBack:
      if (ui.party.state() == PartyState::Joining) ui.party.cancelJoin(now);
      else goHome(c, now, pet::kNoText);
      break;
    case T::KeyRetry:
      retryRadio(now);
      preparePage(c, now);
      break;
    case T::KeySetLeaf: ui.party.setLeaf(now); break;
    case T::KeyJoin: ui.party.join(now, ui.page.leaf); break;
    case T::KeyNext: ui.guard.chose(ui.lobby.next(ui.party.leaves())); break;
    case T::KeyHome: goHome(c, now, T::Bye); break;
    case T::KeyStay: ui.leaveBox.close(); break;
    case T::KeyWave: wave(); break;
    case T::KeyGlow: glow(); break;
    default: break;
  }
}

}  // namespace

PartyUi& partyUi() { return ui; }

bool partyOpen() { return ui.open; }

void showLeaf(AppContext& c, uint32_t now) {
  setScene(c, Scene::Party, now, true);
  ui.guard = pet::KeyGuard();
  ui.roundShow.step(now, ui.party, ui.round);
  preparePage(c, now);
}

bool partyGlows(const AppContext& c, uint32_t now) {
  return c.scene == Scene::Party && ui.party.atLeaf() &&
         pet::motifAt(ui.card.motif, msSince(now, glowStart(ui.party.mySeat()))).on;
}

void openFriends(AppContext& c, uint32_t now) {
  if (c.pet->canVisit() == pet::Reaction::Asleep) {
    c.pet->wake();
    markDirty(true);
  }
  const pet::Reaction welcome = c.pet->canVisit();
  if (welcome != pet::Reaction::Ok) {
    c.scene = Scene::Home;
    if (welcome == pet::Reaction::Refused) showToast(c, "let it hatch first", now);
    else react(c, welcome, Anim::None, now);
    return;
  }
  dropPartyGame(c);
  ui.roundShow = pet::RoundShow();
  c.pet->keepCompany(true);  // now: the next minute may be bedtime
  ui.open = true;
  ui.met = ui.toldLate = false;
  ui.leaveBox.close();
  ui.card = pet::cardFor(*c.pet, pet::gamesFor(c.pet->s.stage));
  ui.lobby = pet::PartyLobby(now);
  ui.patience = pet::PartyPatience(now);
  ui.guard = pet::KeyGuard();
  ui.news = pet::NewsLine();
  ui.show = pet::SupperShow();
  save::loadPals(ui.pals);  // unreadable: "no supper yet"
  askForRadio(now);
  setScene(c, Scene::Party, now, true);
  preparePage(c, now);  // or the first frame would show the last page of the last visit
}

void partyStep(AppContext& c, uint32_t now) {
  if (ui.game.running && !partyGameRuns(c)) dropPartyGame(c);
  if (ui.open && c.scene != Scene::Party && !partyGameRuns(c)) endVisit(c, now);  // the console, a restored backup
  if (ui.open && c.pet->s.dormant) goHome(c, now, T::Bye);
  if (ui.open) ui.card = pet::cardFor(*c.pet, pet::gamesFor(c.pet->s.stage));
  stepRadio(c, now);
  if (ui.open) {
    if (partyGameRuns(c)) ui.patience.pressed(now);
    else preparePage(c, now);
    const T home = ui.patience.step(now, radioState(now), ui.party);
    if (home != pet::kNoText && !partyGameRuns(c)) goHome(c, now, home);
  }
  c.pet->keepCompany(ui.open);
}

void touchParty(uint32_t now) {
  ui.patience.pressed(now);
  ui.supper.pressed(now);
}

void handleParty(AppContext& c, const Ev& e, uint32_t now) {
  touchParty(now);
  if (!ui.guard.takes(now, pet::Button(uint8_t(e.b)), e.k == Kind::Down)) {
    c.midDown = false;  // holding on fills no bar
    return;
  }
  if (e.b == Btn::M && e.k == Kind::Long) {
    if (ui.roundShow.listOpen()) ui.roundShow.closeList(ui.round);
    else if (!ui.leaveBox.ask(ui.party)) goHome(c, now, pet::kNoText);
    return;
  }
  // The side keys act at once. MIDDLE waits for the release, because holding it means leaving.
  if (e.k == (e.b == Btn::M ? Kind::Short : Kind::Down)) press(c, ui.page.keys[int(e.b)], now);
}

void drawFriends(AppContext& c, uint32_t now) {
  ui.view.clear();
  ui.view.leafOut = ui.party.atLeaf();
  ui.view.need = c.pet->topNeed();
  ui.view.wornOut = c.pet->s.energy == 0;
  addPets(now);
  if (ui.show.on()) addSupper(c, now);
  writeWords(now);
  if (!ui.show.on() && ui.roundShow.cardUp()) addRound(ui.view, now);
  drawParty(c, ui.view, now);
  if (ui.roundShow.listOpen()) {
    pet::Game list[pet::kGameCount];
    const int n = listGames(ui.roundShow.games(), list);
    drawGameList(list, n, int(std::find(list, list + n, ui.roundShow.marked()) - list));
  }
  if (ui.view.screen == PartyScreen::Table) c.pet->markShown(ui.view.need);
  ui.drawn = true;
}

}  // namespace app
