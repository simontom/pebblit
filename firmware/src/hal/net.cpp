// Time sync over a saved network (background task) + the net state shared by all WiFi features.
#include "net.h"

#include <WiFi.h>
#include <WiFiUdp.h>
#include <esp_mac.h>

#include <cstdio>
#include <cstring>

#include "net_internal.h"
#include "time_math.h"

namespace net {

namespace detail {

std::atomic<State> g_state{State::Idle};

namespace {
std::atomic<bool> g_syncCancel{false};  // loop thread -> sync task: a party wants the radio
// Loop thread only: a sync that gave way still has to run, but not while the party that asked for the radio waits.
constexpr uint32_t kReservedMs = 1000;
bool g_syncOwed = false, g_reserved = false;
uint32_t g_reservedAt = 0;

bool reservedForParty() {
  if (g_reserved && pet::elapsed(millis(), g_reservedAt) > kReservedMs) g_reserved = false;
  return g_reserved;
}
}  // namespace

void cancelSync() {
  g_syncOwed = g_reserved = true;
  g_reservedAt = millis();
  g_syncCancel.store(true, std::memory_order_release);
}

void radioOff() {
  WiFi.disconnect(true, false);
  WiFi.mode(WIFI_OFF);
}

bool isPortalState(State s) { return s == State::PortalJoin || s == State::PortalSta || s == State::PortalAp; }

}  // namespace detail

namespace {

using detail::g_state;

std::atomic<uint32_t> g_epoch{0}, g_rxMs{0}, g_lastOkMs{0};
uint32_t g_lastTryMs = 0;  // loop thread only
char g_mac[18] = "";
pet::WifiList g_syncList;  // the task's own copy, taken on the loop thread at start

bool cancelled() { return detail::g_syncCancel.load(std::memory_order_acquire); }

// One NTP query (RFC 5905 client mode). Returns the server transmit time as a UNIX epoch, or 0.
uint32_t ntpQuery(const char* host) {
  WiFiUDP udp;
  if (!udp.begin(12300)) return 0;
  uint8_t pkt[48] = {0};
  pkt[0] = 0x23;  // LI 0, version 4, mode 3 (client)
  IPAddress ip;
  if (WiFi.hostByName(host, ip) != 1) return 0;  // a failure is a non-zero error code, not false
  udp.beginPacket(ip, 123);
  udp.write(pkt, sizeof(pkt));
  udp.endPacket();
  uint32_t t0 = millis();
  while (millis() - t0 < 1500 && !cancelled()) {
    if (udp.parsePacket() >= 48) {
      udp.read(pkt, 48);
      udp.stop();
      uint32_t secs = (uint32_t(pkt[40]) << 24) | (uint32_t(pkt[41]) << 16) | (uint32_t(pkt[42]) << 8) | pkt[43];
      if (secs < 2208988800u) return 0;
      return secs - 2208988800u;  // NTP era 0 -> UNIX
    }
    delay(10);
  }
  udp.stop();
  return 0;
}

// A scan that can be given up half-way. Returns the number of networks found, or a negative number.
int scanAround() {
  WiFi.scanNetworks(true);
  while (WiFi.scanComplete() == WIFI_SCAN_RUNNING && !cancelled()) delay(50);
  return WiFi.scanComplete();
}

// Strongest visible saved network, or -1.
int chooseNetwork() {
  const int n = scanAround();
  int best = -1;
  int32_t bestRssi = -128;
  for (int i = 0; i < n; ++i) {  // every result: a saved network may be far down a crowded list
    String name = WiFi.SSID(i);
    g_syncList.consider(pet::ScanEntry{name.c_str(), WiFi.RSSI(i)}, best, bestRssi);
  }
  return best;
}

uint32_t connectAndQuery() {
  constexpr uint32_t kJoinMs = 12000;
  const int seen = chooseNetwork();
  if (cancelled()) return 0;
  const pet::WifiCred& c = g_syncList.items[seen >= 0 ? seen : 0];  // none visible: the most recent one may be hidden
  WiFi.begin(c.ssid, c.pass);
  uint32_t t0 = millis();
  while (WiFi.status() != WL_CONNECTED && millis() - t0 < kJoinMs && !cancelled()) delay(100);
  if (WiFi.status() != WL_CONNECTED) return 0;
  const char* hosts[] = {"pool.ntp.org", "time.google.com", "time.cloudflare.com"};
  for (const char* h : hosts) {
    if (cancelled()) return 0;
    uint32_t e = ntpQuery(h);
    if (e) return e;
  }
  return 0;
}

void syncTask(void*) {
  WiFi.mode(WIFI_STA);
  uint32_t e = connectAndQuery();
  const uint32_t rx = millis();
  g_rxMs.store(rx, std::memory_order_relaxed);
  detail::radioOff();
  WiFi.scanDelete();   // only now: the core may still be writing the results of a scan that was given up
  g_syncList.clear();  // no password copy lingers in RAM
  if (e) {
    g_epoch.store(e, std::memory_order_relaxed);
    g_lastOkMs.store(rx ? rx : 1u, std::memory_order_relaxed);
    g_state.store(State::Done, std::memory_order_release);
  } else if (cancelled()) {
    g_state.store(State::Idle, std::memory_order_release);  // gave way to a party: no failure to report
  } else {
    g_state.store(State::Failed, std::memory_order_release);
  }
  vTaskDelete(nullptr);
}

}  // namespace

void begin() {
  uint8_t m[6] = {};
  esp_read_mac(m, ESP_MAC_WIFI_STA);
  snprintf(g_mac, sizeof(g_mac), "%02X:%02X:%02X:%02X:%02X:%02X", m[0], m[1], m[2], m[3], m[4], m[5]);
  WiFi.persistent(false);  // never let the driver copy passwords into its own NVS
  loadCreds();
  WiFi.mode(WIFI_OFF);
}

bool startSync() {
  if (!haveCreds() || detail::reservedForParty()) return false;
  State expected = State::Idle;
  if (!g_state.compare_exchange_strong(expected, State::Syncing, std::memory_order_acq_rel)) {
    return expected == State::Syncing && !cancelled();
  }
  detail::g_syncCancel.store(false, std::memory_order_relaxed);  // the new task has not started yet
  detail::g_syncOwed = false;
  uint32_t now = millis();
  g_lastTryMs = now ? now : 1u;
  g_syncList = detail::creds();
  if (xTaskCreatePinnedToCore(syncTask, "net", 8192, nullptr, 1, nullptr, 0) != pdPASS) {
    g_syncList.clear();
    g_state.store(State::Failed, std::memory_order_release);
  }
  return true;
}

bool syncOwed() { return detail::g_syncOwed; }
State state() { return g_state.load(std::memory_order_acquire); }
uint32_t syncedEpochNow() { return g_epoch.load(std::memory_order_relaxed) + (millis() - g_rxMs.load(std::memory_order_relaxed)) / 1000; }
void ack() {
  State cur = g_state.load(std::memory_order_acquire);
  if (cur == State::Done) detail::g_syncOwed = false;  // it was quicker than the party's request
  if (cur == State::Done || cur == State::Failed) g_state.store(State::Idle, std::memory_order_release);
}
uint32_t lastSyncMs() { return g_lastOkMs.load(std::memory_order_acquire); }
uint32_t lastTryMs() { return g_lastTryMs; }
bool busy() { return detail::isPortalState(state()); }
const char* macAddr() { return g_mac; }

}  // namespace net
