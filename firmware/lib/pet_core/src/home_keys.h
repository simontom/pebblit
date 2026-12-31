// What a button does on Home. Pure C++17: no Arduino.
#pragma once
#include <cstdint>

#include "pet_interfaces.h"

namespace pet {

// Look .. Menu: the pet is here. Nuzzle, Tea, Brush: the three gentle actions of a pet that is Dormant or exploring.
// ScreenOff: always.
enum class HomeKey : uint8_t { None, ScreenOff, Look, HoldStart, HoldEnd, Bubble, Menu, Nuzzle, Tea, Brush };

constexpr HomeKey homeKey(Button button, Press press, bool dormant) {
  if (button == Button::Right && (press == Press::Repeat || press == Press::Long)) return HomeKey::ScreenOff;
  if (press == Press::Short) {
    if (button == Button::Left) return dormant ? HomeKey::Nuzzle : HomeKey::Look;
    if (button == Button::Mid) return dormant ? HomeKey::Tea : HomeKey::Bubble;
    return dormant ? HomeKey::Brush : HomeKey::Menu;
  }
  if (dormant || button != Button::Left) return HomeKey::None;
  if (press == Press::NuzzleStart) return HomeKey::HoldStart;
  return press == Press::NuzzleEnd ? HomeKey::HoldEnd : HomeKey::None;
}

}  // namespace pet
