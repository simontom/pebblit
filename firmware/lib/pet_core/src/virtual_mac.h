// The addresses of the virtual friends (Feature 7), which the console seats on this board alone. Pure C++17.
#pragma once
#include <cstdint>
#include <cstring>

namespace pet {

struct VirtualMac {
  uint8_t bytes[6];
};
constexpr VirtualMac virtualMac(uint8_t who) { return {{2, 'P', 'b', 'G', 0, who}}; }  // 2: no maker's address

inline bool isVirtualFriend(const uint8_t mac[6]) {
  const VirtualMac any = virtualMac(0);
  return std::memcmp(mac, any.bytes, sizeof(any.bytes) - 1) == 0;  // all but the last byte, its number
}

}  // namespace pet
