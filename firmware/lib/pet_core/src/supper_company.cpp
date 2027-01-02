#include "supper_company.h"

#include <algorithm>
#include <cstring>

#include "party_text.h"

namespace pet {

void Company::add(const SeatRecord& seat, uint32_t ms) {
  if (ms == 0) return;
  Companion* const last = list_ + kPartyMax;
  Companion* who = std::find_if(list_, last, [&seat](const Companion& c) {
    return c.sharedMs != 0 && std::memcmp(c.mac, seat.mac, sizeof(c.mac)) == 0;
  });
  if (who == last) {  // a free place, or that of the one who was here the shortest
    who = std::min_element(list_, last, [](const Companion& a, const Companion& b) { return a.sharedMs < b.sharedMs; });
    *who = {};
    std::memcpy(who->mac, seat.mac, sizeof(who->mac));
  }
  friendName(seat.card, who->name);
  who->sharedMs += ms;
}

}  // namespace pet
