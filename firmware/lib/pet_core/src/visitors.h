// Riverbank visitors: a little sheep grazes on the right bank, a small river dinosaur wades on the left.
// Pure C++17: who is visiting follows from the local time alone, so the device needs no saved state.
#pragma once
#include <cstdint>

namespace pet {

enum class Visitor : uint8_t { None, Sheep, Dino };

struct Visit {
  Visitor who = Visitor::None;
  uint32_t slot = 0;  // the 30-minute slot of the visit (greet once per slot)
};

// Daytime only (local 08:00-19:59). Each 30-minute slot: a hash picks sheep (2/6), dino (1/6) or nobody;
// a visit lasts the slot's first kVisitMin minutes.
constexpr uint32_t kVisitSlotSec = 1800, kVisitMin = 12;
Visit visitAt(uint32_t epoch, int32_t tzOffsetSec);
const char* visitorName(Visitor v);

}  // namespace pet
