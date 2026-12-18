// WiFi (PLAN.md 4.7/M7): time sync, plus a temporary access point for the setup page and the phone
// portal (Feature 4; its routes live in src/ui/portal.cpp). Time: credentials via the setup page,
// then an NTP query over UDP in a background task. The radio is switched fully off afterwards.
// The result is handed to the UI, which rebases the pet's clock (the jump is never simulated).
#pragma once
#include <cstdint>

class WebServer;

namespace net {

enum class State : uint8_t { Idle, Syncing, Done, Failed, SetupAp, PortalAp };

void begin();                        // load stored credentials
bool haveCreds();
const char* ssid();
void storeCreds(const char* ssid, const char* pass);
void forget();

void startSync();                    // background task: connect, NTP, radio off
State state();
// After Done: wall-clock epoch "now" according to NTP (corrected for the time since the reply).
uint32_t syncedEpochNow();
void ack();                          // UI consumed Done/Failed -> Idle
uint32_t lastSyncMs();               // millis() of the last success (0 = never)

// Shared access point (setup page, phone portal): WPA2 with a fresh random 8-digit PIN, captive DNS
// and an HTTP server on 192.168.4.1. Starts only from Idle (never over a sync or its pending result);
// the caller registers its routes on apServer() and calls begin(). releaseAp() is a no-op unless an
// AP is up; it frees the server/DNS and switches the radio fully off.
bool acquireAp(State mode, const char* ssid, bool withStaScan);
void releaseAp();
void pollAp();                       // call often while an AP is up
WebServer* apServer();
const char* apName();                // SSID of the AP that is up
const char* apPass();                // its PIN, shown on the screen

// Setup access point with a captive page (WiFi credentials for time sync).
bool startSetupAp();
void stopSetupAp();
void loopSetupAp();                  // call often while the setup screen is open
const char* macAddr();               // WiFi STA MAC address ("XX:XX:XX:XX:XX:XX")
bool setupGotCreds();                // the phone sent credentials (setup screen can close)

}  // namespace net
