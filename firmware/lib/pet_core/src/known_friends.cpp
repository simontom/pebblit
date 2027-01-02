#include "known_friends.h"

#include <algorithm>
#include <cstring>

namespace pet {

namespace {

constexpr uint8_t kVersion = 1;

}  // namespace

bool KnownFriends::knows(const uint8_t mac[6]) const {
  return std::any_of(mac_, mac_ + count_, [mac](const uint8_t(&m)[6]) { return std::memcmp(m, mac, sizeof(m)) == 0; });
}

bool KnownFriends::add(const uint8_t mac[6]) {
  if (full() || knows(mac)) return false;
  std::memcpy(mac_[count_++], mac, sizeof(mac_[0]));
  return true;
}

size_t encodeKnown(const KnownFriends& known, uint8_t* out, size_t cap) {
  if (!out || cap < kKnownBytes) return 0;
  out[0] = kVersion;
  out[1] = known.count_;
  std::memcpy(out + 2, known.mac_, sizeof(known.mac_));
  return kKnownBytes;
}

bool decodeKnown(const uint8_t* data, size_t len, KnownFriends& out) {
  out = {};
  if (!data || len < kKnownBytes || data[0] != kVersion || data[1] > kKnownMax) return false;
  out.count_ = data[1];
  std::memcpy(out.mac_, data + 2, sizeof(out.mac_));
  return true;
}

}  // namespace pet
