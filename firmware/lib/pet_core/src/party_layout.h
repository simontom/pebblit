// Where everything stands on the screen of a party (Feature 7). Pure C++17, in pixels of the 160x128 screen.
// Any number of pets and any index may be asked for: what a table does not have is taken as the nearest that it has.
#pragma once
#include <cstdint>

#include "party_wire.h"

namespace pet {

struct Point {
  int x = 0, y = 0;
};

constexpr int kPetW = 40, kPetH = 26;  // the canvas that all forms share (gen/art.h)

struct PetPlace {
  int x = 0, y = 0;  // top left corner of its canvas
  int scale = 1;
  bool mirrored = false;  // looks to the left, so that everybody faces the leaf
};

struct LeafShape {
  int x = 0, y = 0, rx = 0, ry = 0;
};

// `pets` counts the own pet too; friend `k` counts from the left.
PetPlace ownPlace(int pets);
PetPlace friendPlace(int pets, int k);
LeafShape leafShape(int pets);
Point nameSpot(int pets, int k);               // middle of the top edge of a friend's name plate
Point dishSpot(int pets, int dish, int dishes);  // where a dish on the leaf stands
Point ownPlate(int pets);
Point friendPlate(int pets, int k);

constexpr int kNeedRadius = 9;  // the bubble round the icon of what the own pet needs
Point needSpot(int pets);       // its middle

constexpr uint32_t kGlideMs = 400, kGlideForgetMs = 500;

// Something that glides when its place changes. It is told its place every frame. The first place, and the first
// after a while in which nobody drew it, is taken at once.
class Glide {
 public:
  void to(uint32_t now, Point goal);
  Point offset(uint32_t now) const;  // how far from its place it still is

 private:
  Point from_, goal_;  // it left `from_` at `startMs_`
  uint32_t startMs_ = 0, toldMs_ = 0;
  bool placed_ = false;
};

// The six lights of the finale: whose glow each one shows, and where it is.
constexpr int kLights = 6;
constexpr uint32_t kLightStepMs = 62;      // one pixel up, one frame
constexpr uint32_t kLightFlightMs = 4000;  // then the lights rise once more

struct LightSource {
  int member = 0, step = 0;  // of the table, of that member's motif
};
LightSource lightSource(int light, int pets);
Point lightSpot(int light, uint32_t sinceStartMs);  // its middle; above the stage once it is out of sight

}  // namespace pet
