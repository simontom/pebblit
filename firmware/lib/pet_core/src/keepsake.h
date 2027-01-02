// A keepsake from a new friend (Feature 7): the first supper with a board that my pet has not met brings one of the
// souvenirs that it can find. Pure C++17.
#pragma once
#include "known_friends.h"
#include "pet.h"
#include "supper_company.h"

namespace pet {

// With that friend, of the 20 s that make a supper count. Less than all of them: its word that it eats needs a moment
// to come, and is lost now and then.
constexpr uint32_t kNewFriendMs = 15000;

class IKnownStore {
 public:
  virtual ~IKnownStore() = default;
  virtual bool storeKnown(const KnownFriends& known) = 0;  // false: they are not stored
};

struct Keepsake {
  char from[kCardNameLen + 1] = "";  // the new friend. "": nobody here was new
  bool found = false;                // then save the pet at once: it has one more souvenir
};

// Call it once for each Supper::takeSettlement(), also when that supper is not paid. One new friend per supper: the
// others stay new, and the next supper is theirs. The friend is stored before the pet gets the souvenir, so a power
// cut costs a keepsake at worst and never gives two. When the friend cannot be stored it stays new.
// A virtual friend (`party sim`) is named, but never stored, and brings nothing.
Keepsake meetFriend(Pet& pet, KnownFriends& known, const Company& company, IKnownStore& store);

}  // namespace pet
