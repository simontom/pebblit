// WiFi for time only (PLAN.md 4.7/M7): credentials via a setup page on a temporary access point,
// then an NTP query over UDP in a background task. The radio is switched fully off afterwards.
// The result is handed to the UI, which rebases the pet's clock (the jump is never simulated).
#pragma once
#include <cstdint>

namespace net {

enum class State : uint8_t { Idle, Syncing, Done, Failed, SetupAp };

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

// Setup access point with a captive page. apPass is shown on the screen.
void startSetupAp();
void stopSetupAp();
void loopSetupAp();                  // call often while the setup screen is open
const char* apName();
const char* apPass();
const char* macAddr();               // WiFi STA MAC address ("XX:XX:XX:XX:XX:XX")
bool setupGotCreds();                // the phone sent credentials (setup screen can close)

}  // namespace net
