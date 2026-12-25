#include "crowd_player.h"

namespace pet::games {

void CrowdPlayer::step(uint32_t now, PartyCrowd& crowd) {
  for (uint8_t i = 0; i < crowd.size(); ++i) {
    PartyFriend& f = *crowd.who(uint8_t(i + 1));
    hands_[i].step(now, f.round(), f.party().mySeat(), f.skill());
  }
}

}  // namespace pet::games
