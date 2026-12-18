#include "wifi_list.h"

#include <cstring>

namespace pet {

namespace {

size_t boundedLen(const char* s, size_t max) {
  size_t n = 0;
  while (s && n <= max && s[n]) ++n;
  return n;
}

void copyTo(char* dst, size_t cap, const char* src) {
  size_t n = boundedLen(src, cap - 1);
  std::memcpy(dst, src, n);
  std::memset(dst + n, 0, cap - n);
}

}  // namespace

bool wifiSsidOk(const char* ssid) {
  size_t n = boundedLen(ssid, 32);
  return n >= 1 && n <= 32;
}

bool wifiPassOk(const char* pass) {
  size_t n = boundedLen(pass, 64);
  if (n == 64) {
    for (size_t i = 0; i < 64; ++i) {
      char ch = pass[i];
      bool hex = (ch >= '0' && ch <= '9') || (ch >= 'a' && ch <= 'f') || (ch >= 'A' && ch <= 'F');
      if (!hex) return false;
    }
    return true;
  }
  return n == 0 || (n >= 8 && n <= 63);
}

int WifiList::find(const char* ssid) const {
  if (!ssid) return -1;
  for (uint8_t i = 0; i < count; ++i) {
    if (std::strncmp(items[i].ssid, ssid, sizeof(items[i].ssid)) == 0) return i;
  }
  return -1;
}

bool WifiList::upsert(const char* ssid, const char* pass) {
  if (!wifiSsidOk(ssid) || !wifiPassOk(pass)) return false;
  int at = find(ssid);
  if (at < 0 && count >= kMaxWifi) return false;  // full: the user forgets one first
  WifiCred entry;
  copyTo(entry.ssid, sizeof(entry.ssid), ssid);
  copyTo(entry.pass, sizeof(entry.pass), pass ? pass : "");
  int last = at >= 0 ? at : count;
  for (int i = last; i > 0; --i) items[i] = items[i - 1];
  items[0] = entry;
  if (at < 0) ++count;
  return true;
}

bool WifiList::remove(uint8_t idx) {
  if (idx >= count) return false;
  for (uint8_t i = idx; i + 1 < count; ++i) items[i] = items[i + 1];
  --count;
  items[count] = WifiCred();
  return true;
}

void WifiList::consider(const ScanEntry& e, int& best, int32_t& bestRssi) const {
  int idx = find(e.ssid);
  if (idx < 0) return;
  bool stronger = e.rssi > bestRssi;
  bool tieNewer = e.rssi == bestRssi && idx < best;
  if (best < 0 || stronger || tieNewer) {
    best = idx;
    bestRssi = e.rssi;
  }
}

int WifiList::pickBest(const ScanEntry* scan, size_t n) const {
  int best = -1;
  int32_t bestRssi = -128;
  for (size_t k = 0; scan && k < n; ++k) consider(scan[k], best, bestRssi);
  return best;
}

size_t encodeWifiList(const WifiList& list, uint8_t* buf, size_t cap) {
  if (!buf || cap < kWifiBlobBytes || list.count > kMaxWifi) return 0;
  buf[0] = 1;
  buf[1] = list.count;
  size_t at = 2;
  for (const WifiCred& c : list.items) {
    std::memcpy(buf + at, c.ssid, sizeof(c.ssid));
    std::memcpy(buf + at + sizeof(c.ssid), c.pass, sizeof(c.pass));
    at += sizeof(c.ssid) + sizeof(c.pass);
  }
  return at;
}

bool decodeWifiList(const uint8_t* buf, size_t len, WifiList& out) {
  if (!buf || len != kWifiBlobBytes || buf[0] != 1 || buf[1] > kMaxWifi) return false;
  WifiList tmp;
  size_t at = 2;
  for (WifiCred& c : tmp.items) {
    std::memcpy(c.ssid, buf + at, sizeof(c.ssid));
    std::memcpy(c.pass, buf + at + sizeof(c.ssid), sizeof(c.pass));
    at += sizeof(c.ssid) + sizeof(c.pass);
    c.ssid[sizeof(c.ssid) - 1] = '\0';
    c.pass[sizeof(c.pass) - 1] = '\0';
  }
  tmp.count = buf[1];
  for (uint8_t i = 0; i < tmp.count; ++i) {
    if (!wifiSsidOk(tmp.items[i].ssid) || !wifiPassOk(tmp.items[i].pass)) return false;
  }
  out = tmp;
  return true;
}

void ScanList::add(const char* ssid, int32_t rssi, bool open) {
  if (!wifiSsidOk(ssid)) return;
  int8_t r = int8_t(rssi < -127 ? -127 : rssi > 0 ? 0 : rssi);
  uint8_t at = count;
  for (uint8_t i = 0; i < count; ++i) {
    if (std::strcmp(items[i].ssid, ssid) == 0) {
      if (items[i].rssi >= r) return;  // already listed at least as strong
      at = i;
      break;
    }
  }
  if (at == count) {  // a new name
    if (count == kCap) {
      if (items[kCap - 1].rssi >= r) return;
      at = kCap - 1;  // replaces the weakest
    } else {
      ++count;
    }
  }
  while (at > 0 && items[at - 1].rssi < r) {  // keep strongest first (stable for equal signals)
    items[at] = items[at - 1];
    --at;
  }
  ScanNet& n = items[at];
  n = ScanNet();
  std::memcpy(n.ssid, ssid, std::strlen(ssid));
  n.rssi = r;
  n.open = open;
}

const char* signalWord(int8_t rssi) { return rssi >= -60 ? "strong" : rssi >= -72 ? "good" : "weak"; }

bool resyncDue(uint32_t nowMs, uint32_t lastOkMs, uint32_t lastTryMs) {
  if (lastTryMs == 0) return true;  // never tried since boot
  if (nowMs - lastTryMs < kResyncRetryMs) return false;
  return lastOkMs == 0 || nowMs - lastOkMs >= kResyncOkMs;
}

}  // namespace pet
