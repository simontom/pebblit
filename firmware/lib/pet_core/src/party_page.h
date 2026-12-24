// What the player reads and may press while a leaf is looked for and around it (Feature 7). The tables "Finding a
// leaf" and "Around the leaf" of docs/superpowers/FEATURE7_FRIEND_VISITS_SPEC.md, in their order. Pure C++17.
#pragma once
#include <cstdint>

#include "party.h"
#include "party_life.h"
#include "party_text.h"

namespace pet {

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

  TextArgs args() const { return {name, word, n, m}; }
};

// The player's side of the search for a leaf: since when it listens, and which leaf it looks at. The choice stays on
// that leaf when the list is sorted anew.
class PartyLobby {
 public:
  void open(uint32_t now) { *this = PartyLobby(now); }  // it listens from now on
  // Build it after the frames of this loop and before its presses.
  PartyPage page(uint32_t now, RadioState radio, const Party& party);
  void next(const LeafList& leaves);

  explicit PartyLobby(uint32_t now = 0) : since_(now) {}

 private:
  uint8_t chosen(const LeafList& leaves);  // size(): the entry after the last leaf, for an own one
  void choose(const LeafList& leaves, uint8_t index);
  PartyPage nobodyPage(uint32_t now, const Party& party) const;
  PartyPage lookingPage(uint32_t now, const Party& party);

  uint32_t since_ = 0;
  uint32_t table_ = 0, host_ = 0;
  bool own_ = false;
};

}  // namespace pet
