// Every word that a party shows (Feature 7), in one place so that a test can measure it. Pure C++17.
#pragma once
#include <cstddef>
#include <cstdint>

#include "party_wire.h"
#include "pet.h"

namespace pet {

constexpr size_t kStripChars = 26, kBoxChars = 25, kKeyChars = 8;  // 6 pixels a letter

// Where a text stands: the line at the top of the screen, a box or toast, a soft key.
enum class TextPlace : uint8_t { Strip, Box, Key };

enum class PartyText : uint8_t {
  // finding a leaf
  WifiBusy, WifiStillBusy, RadioFailed, TryAgain, Listening, NoLeafYet, SetOne, LeafNear, OneMoment, SetByFriend,
  HereOf, OrOwnLeaf, LeafFull, OtherTime, NeedsVersion, Reaching, NoAnswer,
  // around the leaf
  LeafIsSet, HowToJoin, OtherLeaf, AtTheLeaf, HoldHome, StayingUp,
  // news
  Joins, WavesGoodbye, MistHides, IsBack, LostSight, GrewUp, KeepsLeaf, YouKeepLeaf,
  // the supper
  Hello, Bring, LookAlike, LookTwo, LookThree, Serve, Feeds, RiverServes, FavouriteDish, BerryTreat, TeaFor, Thanks,
  Finale, CardTitle, CardAlone, LovelyEvening, HappyAgain, NextIsYours, StillHungry, SupperJoy,
  SupperDew, NewFriend,
  // going home
  LeaveAsk, Bye, ByeWithJoy, ByeWithDew, CalmRiver, DriftsOn,
  // games together
  AskingFriends, Invitation, WaitingFor, MaybeLater, GameStarts, TooSleepy, GamesUpdate, Together, WhatATeam,
  LovelyRound, StillPlaying, Rested, InTheMist, YouMade, YouMadeBest, NextGame,
  // keys
  KeyBack, KeyRetry, KeySetLeaf, KeyJoin, KeyNext, KeyHome, KeyStay, KeyWave, KeyGlow, KeySupper, KeyPlay, KeyCracker,
  KeyDrop, KeyBerry, KeyLeft, KeyServe, KeyRight, KeySplash, KeyHop, KeyOk, KeyUp, KeyDown, KeyWatch, KeyPlayToo,
  KeyAgain, KeyLeaf,
  Count
};
constexpr unsigned kPartyTexts = unsigned(PartyText::Count);
constexpr PartyText kNoText = PartyText::Count;

struct TextArgs {
  const char* a = "";  // a name
  const char* b = "";  // another one, or a game or its unit
  unsigned n = 0, m = 0;
};

TextPlace placeOf(PartyText what);
void partyText(PartyText what, const TextArgs& args, char* out, size_t cap);  // cut to cap - 1 letters

void friendName(const PartyCard& card, char out[kCardNameLen + 1]);  // its name, its form, or `a friend`
void ownName(const PartyCard& card, char out[kCardNameLen + 1]);     // on my own screen: its name, or `Pebblit`
void gainLine(const SupperGain& gain, char* out, size_t cap);         // `+8 joy  +3 dew`, without what is 0
// The toast on the way home: what a supper that ended by it gave, else these words. kNoText: none.
void goodbyeLine(PartyText words, const SupperGain& gain, char* out, size_t cap);
PartyText lookText(uint8_t kindsOfDish);
const char* unitName(Game game, unsigned count);  // what its score counts: `crossings`, or 1 `crossing`

}  // namespace pet
