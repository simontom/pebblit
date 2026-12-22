// Pebblit UI: scenes, input routing, screen power, LED and mood dot (PLAN.md 3, M1c/M1b/M2).
#pragma once
#include <cstdint>

#include "pet.h"

namespace app {

enum class Btn : uint8_t { L = 0, M = 1, R = 2 };
enum class Kind : uint8_t { Down, Short, Long, Repeat, HoldStart, HoldEnd };
struct Ev {
  Btn b;
  Kind k;
};

void begin(pet::Pet& p, bool havePet);
void update(uint32_t nowMs);   // input, sim, render (~8 fps; 25 fps in the game)
pet::Pet& thePet();
void markDirty(bool urgent = false);
bool forceSave();  // writes now, even while a failed write waits for its retry; false = not stored
void showClockSet();
void consoleLine(const char* line);  // serial developer console

}  // namespace app
