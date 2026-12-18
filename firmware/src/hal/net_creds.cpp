// Saved WiFi networks in NVS: one versioned blob "wifiL" (atomic write). Migrates the single
// pre-Feature-5 pair (wifiS / wifiP) once, and wipes the copy the WiFi driver kept in its own NVS.
#include <Preferences.h>
#include <WiFi.h>

#include <cstring>

#include "net_internal.h"

namespace net {
namespace {

pet::WifiList g_list;

bool saveList() {
  uint8_t buf[pet::kWifiBlobBytes];
  size_t n = pet::encodeWifiList(g_list, buf, sizeof(buf));
  Preferences p;
  if (!n || !p.begin("pebblit", false)) return false;
  bool ok = p.putBytes("wifiL", buf, n) == n;
  p.end();
  std::memset(buf, 0, sizeof(buf));
  return ok;
}

// Idempotent: the old keys go only after the blob is written and the driver's persistent copy
// (nvs.net80211, written by older firmware) is erased; otherwise it simply runs again next boot.
void migrateOldPair(Preferences& p) {
  char ss[33] = "", pw[65] = "";
  p.getString("wifiS", ss, sizeof(ss));
  p.getString("wifiP", pw, sizeof(pw));
  bool kept = !ss[0] || g_list.find(ss) >= 0 || g_list.upsert(ss, pw);
  std::memset(pw, 0, sizeof(pw));
  if (!kept || !saveList()) return;
  WiFi.mode(WIFI_STA);
  bool erased = WiFi.eraseAP();
  WiFi.mode(WIFI_OFF);
  if (!erased) return;
  p.remove("wifiS");
  p.remove("wifiP");
}

}  // namespace

namespace detail {
pet::WifiList& creds() { return g_list; }
}  // namespace detail

void loadCreds() {
  Preferences p;
  if (!p.begin("pebblit", false)) return;
  uint8_t buf[pet::kWifiBlobBytes];
  size_t n = p.getBytesLength("wifiL");
  if (n == sizeof(buf) && p.getBytes("wifiL", buf, n) == n) pet::decodeWifiList(buf, n, g_list);
  std::memset(buf, 0, sizeof(buf));
  if (p.isKey("wifiS")) migrateOldPair(p);
  p.end();
}

bool haveCreds() { return g_list.count > 0; }
uint8_t credCount() { return g_list.count; }
const char* credSsid(uint8_t i) { return i < g_list.count ? g_list.items[i].ssid : ""; }

bool addCred(const char* ssid, const char* pass) {
  pet::WifiList before = g_list;
  bool ok = g_list.upsert(ssid, pass) && saveList();
  if (!ok) g_list = before;
  std::memset(static_cast<void*>(&before), 0, sizeof(before));  // no stray password copy on the stack
  return ok;
}

bool forgetCred(const char* ssid) {
  int i = g_list.find(ssid);
  if (i < 0) return false;
  pet::WifiList before = g_list;
  g_list.remove(uint8_t(i));
  bool ok = saveList();
  if (!ok) g_list = before;
  std::memset(static_cast<void*>(&before), 0, sizeof(before));
  return ok;
}

void forgetAllCreds() {
  g_list.clear();
  saveList();
}

}  // namespace net
