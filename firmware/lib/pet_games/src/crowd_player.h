// The hands of the virtual friends of `party sim` (Feature 7): each of them really plays its games. Pure C++17.
#pragma once
#include <cstdint>

#include "party_crowd.h"
#include "round_player.h"

namespace pet::games {

class CrowdPlayer {
 public:
  void step(uint32_t now, PartyCrowd& crowd);  // each loop, after PartyCrowd::step()

 private:
  RoundPlayer hands_[kCrowdMax];
};

}  // namespace pet::games
