#include "net.h"

#include <DNSServer.h>
#include <Preferences.h>
#include <WebServer.h>
#include <WiFi.h>
#include <WiFiUdp.h>
#include <esp_mac.h>

#include <atomic>
#include <cstdio>

namespace net {
namespace {

char g_ssid[33] = "", g_pass[65] = "";
char g_syncSsid[33] = "", g_syncPass[65] = "";
std::atomic<State> g_state{State::Idle};
std::atomic<uint32_t> g_epoch{0}, g_rxMs{0}, g_lastOkMs{0};
char g_apPass[9] = "";
char g_apSsid[33] = "";
char g_mac[18] = "";
bool g_gotCreds = false;

WebServer* server = nullptr;
DNSServer* dns = nullptr;

// One NTP query (RFC 5905 client mode). Returns the server transmit time as a UNIX epoch, or 0.
uint32_t ntpQuery(const char* host) {
  WiFiUDP udp;
  if (!udp.begin(12300)) return 0;
  uint8_t pkt[48] = {0};
  pkt[0] = 0x23;  // LI 0, version 4, mode 3 (client)
  IPAddress ip;
  if (!WiFi.hostByName(host, ip)) return 0;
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

void radioOff() {
  WiFi.disconnect(true, false);
  WiFi.mode(WIFI_OFF);
}

void syncTask(void*) {
  WiFi.mode(WIFI_STA);
  WiFi.begin(g_syncSsid, g_syncPass);
  uint32_t t0 = millis();
  while (WiFi.status() != WL_CONNECTED && millis() - t0 < 12000) delay(100);
  uint32_t e = 0;
  if (WiFi.status() == WL_CONNECTED) {
    const char* hosts[] = {"pool.ntp.org", "time.google.com", "time.cloudflare.com"};
    for (const char* h : hosts) {
      e = ntpQuery(h);
      if (e) break;
    }
  }
  const uint32_t rx = millis();
  g_rxMs.store(rx, std::memory_order_relaxed);
  radioOff();
  if (e) {
    g_epoch.store(e, std::memory_order_relaxed);
    g_lastOkMs.store(rx ? rx : 1u, std::memory_order_relaxed);
    g_state.store(State::Done, std::memory_order_release);
  } else {
    g_state.store(State::Failed, std::memory_order_release);
  }
  vTaskDelete(nullptr);
}

const char kPage[] PROGMEM = R"HTML(<!doctype html><html><head><meta name=viewport content="width=device-width">
<title>Pebblit setup</title><style>*{box-sizing:border-box}body{font-family:sans-serif;background:#2c2650;color:#f4f0fa;max-width:420px;margin:auto;padding:16px}
input,select,button{width:100%;padding:10px;margin:6px 0;border-radius:8px;border:0;font-size:16px}
.chk{display:flex;align-items:center;gap:8px;margin:4px 0 10px;font-size:15px}.chk input{width:auto;margin:0}
button{background:#ffd678;color:#2c2650;font-weight:bold}</style></head><body>
<h2>Pebblit time sync</h2><p>Pebblit uses WiFi only to fetch the time. Your password stays on the device.<br>Device MAC: <code>%MAC%</code></p>
<form method=post action=/save><label>Network</label><select name=s>%OPTIONS%</select>
<label>or type it</label><input name=s2 placeholder="network name">
<label>Password</label><input id=pw name=p type=password autocomplete=off>
<label class=chk><input type=checkbox onchange="document.getElementById('pw').type=this.checked?'text':'password'"> Show password</label>
<button>Save</button></form></body></html>)HTML";

void handleRoot() {
  String opts;
  int n = WiFi.scanComplete();
  if (n == WIFI_SCAN_FAILED) {
    WiFi.scanNetworks(true);
    n = 0;
  }
  for (int i = 0; i < n && i < 20; ++i) {
    String s = WiFi.SSID(i);
    s.replace("&", "&amp;");
    s.replace("<", "&lt;");
    s.replace(">", "&gt;");
    s.replace("\"", "&quot;");
    opts += "<option>" + s + "</option>";
  }
  String page = FPSTR(kPage);
  page.replace("%OPTIONS%", opts);
  page.replace("%MAC%", g_mac);
  server->sendHeader("Cache-Control", "no-store");
  server->sendHeader("Connection", "close");
  server->send(200, "text/html", page);
}

void handleRedirect() {
  server->sendHeader("Location", "http://192.168.4.1/", true);
  server->sendHeader("Connection", "close");
  server->send(302, "text/plain", "");
}

void handleSave() {
  String s = server->arg("s2").length() ? server->arg("s2") : server->arg("s");
  String p = server->arg("p");
  if (!s.length() || s.length() > 32 || p.length() > 64) {
    server->sendHeader("Connection", "close");
    server->send(400, "text/plain", "Please choose a network.");
    return;
  }
  storeCreds(s.c_str(), p.c_str());
  g_gotCreds = true;
  server->sendHeader("Connection", "close");
  server->send(200, "text/html",
               "<meta name=viewport content='width=device-width'><body style='font-family:sans-serif'>"
               "<h2>Saved!</h2><p>Pebblit will now connect and fetch the time. You can close this page.</p>");
}

}  // namespace

void begin() {
  uint8_t m[6] = {};
  esp_read_mac(m, ESP_MAC_WIFI_STA);
  snprintf(g_mac, sizeof(g_mac), "%02X:%02X:%02X:%02X:%02X:%02X", m[0], m[1], m[2], m[3], m[4], m[5]);
  Preferences p;
  p.begin("pebblit", true);
  p.getString("wifiS", g_ssid, sizeof(g_ssid));
  p.getString("wifiP", g_pass, sizeof(g_pass));
  p.end();
  WiFi.mode(WIFI_OFF);
}

bool haveCreds() { return g_ssid[0] != 0; }
const char* ssid() { return g_ssid; }

void storeCreds(const char* s, const char* pw) {
  snprintf(g_ssid, sizeof(g_ssid), "%s", s);
  snprintf(g_pass, sizeof(g_pass), "%s", pw);
  Preferences p;
  p.begin("pebblit", false);
  p.putString("wifiS", g_ssid);
  p.putString("wifiP", g_pass);
  p.end();
}

void forget() { storeCreds("", ""); }

void startSync() {
  State cur = g_state.load(std::memory_order_acquire);
  if (!haveCreds() || cur == State::Syncing || cur == State::SetupAp || cur == State::PortalAp) return;
  std::snprintf(g_syncSsid, sizeof(g_syncSsid), "%s", g_ssid);
  std::snprintf(g_syncPass, sizeof(g_syncPass), "%s", g_pass);
  g_state.store(State::Syncing, std::memory_order_release);
  if (xTaskCreatePinnedToCore(syncTask, "net", 8192, nullptr, 1, nullptr, 0) != pdPASS) {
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

bool acquireAp(State mode, const char* apSsid, bool withStaScan) {
  if (mode != State::SetupAp && mode != State::PortalAp) return false;
  State expected = State::Idle;
  if (!g_state.compare_exchange_strong(expected, mode, std::memory_order_acq_rel)) return false;
  snprintf(g_apSsid, sizeof(g_apSsid), "%s", apSsid);
  WiFi.mode(withStaScan ? WIFI_AP_STA : WIFI_AP);
  // after WiFi.mode(): esp_random() is only a true RNG while the radio is on
  snprintf(g_apPass, sizeof(g_apPass), "%08lu", (unsigned long)(esp_random() % 100000000ul));
  if (!WiFi.softAP(g_apSsid, g_apPass)) {
    radioOff();
    g_state.store(State::Idle, std::memory_order_release);
    return false;
  }
  if (withStaScan) WiFi.scanNetworks(true);
  dns = new DNSServer();
  dns->start(53, "*", WiFi.softAPIP());  // captive portal: every name points at us
  server = new WebServer(80);
  return true;
}

void releaseAp() {
  State cur = g_state.load(std::memory_order_acquire);
  if (cur != State::SetupAp && cur != State::PortalAp) return;  // never touch a sync's radio
  if (server) {
    server->stop();
    delete server;
    server = nullptr;
  }
  if (dns) {
    dns->stop();
    delete dns;
    dns = nullptr;
  }
  WiFi.softAPdisconnect(true);
  radioOff();
  g_state.store(State::Idle, std::memory_order_release);
}

void pollAp() {
  if (dns) dns->processNextRequest();
  if (server) server->handleClient();
}

WebServer* apServer() { return server; }

bool startSetupAp() {
  if (!acquireAp(State::SetupAp, "Pebblit-setup", true)) return false;
  g_gotCreds = false;
  server->on("/", handleRoot);
  server->on("/save", HTTP_POST, handleSave);
  server->onNotFound(handleRedirect);
  server->begin();
  return true;
}

void loopSetupAp() { pollAp(); }

void stopSetupAp() { releaseAp(); }

const char* apName() { return g_apSsid; }
const char* apPass() { return g_apPass; }
const char* macAddr() { return g_mac; }
bool setupGotCreds() { return g_gotCreds; }

}  // namespace net
