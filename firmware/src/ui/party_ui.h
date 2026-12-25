// The visit to friends on this board (Feature 7), for its scene, its pictures and the console. What happens in it is
// decided in friend_visit.h; party_board.cpp gives it the radio, the pet, the save, the scenes and the games.
#pragma once
#include "friend_visit.h"
#include "party_radio.h"

namespace app {

PartyRadio& partyRadio();
pet::FriendVisit& friendVisit();

}  // namespace app
