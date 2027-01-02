// The console commands of a party (Feature 7): `party sim 3 20`, `party friend 1 mute 5` and so on. Reading them, and
// doing those that need nothing but the session and the virtual friends. Pure C++17.
#pragma once
#include <cstdint>

#include "party_crowd.h"
#include "party_round.h"

namespace pet {

enum class PartyVerb : uint8_t {
  Unknown,
  Stat, Open, Leave,                // Stat: also `party` alone
  SetLeaf, Join, Supper, Offer, Yes, No,  // as the keys
  Skip,                             // ends a course, or the wait for the supper
  Sim, SimOff, Table, HostGone,     // the virtual friends
  FriendBack, FriendLeave, FriendOffer, FriendMute,
  FriendSick, FriendGrow, FriendStage, FriendName, FriendOld, FriendRules,  // what it is, also between two visits
  FriendPlay, FriendWatch, FriendSkill,
  RadioOk, RadioBusy, RadioFail, StampClear, FriendsClear, PayOn, PayOff,
};

struct PartyCommand {
  PartyVerb verb = PartyVerb::Unknown;
  uint8_t who = 0;     // Friend...: its number, from 1
  uint32_t value = 0;  // Sim: friends, Table: leaves, FriendMute: seconds, FriendStage: the stage, FriendSkill: 0-100
  Game game = Game::Leaves;  // Offer, FriendOffer
  uint8_t lossPercent = 0;
  bool air = false;    // Sim: and the real radio
  bool full = false;   // Table: they have no room
  char name[kCardNameLen + 1] = "";  // FriendName; "" = unnamed
};

PartyCommand readPartyCommand(const char* line);  // the whole line. Unknown: a slip, print kPartyUsage
extern const char* const kPartyUsage;
bool standsForKey(PartyVerb verb);  // the player is there, as with a press

// What a command can find on the board.
struct PartyDesk {
  Party& player;
  Supper& supper;
  PartyRound& round;
  PartyCrowd* crowd;  // nullptr: no `party sim`
  uint8_t leaf;       // the entry of Party::leaves() on the screen, or kNoLeaf
  bool fit;           // my pet can play a game now
};
// Returns the line to print: "ok", or why not. nullptr: that command is for the board itself.
const char* runPartyCommand(uint32_t now, const PartyCommand& command, const PartyDesk& desk);

}  // namespace pet
