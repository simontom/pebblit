// WiFi (PLAN.md 4.7/M7, Features 4-5, 7): saved networks, background time sync, the on-demand phone portal
// link and the radio of a party. It is on only during a sync, a portal or a party, otherwise fully off.
// - Sync: a background task scans, joins the strongest saved network, queries NTP, radio off. The UI
//   rebases the pet's clock with the result (the jump is never simulated).
// - Portal: "home" mode joins the strongest saved network (async scan + join driven by pollPortal),
//   serves on its IP + mDNS pebblit.local; otherwise (or on failure) "direct" mode: WPA2 access point
//   Pebblit-portal with a random 8-digit PIN and captive DNS. Routes come from the UI (installer).
// - Party: ESP-NOW broadcasts to the Pebblits nearby (friend visits), without any network.
// Every transition out of Idle is a CAS from Idle, so a sync, the portal and a party never overlap. A party asks
// a running sync to give way; the sync is then owed.
#pragma once
#include <cstddef>
#include <cstdint>

#include "wifi_list.h"

class NetworkClient;

namespace net {

enum class State : uint8_t { Idle, Syncing, Done, Failed, PortalJoin, PortalSta, PortalAp, Party };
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
// Background task: scan, connect, NTP, radio off. True: a sync is running now, its end shows in state().
// False: no network saved, or the radio is taken.
bool startSync();
bool syncOwed();                     // a sync gave way to a party and none has run since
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

// --- party link (loop thread only)
enum class PartyLink : uint8_t { Off, Starting, Ready, Failed };
struct PartyFrame {
  uint8_t mac[6];
  uint8_t len;
  int8_t rssi;
  uint32_t rxMs;  // millis() of the receive callback: may be a little later than the loop's `now`
  uint8_t data[250];
};
struct PartyStats {
  uint32_t sent, sendFailed;            // handed to the radio, refused by it
  uint32_t received, dropped, foreign;  // kept, lost because the loop was slow, not from a Pebblit
};
bool startParty();                    // false: the radio is taken (a sync is told to stop): ask again within a second
PartyLink pollParty(uint32_t now);    // finishes the start; call every loop
bool partySend(const uint8_t* data, size_t len);  // to everybody nearby; false: not sent
bool partyReceive(PartyFrame& out);   // false: nothing waiting
void stopParty();                     // radio fully off; harmless without a party
void partyMac(uint8_t out[6]);        // the address the others see on our frames
PartyStats partyStats();              // counted since the last start

}  // namespace net
