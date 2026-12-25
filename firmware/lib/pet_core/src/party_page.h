// What the player reads and may press while a leaf is looked for and around it (Feature 7). The tables "Finding a
// leaf" and "Around the leaf" of docs/superpowers/FEATURE7_FRIEND_VISITS_SPEC.md, in their order. Pure C++17.
#pragma once
#include <cstdint>

#include "party.h"
#include "party_text.h"

namespace pet {

enum class RadioState : uint8_t { Busy, StillBusy, Starting, Failed, Ready };

constexpr uint8_t kNoLeaf = 0xFF;
constexpr uint32_t kListenMs = 1500;                       // before it says that nobody is there
constexpr uint32_t kHereMs = 6000, kHoldHomeMs = 2000;  // what a guest reads, in turn

struct PartyPage {
  PartyText strip = kNoText, line1 = kNoText, line2 = kNoText;
  PartyText keys[3] = {kNoText, kNoText, kNoText};  // LEFT, MIDDLE, RIGHT: a label also says what the press does
  char name[kCardNameLen + 1] = "";                 // the values of its texts
  const char* word = "";                            // a game or its unit
  uint8_t n = 0, m = 0;
  uint8_t leaf = kNoLeaf;  // the entry of Party::leaves() that KeyJoin means, until the next frame comes in
  LeafKey key;             // of the leaf that it is about
  uint32_t about = 0;      // changes when the same keys mean something else without a press of mine

  TextArgs args() const { return {name, word, n, m}; }
};

// Is my pet at the leaf, on the screen? Also while it knocks for a seat that it has lost.
void setKeys(PartyPage& page, PartyText left, PartyText middle, PartyText right = kNoText);

// The box "leave the leaf?" over the page of the leaf. It closes by itself when my pet is there no more.
class LeaveBox {
 public:
  bool ask(const Party& party);  // false: my pet is at no leaf
  void close() { open_ = false; }
  bool open() const { return open_; }
  void cover(PartyPage& page, const Party& party);  // each loop

 private:
  bool open_ = false;
};

// The player's side of the search for a leaf: since when it listens, and which leaf it looks at. That is the first of
// the list until Next is pressed; then the choice stays on its leaf when the list is sorted anew.
class PartyLobby {
 public:
  void open(uint32_t now) { *this = PartyLobby(now); }  // it listens from now on
  // Build it after the frames of this loop and before its presses.
  PartyPage page(uint32_t now, RadioState radio, const Party& party);
  LeafKey next(const LeafList& leaves);  // the leaf that it looks at now

  explicit PartyLobby(uint32_t now = 0) : since_(now) {}

 private:
  enum class Choice : uint8_t { First, Listed, Own };

  uint8_t chosen(const LeafList& leaves);  // size(): the entry after the last leaf, for an own one
  // For a lonely host: another leaf than its own, and its entry in the list. nullptr: there is none.
  const Leaf* leafWithRoom(const Party& party, uint8_t& index);
  PartyPage nobodyPage(uint32_t now, const Party& party) const;
  PartyPage lookingPage(uint32_t now, const Party& party);
  PartyPage lonelyHostPage(const Party& party);

  uint32_t since_ = 0;
  Choice choice_ = Choice::First;
  LeafKey picked_;   // while Listed
  LeafKey offered_;  // to a lonely host: it stays as long as it has room
};

}  // namespace pet
