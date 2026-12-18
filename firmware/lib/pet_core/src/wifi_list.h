// Saved WiFi networks (Feature 5): up to kMaxWifi credentials, most recent first. Pure C++17.
// Persistence lives in src/hal/net_creds.cpp; passwords never leave the device.
#pragma once
#include <cstddef>
#include <cstdint>

namespace pet {

constexpr uint8_t kMaxWifi = 5;

struct WifiCred {
  char ssid[33] = {};
  char pass[65] = {};
};

struct ScanEntry {
  const char* ssid = nullptr;
  int32_t rssi = -127;
};

// SSID 1-32 bytes; password empty (open network), 8-63 chars (WPA2 passphrase) or 64 hex digits (PSK).
bool wifiSsidOk(const char* ssid);
bool wifiPassOk(const char* pass);

struct WifiList {
  WifiCred items[kMaxWifi];
  uint8_t count = 0;

  int find(const char* ssid) const;
  // Existing SSID: new password, moved to the front. New: inserted at the front. Invalid or full: false.
  bool upsert(const char* ssid, const char* pass);
  bool remove(uint8_t idx);
  void clear() { *this = WifiList(); }
  // Saved network with the strongest signal in `scan` (ties: the more recent one), or -1.
  int pickBest(const ScanEntry* scan, size_t n) const;
  // Streaming form of pickBest for long scans: feed entries one by one (best starts at -1).
  void consider(const ScanEntry& e, int& best, int32_t& bestRssi) const;
};

// NVS record: [version 1][count][kMaxWifi x (ssid[33] + pass[65])]. Written as one blob (atomic).
constexpr size_t kWifiBlobBytes = 2 + size_t(kMaxWifi) * (33 + 65);
size_t encodeWifiList(const WifiList& list, uint8_t* buf, size_t cap);
bool decodeWifiList(const uint8_t* buf, size_t len, WifiList& out);

// Background time sync: daily after a success; after a failure (or never synced) at most hourly.
constexpr uint32_t kResyncOkMs = 24ul * 3600ul * 1000ul, kResyncRetryMs = 3600ul * 1000ul;
bool resyncDue(uint32_t nowMs, uint32_t lastOkMs, uint32_t lastTryMs);

}  // namespace pet
