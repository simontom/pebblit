// Who has eaten a supper together with my pet, and for how long (Feature 7). The leaf shows only who is there now, and
// when a supper is settled a friend may be gone already, or my own pet. Pure C++17.
#pragma once
#include <cstdint>

#include "party.h"

namespace pet {

struct Companion {
  uint8_t mac[6] = {};
  char name[kCardNameLen + 1] = "";  // as it is read on the screen
  uint32_t sharedMs = 0;             // 0: nobody
};

class Company {
 public:
  void add(const SeatRecord& seat, uint32_t ms);  // that pet has eaten with mine for so much longer
  const Companion* begin() const { return list_; }
  const Companion* end() const { return list_ + kPartyMax; }  // those with sharedMs 0 are nobody

 private:
  // One more than there are friends at the leaf: somebody may go, and another one comes before Serve.
  Companion list_[kPartyMax] = {};
};

}  // namespace pet
