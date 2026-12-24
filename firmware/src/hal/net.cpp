// Time sync over a saved network (background task) + the net state shared by all WiFi features.
#include "net.h"

#include <WiFi.h>
#include <WiFiUdp.h>
#include <esp_mac.h>

#include <cstdio>
#include <cstring>

#include "net_internal.h"

namespace net {

namespace detail {

std::atomic<State> g_state{State::Idle};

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
  while (millis() - t0 < 1500) {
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

// Strongest visible saved network; none visible -> the most recent one (it may be hidden).
int chooseNetwork() {
  int n = WiFi.scanNetworks(false);
  int best = -1;
  int32_t bestRssi = -128;
  for (int i = 0; i < n; ++i) {  // every result: a saved network may be far down a crowded list
    String name = WiFi.SSID(i);
    g_syncList.consider(pet::ScanEntry{name.c_str(), WiFi.RSSI(i)}, best, bestRssi);
  }
  WiFi.scanDelete();
  return best >= 0 ? best : 0;
}

uint32_t connectAndQuery() {
  const pet::WifiCred& c = g_syncList.items[chooseNetwork()];
  WiFi.begin(c.ssid, c.pass);
  uint32_t t0 = millis();
  while (WiFi.status() != WL_CONNECTED && millis() - t0 < 12000) delay(100);
  if (WiFi.status() != WL_CONNECTED) return 0;
  const char* hosts[] = {"pool.ntp.org", "time.google.com", "time.cloudflare.com"};
  for (const char* h : hosts) {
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
  g_syncList.clear();  // no password copy lingers in RAM
  if (e) {
    g_epoch.store(e, std::memory_order_relaxed);
    g_lastOkMs.store(rx ? rx : 1u, std::memory_order_relaxed);
    g_state.store(State::Done, std::memory_order_release);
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

void startSync() {
  if (!haveCreds()) return;
  State expected = State::Idle;
  if (!g_state.compare_exchange_strong(expected, State::Syncing, std::memory_order_acq_rel)) return;
  uint32_t now = millis();
  g_lastTryMs = now ? now : 1u;
  g_syncList = detail::creds();
  if (xTaskCreatePinnedToCore(syncTask, "net", 8192, nullptr, 1, nullptr, 0) != pdPASS) {
    g_syncList.clear();
    g_state.store(State::Failed, std::memory_order_release);
  }
}

State state() { return g_state.load(std::memory_order_acquire); }
uint32_t syncedEpochNow() { return g_epoch.load(std::memory_order_relaxed) + (millis() - g_rxMs.load(std::memory_order_relaxed)) / 1000; }
void ack() {
  State cur = g_state.load(std::memory_order_acquire);
  if (cur == State::Done || cur == State::Failed) g_state.store(State::Idle, std::memory_order_release);
}
uint32_t lastSyncMs() { return g_lastOkMs.load(std::memory_order_acquire); }
uint32_t lastTryMs() { return g_lastTryMs; }
bool busy() { return detail::isPortalState(state()); }
const char* macAddr() { return g_mac; }

}  // namespace net
