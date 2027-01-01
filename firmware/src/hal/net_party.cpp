// Friend visits (Feature 7): the radio of a party. ESP-NOW broadcasts on channel 1, never joined to a network.
// The loop thread opens, polls, sends and closes; the receive callback runs on the WiFi task (core 0) and only
// copies frames into a ring. What the frames mean is pet::Party's business.
#include <WiFi.h>
#include <esp_heap_caps.h>
#include <esp_mac.h>
#include <esp_now.h>
#include <esp_wifi.h>

#include <cstring>

#include "net_internal.h"
#include "party_wire.h"
#include "spsc_ring.h"
#include "time_math.h"

namespace net {
namespace {

using detail::g_state;

constexpr uint8_t kChannel = 1;
constexpr uint32_t kStartMs = 2000;
constexpr wifi_power_t kTxPower = WIFI_POWER_11dBm;  // friends sit close; the default is the maximum
constexpr uint8_t kEverybody[6] = {0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF};

// loop thread only
PartyLink g_link = PartyLink::Off;
uint32_t g_startMs = 0;
wifi_ps_type_t g_sleepBefore = WIFI_PS_MIN_MODEM;
bool g_espNow = false;
uint32_t g_sent = 0, g_sendFailed = 0;

// shared with the WiFi task
pet::SpscRing<PartyFrame, 16> g_ring;
std::atomic<bool> g_accept{false};
std::atomic<uint32_t> g_received{0}, g_dropped{0}, g_foreign{0};

bool isOurs(const uint8_t* data, int len) {
  return len >= int(sizeof(pet::kWireMagic)) && len <= int(sizeof(PartyFrame::data)) &&
         std::memcmp(data, pet::kWireMagic, sizeof(pet::kWireMagic)) == 0;
}

// WiFi task: no heap, no logging, nothing that waits.
void onReceive(const esp_now_recv_info_t* info, const uint8_t* data, int len) {
  if (!g_accept.load(std::memory_order_acquire)) return;
  if (!isOurs(data, len)) {
    g_foreign.fetch_add(1, std::memory_order_relaxed);
    return;
  }
  PartyFrame frame = {};
  std::memcpy(frame.mac, info->src_addr, sizeof(frame.mac));
  frame.len = uint8_t(len);
  frame.rssi = int8_t(info->rx_ctrl->rssi);
  frame.rxMs = millis();
  std::memcpy(frame.data, data, size_t(len));
  (g_ring.push(frame) ? g_received : g_dropped).fetch_add(1, std::memory_order_relaxed);
}

bool openEspNow() {
  if (esp_wifi_set_channel(kChannel, WIFI_SECOND_CHAN_NONE) != ESP_OK) return false;
  // Only a started station takes it, and it is gone when the radio goes off. A refusal leaves a louder radio: no failure.
  if (!WiFi.setTxPower(kTxPower)) Serial.println("party: tx power not set");
  g_espNow = esp_now_init() == ESP_OK;
  if (!g_espNow) return false;
  esp_now_peer_info_t everybody = {};  // channel 0 = the current one, not encrypted
  std::memcpy(everybody.peer_addr, kEverybody, sizeof(kEverybody));
  everybody.ifidx = WIFI_IF_STA;
  return esp_now_register_recv_cb(onReceive) == ESP_OK && esp_now_add_peer(&everybody) == ESP_OK;
}

void startListening() {
  g_sent = g_sendFailed = 0;
  g_received.store(0, std::memory_order_relaxed);
  g_dropped.store(0, std::memory_order_relaxed);
  g_foreign.store(0, std::memory_order_relaxed);
  g_ring.clear();  // a callback of the last party may have left one frame behind
  g_accept.store(true, std::memory_order_release);
}

// The way down is the same after a failed start and after a party. Idle comes last: from then on a sync or the
// portal may take the radio.
void closeRadio() {
  g_accept.store(false, std::memory_order_release);
  if (g_espNow) {
    esp_now_unregister_recv_cb();
    esp_now_deinit();
    g_espNow = false;
  }
  detail::radioOff();
  WiFi.setSleep(g_sleepBefore);
  g_state.store(State::Idle, std::memory_order_release);
}

void failStart(const char* step) {
  Serial.printf("party: radio failed (%s), heap free %lu, largest %lu\n", step, (unsigned long)ESP.getFreeHeap(),
                (unsigned long)heap_caps_get_largest_free_block(MALLOC_CAP_8BIT));
  closeRadio();
  g_link = PartyLink::Failed;
}

}  // namespace

bool startParty() {
  State expected = State::Idle;
  if (!g_state.compare_exchange_strong(expected, State::Party, std::memory_order_acq_rel)) {
    if (expected == State::Syncing) detail::cancelSync();
    return false;
  }
  g_link = PartyLink::Starting;
  g_startMs = millis();
  g_sleepBefore = WiFi.getSleep();
  WiFi.setSleep(WIFI_PS_NONE);  // a sleeping modem misses broadcasts; stored now, applied when the station starts
  // A start that failed for lack of memory leaves the driver half open, and only a start that works closes it again.
  if (!WiFi.mode(WIFI_STA) && !WiFi.mode(WIFI_STA)) failStart("wifi");
  return true;
}

PartyLink pollParty(uint32_t now) {
  if (g_link != PartyLink::Starting) return g_link;
  if (!WiFi.STA.started()) {
    if (pet::elapsed(now, g_startMs) > kStartMs) failStart("timeout");
    return g_link;
  }
  if (!openEspNow()) {
    failStart("esp-now");
    return g_link;
  }
  startListening();
  g_link = PartyLink::Ready;
  return g_link;
}

bool partySend(const uint8_t* data, size_t len) {
  if (g_link != PartyLink::Ready) return false;
  const bool ok = esp_now_send(kEverybody, data, len) == ESP_OK;
  ++(ok ? g_sent : g_sendFailed);
  return ok;
}

bool partyReceive(PartyFrame& out) { return g_link == PartyLink::Ready && g_ring.pop(out); }

void stopParty() {
  g_link = PartyLink::Off;
  if (g_state.load(std::memory_order_acquire) == State::Party) closeRadio();
}

void partyMac(uint8_t out[6]) { esp_read_mac(out, ESP_MAC_WIFI_STA); }

PartyStats partyStats() {
  return PartyStats{g_sent, g_sendFailed, g_received.load(std::memory_order_relaxed),
                    g_dropped.load(std::memory_order_relaxed), g_foreign.load(std::memory_order_relaxed)};
}

}  // namespace net
