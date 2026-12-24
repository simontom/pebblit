// What the Friends scene keeps while friends are visited (Feature 7). Only scene_party.cpp, scene_supper.cpp,
// party_games.cpp, party_round_view.cpp and the console look in here.
#pragma once
#include "party.h"
#include "party_life.h"
#include "party_moves.h"
#include "party_page.h"
#include "party_radio.h"
#include "party_round.h"
#include "party_view.h"
#include "round_show.h"
#include "supper.h"
#include "supper_pay.h"
#include "supper_show.h"

namespace app {

struct PartyGame {
  bool running = false;  // a game that the round has started, until it ends or is left
  pet::Game game = pet::Game::Leaves;
  uint32_t startedAt = 0;
};

struct PartyUi {
  bool open = false;       // from the menu item until the way home
  bool drawn = false;      // the scene has been on the screen: the start of the radio may hold the loop up
  bool met = false;        // the session of this visit runs
  bool toldLate = false;   // "staying up for friends" was said

  PartyRadio radio;  // mine from its start until the goodbye is out, a moment after the way home
  pet::Party party{radio};
  pet::PartyCard card;  // of my own pet, now
  pet::PartyCard told;  // as the friends have it

  pet::Supper supper{party};
  pet::SupperShow show;
  pet::Pals pals;     // the day of the last paid supper
  bool pays = true;   // the console can switch the reward off
  pet::SupperPay pay;  // what the supper on the screen has brought

  pet::PartyRound round{party};
  pet::RoundShow roundShow;
  PartyGame game;  // mine

  pet::RadioRequest request;
  pet::PartyLobby lobby;
  pet::PartyPatience patience;
  pet::LeaveBox leaveBox;
  pet::KeyGuard guard;
  pet::NewsLine news;
  pet::PartyMoves moves;
  pet::PartyPage page;  // what is on the screen, and what its keys mean
  PartyView view;
};

PartyUi& partyUi();
void showLeaf(AppContext& c, uint32_t now);  // back from a game: scene and page are ready for the next picture
void touchParty(uint32_t now);  // somebody is there: a key, or the console in place of one

// --- scene_supper.cpp: the supper in that scene
// After each Party::step(), and once after Party::leave(). Returns what a supper that ended just now has brought.
pet::SupperGain stepSupper(AppContext& c, uint32_t now);
void addSupper(const AppContext& c, uint32_t now);  // its part of the view, apart from the pets
void addPlate(PartyMember& member, const pet::PartyLive& live, uint32_t now);  // what one pet brought, has and does
bool pressSupper(pet::PartyText key, uint32_t now);  // false: no key of the supper
// --- party_games.cpp
void stepRound(AppContext& c, uint32_t now);  // after each Party::step(). Starts and ends my game
void dropPartyGame(AppContext& c);            // my game ends in another way than by itself: unpaid
void addRound(PartyView& view, uint32_t now);  // the result card, after the words of the page

uint32_t glowStart(uint8_t seat);  // of the newest glow of a pet, 0: none; kNoSeat: mine while it has no seat

}  // namespace app
