// Phone-portal request checks (Features 5/5b). Pure C++17, no Arduino. Threat model: hostile web pages in
// the user's own browser (DNS rebinding, cross-site POSTs). Authentication itself is the sealed protocol
// in seal.h: the pairing key never crosses the network.
#pragma once
#include <cstddef>
#include <cstdint>

namespace pet {

// Host header (optional ":80", any case) is the board's IP, pebblit.local or the direct-mode address.
bool hostAllowed(const char* host, const char* ip);
// Origin header: absent/empty is allowed (same-origin navigations may omit it); else "http://<allowed host>".
bool originAllowed(const char* origin, const char* ip);

}  // namespace pet
