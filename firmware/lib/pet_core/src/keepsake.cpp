#include "keepsake.h"

#include <algorithm>
#include <iterator>

#include "party_crowd.h"

namespace pet {
namespace {

// The first one that is new; virtual friends only when there is no real one.
const Companion* newFriend(const KnownFriends& known, const Company& company) {
  const Companion* pretended = nullptr;
  for (const Companion& c : company) {
    if (c.sharedMs < kNewFriendMs || known.knows(c.mac)) continue;
    if (!isVirtualFriend(c.mac)) return &c;
    if (pretended == nullptr) pretended = &c;
  }
  return pretended;
}

}  // namespace

Keepsake meetFriend(Pet& pet, KnownFriends& known, const Company& company, IKnownStore& store) {
  Keepsake keepsake;
  if (pet.s.dormant || pet.s.stage == Stage::Dewstone || known.full()) return keepsake;
  const Companion* const who = newFriend(known, company);
  if (who == nullptr) return keepsake;
  if (!isVirtualFriend(who->mac)) {
    KnownFriends more = known;
    if (!more.add(who->mac) || !store.storeKnown(more)) return keepsake;
    known = more;
    keepsake.found = pet.awardSouvenir() >= 0;  // it may have them all
  }
  std::copy(std::begin(who->name), std::end(who->name), keepsake.from);
  return keepsake;
}

}  // namespace pet
