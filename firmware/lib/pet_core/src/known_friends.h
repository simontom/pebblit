// The boards whose pets have brought mine a keepsake (Feature 7): each new friend counts once. It has its own NVS key:
// an older firmware writes the record of `pals` back without what it does not know. Pure C++17.
#pragma once
#include <cstddef>
#include <cstdint>

namespace pet {

// As many as there are souvenirs to find. Nobody gives way to a newcomer: a friend that was forgotten would be new
// again, and two boards that take turns would bring one keepsake after the other.
constexpr uint8_t kKnownMax = 8;

class KnownFriends {
 public:
  bool knows(const uint8_t mac[6]) const;
  bool full() const { return count_ == kKnownMax; }
  uint8_t count() const { return count_; }
  bool add(const uint8_t mac[6]);  // false: there is no room, or it is known already

 private:
  friend size_t encodeKnown(const KnownFriends& known, uint8_t* out, size_t cap);
  friend bool decodeKnown(const uint8_t* data, size_t len, KnownFriends& out);

  uint8_t count_ = 0;
  uint8_t mac_[kKnownMax][6] = {};
};

// NVS record: [version 1][count][8 x MAC], the free places are 0. Append only, as the record of `pals`.
constexpr size_t kKnownBytes = 2 + 6 * kKnownMax;
size_t encodeKnown(const KnownFriends& known, uint8_t* out, size_t cap);  // 0 when it does not fit
bool decodeKnown(const uint8_t* data, size_t len, KnownFriends& out);     // false: `out` knows nobody

}  // namespace pet
