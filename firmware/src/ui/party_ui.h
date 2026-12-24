// What the Friends scene keeps while friends are visited (Feature 7). Only scene_party.cpp and the console look in here.
#pragma once
#include "hal/net.h"
#include "party.h"
#include "party_life.h"
#include "party_moves.h"
#include "party_page.h"
#include "party_view.h"

namespace app {

struct PartyUi {
  struct RadioAir final : pet::IPartyAir {
    void send(const uint8_t* data, size_t len) override { net::partySend(data, len); }
  };

  bool open = false;       // from the menu item until the way home
  bool radio = false;      // the radio is mine; also a moment longer, for the goodbye
  bool drawn = false;      // the scene has been on the screen: the start of the radio may hold the loop up
  bool met = false;        // the session of this visit runs
  bool askLeave = false;   // the box "leave the leaf?"
  bool toldLate = false;   // "staying up for friends" was said

  RadioAir air;
  pet::Party party{air};
  pet::PartyCard card;  // as the friends have it

  pet::RadioRequest request;
  pet::PartyLobby lobby;
  pet::PartyPatience patience;
  pet::KeyGuard guard;
  pet::NewsLine news;
  pet::PartyMoves moves;
  pet::PartyPage page;  // what is on the screen, and what its keys mean
  PartyView view;
};

PartyUi& partyUi();

}  // namespace app
