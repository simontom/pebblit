// WiFi (PLAN.md 4.7/M7, Features 4-5): saved networks, background time sync, and the on-demand phone
// portal link. The radio is on only during a sync or while the portal is open, otherwise fully off.
// - Sync: a background task scans, joins the strongest saved network, queries NTP, radio off. The UI
//   rebases the pet's clock with the result (the jump is never simulated).
// - Portal: "home" mode joins the strongest saved network (async scan + join driven by pollPortal),
//   serves on its IP + mDNS pebblit.local; otherwise (or on failure) "direct" mode: WPA2 access point
//   Pebblit-portal with a random 8-digit PIN and captive DNS. Routes come from the UI (installer).
// Every transition out of Idle is a CAS from Idle, so a sync and the portal never overlap.
#pragma once
#include <cstdint>

#include "wifi_list.h"

class NetworkClient;

namespace net {

enum class State : uint8_t { Idle, Syncing, Done, Failed, PortalJoin, PortalSta, PortalAp };
enum class Link : uint8_t { None, Joining, Home, Direct };

void begin();                        // persistent(false), load + migrate saved networks

// --- saved networks (up to 5, most recent first; passwords never leave the device)
bool haveCreds();
uint8_t credCount();
const char* credSsid(uint8_t i);
bool addCred(const char* ssid, const char* pass);  // false: invalid or list full
bool forgetCred(const char* ssid);
void forgetAllCreds();

// --- time sync
void startSync();                    // background task: scan, connect, NTP, radio off
State state();
uint32_t syncedEpochNow();           // after Done: NTP "now" (corrected for the time since the reply)
void ack();                          // UI consumed Done/Failed -> Idle
uint32_t lastSyncMs();               // millis() of the last success (0 = never)
uint32_t lastTryMs();                // millis() of the last attempt (0 = never)
bool busy();                         // a portal is up (sync refused)

// --- portal link
// The UI speaks HTTP: `begin` runs once the link is up (radio on), `serve` gets each accepted TCP client
// on port 80 (one at a time, on the loop thread) and must close it.
struct PortalHooks {
  void (*begin)(bool home) = nullptr;
  void (*serve)(NetworkClient& client) = nullptr;
};
bool startPortal(bool preferHome, const PortalHooks& hooks, uint32_t now);
void pollPortal(uint32_t now);       // drives the join, then DNS + accepted clients; call every loop
void stopPortal();                   // no-op unless a portal state; radio fully off
Link link();
bool takeFellBack();                 // true once after a home join fell back to direct mode
const char* apName();                // direct mode SSID
const char* apPass();                // direct mode PIN
uint8_t directClients();             // phones joined to the direct-mode access point
const char* homeSsid();              // home mode: the joined network
const char* localIp();               // address the page is served on ("" while joining)
const pet::ScanList& nearby();       // networks seen by the last scan, strongest first (add-network list)
bool scanning();                     // a fresh scan is running (the list updates when it ends)
bool rescan();                       // home mode: scan again once this reply is sent; false if not possible now
const char* macAddr();               // WiFi STA MAC address ("XX:XX:XX:XX:XX:XX")

}  // namespace net
