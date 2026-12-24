// The parts that the table (party_view.cpp) and the supper (party_supper_view.cpp) are drawn from.
#pragma once
#include "party_layout.h"
#include "party_view.h"

namespace app {

// Palette entries of a party. Banks 4-6 (64-111) hold the friends' own colours.
constexpr uint8_t kFriendBank = 4;
enum PartyColour : uint8_t {
  P_GLOW = 144,                                                // one per motif colour
  P_SEAT = 148,                                                // one per seat
  P_LEAF_DARK = 152, P_LEAF, P_LEAF_LIGHT, P_PLATE_RIM, P_PLATE  // 152-156
};
static_assert(gfx::bankBase(kFriendBank + pet::kPartyMax) <= P_GLOW && P_GLOW + 4 == P_SEAT &&
                  P_SEAT + pet::kPartyMax == P_LEAF_DARK && P_PLATE == 156,
              "no two things of a party share a palette entry");

// A pet at the table and where its things are, while it glides too.
struct SeatedPet {
  const PartyMember* who = nullptr;
  uint8_t bank = 2;
  pet::PetPlace place;
  pet::Point name, plate;
};

struct TableScene {
  int pets = 1;
  SeatedPet own;                      // own.who is nullptr when the view has no own pet
  SeatedPet friends[pet::kPartyMax];  // room for all, should there be none
  int friendCount = 0;
  pet::LeafShape leaf;
  bool leafInFront = false;  // two pets sit side by side behind it; otherwise the own pet is the nearest
};

TableScene arrangeTable(const PartyView& v, uint32_t now);
void setPartyColours(const TableScene& scene, uint8_t mistColour);
void drawPartyBack(const AppContext& c, const TableScene& scene);
void drawSeated(const SeatedPet& p, const PartyView& v, uint32_t now);
void drawPartyLeaf(const pet::LeafShape& leaf);
void drawNamePlate(const SeatedPet& p);
void drawPartyChrome(const AppContext& c, const PartyView& v);  // strip, box and keys
void partyName(const PartyMember& m, char out[pet::kCardNameLen + 1]);
art::Sprite inBank(const art::Sprite& sprite, uint8_t bank);

}  // namespace app
