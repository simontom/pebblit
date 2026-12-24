// Shared between net.cpp (sync), net_creds.cpp (saved networks), net_portal.cpp (portal link) and net_party.cpp.
#pragma once
#include <atomic>

#include "net.h"
#include "wifi_list.h"

namespace net {
namespace detail {

extern std::atomic<State> g_state;
pet::WifiList& creds();  // owned by the loop thread; the sync task works on its own copy
void radioOff();
bool isPortalState(State s);
// Loop thread, during Syncing: the task gives the radio back as soon as it can, and syncOwed() from then on. No sync
// starts within a second of the last call, or it would take the radio again before the party asks once more.
void cancelSync();

}  // namespace detail

void loadCreds();  // net_creds.cpp, from begin()

}  // namespace net
