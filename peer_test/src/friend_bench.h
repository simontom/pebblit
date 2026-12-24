// A scripted friend on a bare board (Feature 7): it finds a leaf or sets one, eats along, and goes on by itself. The
// session, the supper and the radio are the firmware's own. Every change it sees is one line on the serial port.
#pragma once
#include <cstdint>

namespace bench {

// friend <0-2> [leaf] | friend off | leave | back | mute <s> | sick | well | rules | old | table. false: not mine.
bool friendCommand(const char* cmd, const char* arg, const char* how);
bool friendRuns();
void friendStep(uint32_t now);  // each loop

}  // namespace bench
