// What a screen of a party shows (Feature 7), said without a word about the session. The scene keeps one PartyView,
// fills it before every frame and draws it:
//
//   view.clear();
//   for (every seat in use, in the order of the table) {
//     PartyMember& m = view.add(seat, card);
//     m.own = seat == mySeat;
//     m.acts.glow = msSince(now, glowStartMs[seat]);  ...
//   }
//   say(view.strip, pet::PartyText::AtTheLeaf, args);
//   say(view.keys[0], pet::PartyText::KeyWave);
//   drawParty(c, view, now);
//
// While no table is joined, the own pet is the only member. The own glow sets C_SEAM, so animateSeam() must not run
// after it while `acts.glow` plays.
#pragma once
#include <cstdint>

#include "party_text.h"
#include "round_show.h"
#include "party_wire.h"
#include "time_math.h"
#include "ui_internal.h"

namespace app {

constexpr uint16_t kLongAgo = 0xFFFF;  // of a movement: not now
constexpr uint16_t kNoTimeBar = 0xFFFF;

// For the fields of PartyActs. `startMs` 0 = never.
constexpr uint16_t msSince(uint32_t now, uint32_t startMs) {
  const uint32_t ms = pet::elapsed(now, startMs);
  return startMs && ms < kLongAgo ? uint16_t(ms) : kLongAgo;
}

// Movements of one pet, in ms since each began. Every one ends by itself, and they may overlap.
struct PartyActs {
  uint16_t wave = kLongAgo;     // rocks, with ripples on both sides
  uint16_t glow = kLongAgo;     // plays the motif of its card
  uint16_t hop = kLongAgo;
  uint16_t splash = kLongAgo;   // the thank-you
  uint16_t chew = kLongAgo;
  uint16_t sparkle = kLongAgo;  // a berry
};

struct PartyMember {
  pet::PartyCard card;
  uint8_t seat = 0;  // gives the colour
  bool own = false;
  uint8_t mist = 0;                     // 0 clear, 3 nearly gone
  bool highlighted = false;             // Serve: a frame round its name
  bool watching = false;                // sat down after Serve began: has no plate
  bool tea = false;                     // a cup of tea on its plate, whatever `plate` says
  pet::Dish brought = pet::Dish::None;  // lies on the leaf during Bring and Look
  pet::Dish plate = pet::Dish::None;    // from Serve on; None = nobody has served it yet
  PartyActs acts;
};

enum class PartyScreen : uint8_t { Table, Supper, Round };

struct PartyView {
  PartyScreen screen = PartyScreen::Table;
  pet::Course course = pet::Course::Hello;  // of the supper; Course::Card shows the card
  bool leafOut = false;                     // Table: a leaf lies on the water (not while looking for one)
  pet::Need need = pet::Need::None;         // Table: the icon beside the own pet
  bool wornOut = false;                     // the own pet shows its tired face
  uint16_t finaleMs = 0;                    // since the finale began
  uint16_t timeLeft = kNoTimeBar;           // of 1000, the bar under the strip
  char strip[pet::kStripChars + 1] = "";    // "" = clock and name, as everywhere
  char box[2][pet::kBoxChars + 1] = {};     // over any screen; both "" = no box
  char keys[3][pet::kKeyChars + 1] = {};
  char cardLine[pet::kBoxChars + 1] = "";
  // Round: the card of a game together. Its rows name seats of members.
  pet::Game game = pet::Game::Leaves;
  pet::RoundRow rows[pet::kPartyMax];
  uint8_t rowCount = 0;
  uint16_t total = 0, goal = 0;
  char together[pet::kBoxChars + 1] = "";  // cardLine holds the verdict

  void clear() { *this = PartyView(); }
  // One more pet, in the order of the table. A full table gives its last place again.
  PartyMember& add(uint8_t seat, const pet::PartyCard& card) {
    if (count_ < pet::kPartyMax) ++count_;
    PartyMember& member = members_[count_ - 1];
    member = PartyMember();
    member.seat = seat < pet::kPartyMax ? seat : uint8_t(pet::kPartyMax - 1);
    member.card = card;
    return member;
  }
  uint8_t count() const { return count_; }
  const PartyMember& at(int i) const { return members_[i < 0 ? 0 : i < pet::kPartyMax ? i : pet::kPartyMax - 1]; }
  const PartyMember* begin() const { return members_; }
  const PartyMember* end() const { return members_ + count_; }

 private:
  PartyMember members_[pet::kPartyMax] = {};
  uint8_t count_ = 0;
};

// Writes a text into a line, box or key of the view.
template <size_t N>
void say(char (&place)[N], pet::PartyText what, const pet::TextArgs& args = {}) {
  pet::partyText(what, args, place, N);
}

void drawParty(const AppContext& c, const PartyView& v, uint32_t now);  // whichever screen it is
void drawPartyTable(const AppContext& c, const PartyView& v, uint32_t now);
void drawSupper(const AppContext& c, const PartyView& v, uint32_t now);     // party_supper_view.cpp
void drawPartyCard(const AppContext& c, const PartyView& v, uint32_t now);  // party_supper_view.cpp
void drawRoundCard(const AppContext& c, const PartyView& v, uint32_t now);  // party_round_view.cpp

}  // namespace app
