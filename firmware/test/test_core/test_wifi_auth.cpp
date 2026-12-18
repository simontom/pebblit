// Feature 5: saved WiFi list, resync back-off and phone-portal Host / Origin checks.
#include <unity.h>

#include <cstdio>
#include <cstring>

#include "core_suites.h"
#include "portal_auth.h"
#include "wifi_list.h"

namespace {

void test_wifi_validation() {
  TEST_ASSERT_TRUE(pet::wifiSsidOk("Home"));
  TEST_ASSERT_FALSE(pet::wifiSsidOk(""));
  TEST_ASSERT_FALSE(pet::wifiSsidOk("123456789012345678901234567890123"));  // 33
  TEST_ASSERT_TRUE(pet::wifiPassOk(""));
  TEST_ASSERT_FALSE(pet::wifiPassOk("short"));
  TEST_ASSERT_TRUE(pet::wifiPassOk("12345678"));
  char psk[65];
  std::memset(psk, 'a', 64);
  psk[64] = '\0';
  TEST_ASSERT_TRUE(pet::wifiPassOk(psk));   // 64 hex = raw PSK
  psk[10] = 'z';
  TEST_ASSERT_FALSE(pet::wifiPassOk(psk));  // 64 non-hex
}

void test_wifi_upsert_order_update_full_remove() {
  pet::WifiList l;
  TEST_ASSERT_TRUE(l.upsert("A", "password1"));
  TEST_ASSERT_TRUE(l.upsert("B", "password2"));
  TEST_ASSERT_TRUE(l.upsert("C", ""));
  TEST_ASSERT_EQUAL_STRING("C", l.items[0].ssid);  // most recent first
  TEST_ASSERT_TRUE(l.upsert("A", "newpassword"));
  TEST_ASSERT_EQUAL_UINT8(3, l.count);
  TEST_ASSERT_EQUAL_STRING("A", l.items[0].ssid);
  TEST_ASSERT_EQUAL_STRING("newpassword", l.items[0].pass);
  TEST_ASSERT_EQUAL_STRING("C", l.items[1].ssid);
  TEST_ASSERT_TRUE(l.upsert("D", ""));
  TEST_ASSERT_TRUE(l.upsert("E", ""));
  TEST_ASSERT_FALSE(l.upsert("F", ""));  // full: never evicts silently
  TEST_ASSERT_TRUE(l.upsert("B", "password9"));  // update still works when full
  TEST_ASSERT_FALSE(l.upsert("G", "bad"));
  TEST_ASSERT_TRUE(l.remove(0));
  TEST_ASSERT_EQUAL_UINT8(4, l.count);
  TEST_ASSERT_EQUAL(-1, l.find("B"));
  TEST_ASSERT_FALSE(l.remove(4));
  TEST_ASSERT_EQUAL_STRING("", l.items[4].ssid);  // cleared slot
}

void test_wifi_pick_best_strongest_then_recent() {
  pet::WifiList l;
  l.upsert("Old", "");
  l.upsert("New", "");
  const pet::ScanEntry scan[] = {{"Cafe", -30}, {"Old", -60}, {"New", -70}};
  TEST_ASSERT_EQUAL(1, l.pickBest(scan, 3));  // "Old" (index 1) is stronger
  const pet::ScanEntry tie[] = {{"Old", -60}, {"New", -60}};
  TEST_ASSERT_EQUAL(0, l.pickBest(tie, 2));   // tie -> the more recent
  const pet::ScanEntry none[] = {{"Cafe", -30}};
  TEST_ASSERT_EQUAL(-1, l.pickBest(none, 1));
  TEST_ASSERT_EQUAL(-1, l.pickBest(nullptr, 0));
}

void test_wifi_blob_roundtrip_and_rejects() {
  pet::WifiList l;
  l.upsert("Home", "password1");
  l.upsert("Cottage", "");
  uint8_t buf[pet::kWifiBlobBytes];
  TEST_ASSERT_EQUAL_UINT32(uint32_t(pet::kWifiBlobBytes), uint32_t(pet::encodeWifiList(l, buf, sizeof(buf))));
  pet::WifiList back;
  TEST_ASSERT_TRUE(pet::decodeWifiList(buf, sizeof(buf), back));
  TEST_ASSERT_EQUAL_UINT8(2, back.count);
  TEST_ASSERT_EQUAL_STRING("Cottage", back.items[0].ssid);
  TEST_ASSERT_EQUAL_STRING("password1", back.items[1].pass);
  TEST_ASSERT_FALSE(pet::decodeWifiList(buf, sizeof(buf) - 1, back));
  buf[0] = 2;
  TEST_ASSERT_FALSE(pet::decodeWifiList(buf, sizeof(buf), back));
  buf[0] = 1;
  buf[1] = 6;
  TEST_ASSERT_FALSE(pet::decodeWifiList(buf, sizeof(buf), back));
  TEST_ASSERT_EQUAL_UINT32(0u, uint32_t(pet::encodeWifiList(l, buf, 10)));
}

void test_resync_backoff() {
  const uint32_t h = 3600ul * 1000ul;
  TEST_ASSERT_TRUE(pet::resyncDue(5, 0, 0));                  // never tried
  TEST_ASSERT_FALSE(pet::resyncDue(10 * h, 0, 10 * h - 60));  // failed a minute ago
  TEST_ASSERT_TRUE(pet::resyncDue(11 * h, 0, 10 * h - 60));   // never synced: hourly
  TEST_ASSERT_FALSE(pet::resyncDue(5 * h, 2 * h, 2 * h));     // synced 3 h ago
  TEST_ASSERT_TRUE(pet::resyncDue(27 * h, 2 * h, 2 * h));     // daily
  TEST_ASSERT_FALSE(pet::resyncDue(27 * h, 2 * h, 26 * h + 30));  // failed retry 1 h back-off
  TEST_ASSERT_TRUE(pet::resyncDue(h, 0, 0xFFFFFFFFu - h));  // millis wrap
}

void test_host_origin_helpers() {
  TEST_ASSERT_TRUE(pet::hostAllowed("192.168.1.23", "192.168.1.23"));
  TEST_ASSERT_TRUE(pet::hostAllowed("192.168.1.23:80", "192.168.1.23"));
  TEST_ASSERT_TRUE(pet::hostAllowed("Pebblit.Local", "192.168.1.23"));
  TEST_ASSERT_TRUE(pet::hostAllowed("192.168.4.1", ""));
  TEST_ASSERT_FALSE(pet::hostAllowed("evil.example", "192.168.1.23"));
  TEST_ASSERT_FALSE(pet::hostAllowed("192.168.1.23:8080", "192.168.1.23"));
  TEST_ASSERT_FALSE(pet::hostAllowed("192.168.1.2", "192.168.1.23"));
  TEST_ASSERT_FALSE(pet::hostAllowed("", ""));
  TEST_ASSERT_TRUE(pet::originAllowed(nullptr, "10.0.0.5"));
  TEST_ASSERT_TRUE(pet::originAllowed("http://10.0.0.5", "10.0.0.5"));
  TEST_ASSERT_FALSE(pet::originAllowed("http://evil.example", "10.0.0.5"));
  TEST_ASSERT_FALSE(pet::originAllowed("https://10.0.0.5", "10.0.0.5"));
  TEST_ASSERT_FALSE(pet::originAllowed("null", "10.0.0.5"));
}

}  // namespace

void run_wifi_auth_tests() {
  UnitySetTestFile(__FILE__);
  RUN_TEST(test_wifi_validation);
  RUN_TEST(test_wifi_upsert_order_update_full_remove);
  RUN_TEST(test_wifi_pick_best_strongest_then_recent);
  RUN_TEST(test_wifi_blob_roundtrip_and_rejects);
  RUN_TEST(test_resync_backoff);
  RUN_TEST(test_host_origin_helpers);
}
