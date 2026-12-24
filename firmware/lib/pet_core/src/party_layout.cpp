#include "party_layout.h"

namespace pet {
namespace {

constexpr int kSmallTable = 2;  // up to here both pets are drawn big and stand side by side
constexpr int kFarFriendY = 22;

constexpr int within(int value, int low, int high) { return value < low ? low : value > high ? high : value; }

int petsAt(int pets) { return within(pets, 1, kPartyMax); }

int middleX(const PetPlace& place) { return place.x + kPetW * place.scale / 2; }

}  // namespace

PetPlace ownPlace(int pets) {
  if (petsAt(pets) == 1) return {40, 44, 2, false};  // as on Home
  if (petsAt(pets) == kSmallTable) return {0, 40, 2, false};
  return {40, 56, 2, false};
}

PetPlace friendPlace(int pets, int k) {
  static constexpr int kThree[] = {20, 100}, kFour[] = {6, 60, 114};
  static_assert(kPartyMax == 4, "a bigger table needs its own row of friends");
  if (petsAt(pets) <= kSmallTable) return {80, 40, 2, true};
  const int x = petsAt(pets) == 3 ? kThree[within(k, 0, 1)] : kFour[within(k, 0, 2)];
  return {x, kFarFriendY, 1, x >= 60};
}

LeafShape leafShape(int pets) {
  if (petsAt(pets) <= kSmallTable) return {80, 96, 46, 10};
  return {80, 53, petsAt(pets) == 3 ? 58 : 68, 8};
}

Point nameSpot(int pets, int k) { return {middleX(friendPlace(pets, k)), petsAt(pets) <= kSmallTable ? 28 : 13}; }

Point dishSpot(int pets, int dish, int dishes) {
  const int n = petsAt(dishes);
  return {80 + 24 * within(dish, 0, n - 1) - 12 * (n - 1), petsAt(pets) <= kSmallTable ? 96 : 54};
}

Point ownPlate(int pets) {
  if (petsAt(pets) <= kSmallTable) return {60, 97};
  return {80, 103};
}

Point friendPlate(int pets, int k) {
  if (petsAt(pets) <= kSmallTable) return {100, 97};
  return {middleX(friendPlace(pets, k)), 55};
}

Point needSpot(int pets) {
  if (petsAt(pets) == 1) return {28, 62};
  if (petsAt(pets) == kSmallTable) return {14, 30};
  return {28, 78};
}

void Glide::to(uint32_t now, Point goal) {
  if (!placed_ || now - toldMs_ > kGlideForgetMs) {
    from_ = goal_ = goal;
    placed_ = true;
  } else if (goal.x != goal_.x || goal.y != goal_.y) {
    const Point left = offset(now);
    from_ = {goal_.x + left.x, goal_.y + left.y};
    goal_ = goal;
    startMs_ = now;
  } else if (now - startMs_ >= kGlideMs) {
    from_ = goal_;  // arrived, for good
  }
  toldMs_ = now;
}

Point Glide::offset(uint32_t now) const {
  const uint32_t gone = now - startMs_;
  if (gone >= kGlideMs) return {};
  const int left = int(kGlideMs - gone);
  return {(from_.x - goal_.x) * left / int(kGlideMs), (from_.y - goal_.y) * left / int(kGlideMs)};
}

LightSource lightSource(int light, int pets) {
  const int i = within(light, 0, kLights - 1), n = petsAt(pets);
  return {i % n, i / n % kMotifSteps};
}

Point lightSpot(int light, uint32_t sinceStartMs) {
  static constexpr int kArch[kLights] = {64, 52, 44, 44, 52, 64};
  const int i = within(light, 0, kLights - 1);
  return {45 + 14 * i, kArch[i] - int(sinceStartMs % kLightFlightMs / kLightStepMs)};
}

}  // namespace pet
