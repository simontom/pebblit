#include "visitors.h"

namespace pet {
namespace {

uint32_t mix(uint32_t x) {  // small integer hash (lowbias32)
  x ^= x >> 16;
  x *= 0x7feb352dU;
  x ^= x >> 15;
  x *= 0x846ca68bU;
  x ^= x >> 16;
  return x;
}

}  // namespace

Visit visitAt(uint32_t epoch, int32_t tzOffsetSec) {
  int64_t local = int64_t(epoch) + tzOffsetSec;
  if (local < 0) return {};
  uint32_t secOfDay = uint32_t(local % 86400), hour = secOfDay / 3600;
  if (hour < 8 || hour >= 20) return {};
  uint32_t slot = uint32_t(local / kVisitSlotSec);
  if (uint32_t(local % kVisitSlotSec) >= kVisitMin * 60) return {};
  uint32_t r = mix(slot) % 6;
  Visitor who = r < 2 ? Visitor::Sheep : r == 2 ? Visitor::Dino : Visitor::None;
  return who == Visitor::None ? Visit{} : Visit{who, slot};
}

const char* visitorName(Visitor v) {
  switch (v) {
    case Visitor::Sheep: return "sheep";
    case Visitor::Dino: return "river dino";
    default: return "";
  }
}

}  // namespace pet
