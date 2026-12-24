// A scripted friend on a bare board (Feature 7): it finds a leaf or sets one, eats along, and goes on by itself. The
// session, the supper and the radio are the firmware's own. Every change it sees is one line on the serial port.
#pragma once
#include <cstdint>

namespace bench {

// friend <0-2> [leaf] | friend off | leave | back | mute <s> | sick | well | rules | old | table
// offer <game> (leaves, echo, lift, dance, drip, skip, lamb) | play | watch | skill <0-100>. false: not mine.
// What a command changes lasts until the next `friend`; the skill stays.
bool friendCommand(const char* cmd, const char* arg, const char* how);
bool friendRuns();
bool openRadio();  // true at once when it is open; false after 15 s without it
void friendStep(uint32_t now);  // each loop

}  // namespace bench
