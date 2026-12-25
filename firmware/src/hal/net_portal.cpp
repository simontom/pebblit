// Phone-portal link (Feature 5): home mode (join a saved network, mDNS pebblit.local) with a fallback to
// direct mode (WPA2 access point + captive DNS). Driven from the loop thread by pollPortal(); nothing
// here blocks. HTTP itself is the UI's (PortalHooks): this file only accepts TCP clients on port 80.
#include <DNSServer.h>
#include <ESPmDNS.h>
#include <WiFi.h>

#include <cstdio>
#include <cstring>

#include "net_internal.h"
#include "time_math.h"

namespace net {
namespace {

using detail::g_state;

enum class Phase : uint8_t { Off, Scanning, Joining, Up };

constexpr const char* kApSsid = "Pebblit-portal";
constexpr uint32_t kScanMs = 5000, kJoinMs = 12000;

Phase g_phase = Phase::Off;
uint32_t g_deadline = 0;
PortalHooks g_hooks;
NetworkServer* g_server = nullptr;
DNSServer* g_dns = nullptr;
bool g_mdns = false, g_fellBack = false, g_scanPending = false, g_rescanWanted = false;
char g_apPass[9] = "", g_homeSsid[33] = "", g_ip[16] = "";
pet::ScanList g_nearby;

uint32_t deadlineIn(uint32_t now, uint32_t ms) {
  uint32_t d = now + ms;
  return d ? d : 1u;
}

// Lists the nearby networks (for the add-network list; never our own access point), picks the strongest
// saved network among *all* results, and frees the driver's scan memory. Returns the saved index or -1.
int cacheScan(int n) {
  g_nearby.clear();
  int best = -1;
  int32_t bestRssi = -128;
  for (int i = 0; i < n; ++i) {
    String s = WiFi.SSID(i);
    if (!s.length()) continue;
    detail::creds().consider(pet::ScanEntry{s.c_str(), WiFi.RSSI(i)}, best, bestRssi);
    if (s != kApSsid) g_nearby.add(s.c_str(), WiFi.RSSI(i), WiFi.encryptionType(i) == WIFI_AUTH_OPEN);
  }
  WiFi.scanDelete();
  return best;
}

void startServer(bool home) {
  if (g_hooks.begin) g_hooks.begin(home);
  g_server = new NetworkServer(80);
  g_server->begin();
  g_server->setNoDelay(true);
}

bool startDirect() {
  WiFi.mode(WIFI_AP_STA);
  // after WiFi.mode(): esp_random() is only a true RNG while the radio is on
  std::snprintf(g_apPass, sizeof(g_apPass), "%08lu", (unsigned long)(esp_random() % 100000000ul));
  if (!WiFi.softAP(kApSsid, g_apPass)) return false;
  WiFi.scanNetworks(true);  // names for the add-network list
  g_scanPending = true;
  g_dns = new DNSServer();
  g_dns->start(53, "*", WiFi.softAPIP());  // captive: every name points at us
  std::snprintf(g_ip, sizeof(g_ip), "192.168.4.1");
  startServer(false);
  g_phase = Phase::Up;
  g_state.store(State::PortalAp, std::memory_order_release);
  return true;
}

void fallBackToDirect() {
  WiFi.disconnect(true, false);
  g_homeSsid[0] = '\0';
  g_fellBack = true;
  if (!startDirect()) stopPortal();
}

void stepScan(uint32_t now) {
  int n = WiFi.scanComplete();
  if (n == WIFI_SCAN_RUNNING && !pet::timeReached(now, g_deadline)) return;
  if (n == WIFI_SCAN_RUNNING) detail::radioOff();  // given up: cacheScan() frees what the core may still be writing
  int best = cacheScan(n > 0 ? n : 0);
  if (best < 0) return fallBackToDirect();  // no saved network here: don't wait for a join
  const pet::WifiCred& c = detail::creds().items[best];
  std::snprintf(g_homeSsid, sizeof(g_homeSsid), "%s", c.ssid);
  WiFi.begin(c.ssid, c.pass);
  g_phase = Phase::Joining;
  g_deadline = deadlineIn(now, kJoinMs);
}

void stepJoin(uint32_t now) {
  if (WiFi.status() != WL_CONNECTED) {
    if (pet::timeReached(now, g_deadline)) fallBackToDirect();
    return;
  }
  std::snprintf(g_ip, sizeof(g_ip), "%s", WiFi.localIP().toString().c_str());
  g_mdns = MDNS.begin("pebblit");
  if (g_mdns) MDNS.addService("http", "tcp", 80);
  startServer(true);
  g_phase = Phase::Up;
  g_state.store(State::PortalSta, std::memory_order_release);
}

void stepUp() {
  if (g_scanPending) {
    int n = WiFi.scanComplete();
    if (n >= 0) cacheScan(n);
    if (n >= 0 || n == WIFI_SCAN_FAILED) g_scanPending = false;  // a failed scan keeps the old list
  }
  if (g_dns) g_dns->processNextRequest();
  if (!g_server) return;
  NetworkClient client = g_server->accept();
  if (!client) return;
  if (g_hooks.serve) g_hooks.serve(client);
  client.stop();
  if (g_rescanWanted) {  // only after the reply is out: the scan takes the radio off-channel for ~2 s
    g_rescanWanted = false;
    g_scanPending = WiFi.scanNetworks(true) == WIFI_SCAN_RUNNING;
  }
}

}  // namespace

bool startPortal(bool preferHome, const PortalHooks& hooks, uint32_t now) {
  bool home = preferHome && haveCreds();
  State expected = State::Idle;
  if (!g_state.compare_exchange_strong(expected, home ? State::PortalJoin : State::PortalAp,
                                       std::memory_order_acq_rel)) {
    return false;
  }
  g_hooks = hooks;
  g_fellBack = false;
  g_nearby.clear();
  g_ip[0] = g_homeSsid[0] = '\0';
  if (!home) {
    if (startDirect()) return true;
    stopPortal();
    return false;
  }
  WiFi.mode(WIFI_STA);
  WiFi.scanNetworks(true);
  g_phase = Phase::Scanning;
  g_deadline = deadlineIn(now, kScanMs);
  return true;
}

void pollPortal(uint32_t now) {
  switch (g_phase) {
    case Phase::Scanning: stepScan(now); break;
    case Phase::Joining: stepJoin(now); break;
    case Phase::Up: stepUp(); break;
    default: break;
  }
}

void stopPortal() {
  if (!detail::isPortalState(g_state.load(std::memory_order_acquire))) return;  // never a sync's radio
  if (g_server) {
    g_server->stop();
    delete g_server;
    g_server = nullptr;
  }
  if (g_dns) {
    g_dns->stop();
    delete g_dns;
    g_dns = nullptr;
  }
  if (g_mdns) MDNS.end();
  g_mdns = false;
  g_scanPending = g_rescanWanted = false;
  WiFi.softAPdisconnect(true);
  detail::radioOff();
  WiFi.scanDelete();  // only now: the core may still be writing the results of a running scan. Clears its flag, too
  g_phase = Phase::Off;
  g_hooks = PortalHooks();
  g_ip[0] = '\0';
  g_state.store(State::Idle, std::memory_order_release);
}

Link link() {
  switch (g_phase) {
    case Phase::Scanning:
    case Phase::Joining: return Link::Joining;
    case Phase::Up: return g_state.load(std::memory_order_acquire) == State::PortalSta ? Link::Home : Link::Direct;
    default: return Link::None;
  }
}

bool takeFellBack() {
  bool f = g_fellBack;
  g_fellBack = false;
  return f;
}

const char* apName() { return kApSsid; }
const char* apPass() { return g_apPass; }
uint8_t directClients() { return link() == Link::Direct ? uint8_t(WiFi.softAPgetStationNum()) : 0; }
const char* homeSsid() { return g_homeSsid; }
const char* localIp() { return g_ip; }
const pet::ScanList& nearby() { return g_nearby; }
bool scanning() { return g_phase == Phase::Up && (g_scanPending || g_rescanWanted); }

bool rescan() {
  // Home mode only: a scan takes the radio off-channel for ~2 s, which a phone joined to our own access
  // point (direct mode) would notice; there the list from the opening scan stays. Starts once the
  // current client has its reply (stepUp).
  if (link() != Link::Home || g_scanPending || g_rescanWanted) return false;
  g_rescanWanted = true;
  return true;
}

}  // namespace net
