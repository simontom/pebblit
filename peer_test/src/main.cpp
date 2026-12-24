// Bench for the party radio on a bare board. Commands over serial, 115200 baud:
//   open / close   radio on and off
//   cycle [n]      n times on and off (default 20): times and the heap that does not come back
//   ping [s] [how] counts what the other boards send, and sends 20 frames a second itself (default 20 s).
//                  how: random (default) | fixed (every 50 ms: boards in step cannot hear each other) | listen
//   stats          radio counters and heap
#include <Arduino.h>

#include <cstdlib>
#include <cstring>

#include "net.h"
#include "party_wire.h"
#include "time_math.h"

namespace {

constexpr uint8_t kPingType = 0xEE;  // no frame of a party: Pebblits nearby drop it
constexpr size_t kPingLen = 176;     // as long as a table for four
constexpr uint32_t kPingEveryMs = 50, kPingSpreadMs = 30;

enum class Pace : uint8_t { Random, Fixed, Listen };

struct Heard {  // one other board
  uint8_t mac[6];
  uint32_t first, last, count;
  int32_t rssiSum;
};

bool openRadio() {
  const uint32_t t0 = millis();
  while (!net::startParty()) {
    if (pet::elapsed(millis(), t0) > 15000) return false;
    delay(5);
  }
  while (net::pollParty(millis()) == net::PartyLink::Starting) delay(1);
  return net::pollParty(millis()) == net::PartyLink::Ready;
}

void printStats() {
  const net::PartyStats s = net::partyStats();
  Serial.printf("sent %lu refused %lu received %lu dropped %lu foreign %lu | heap %lu largest %lu\n",
                (unsigned long)s.sent, (unsigned long)s.sendFailed, (unsigned long)s.received,
                (unsigned long)s.dropped, (unsigned long)s.foreign, (unsigned long)ESP.getFreeHeap(),
                (unsigned long)heap_caps_get_largest_free_block(MALLOC_CAP_8BIT));
}

void cycle(int times) {
  uint32_t openMax = 0, closeMax = 0, heapAfterFirst = 0;
  int failed = 0;
  for (int i = 0; i < times; ++i) {
    uint32_t t = millis();
    if (!openRadio()) ++failed;
    openMax = max(openMax, uint32_t(millis() - t));
    t = millis();
    net::stopParty();
    closeMax = max(closeMax, uint32_t(millis() - t));
    delay(50);
    if (i == 0) heapAfterFirst = ESP.getFreeHeap();
  }
  Serial.printf("cycle: %d times, %d failed, open max %lu ms, close max %lu ms, heap after first %lu, now %lu\n", times,
                failed, (unsigned long)openMax, (unsigned long)closeMax, (unsigned long)heapAfterFirst,
                (unsigned long)ESP.getFreeHeap());
}

void sendPing(uint32_t number) {
  uint8_t frame[kPingLen] = {};
  std::memcpy(frame, pet::kWireMagic, sizeof(pet::kWireMagic));
  frame[3] = pet::kWireVersion;
  frame[4] = kPingType;
  std::memcpy(frame + 5, &number, sizeof(number));
  net::partySend(frame, sizeof(frame));
}

void count(Heard (&boards)[4], const net::PartyFrame& frame) {
  if (frame.len != kPingLen || frame.data[4] != kPingType) return;
  uint32_t number;
  std::memcpy(&number, frame.data + 5, sizeof(number));
  for (Heard& b : boards) {
    if (b.count && std::memcmp(b.mac, frame.mac, 6) != 0) continue;
    if (!b.count) {
      std::memcpy(b.mac, frame.mac, 6);
      b.first = number;
    }
    b.last = number;
    ++b.count;
    b.rssiSum += frame.rssi;
    return;
  }
}

uint32_t pause(Pace pace) {
  if (pace == Pace::Fixed) return kPingEveryMs;
  return kPingEveryMs - kPingSpreadMs / 2 + esp_random() % (kPingSpreadMs + 1);
}

void ping(uint32_t seconds, Pace pace) {
  Heard boards[4] = {};
  if (!openRadio()) {
    Serial.println("ping: no radio");
    return;
  }
  const uint32_t start = millis();
  uint32_t next = start, number = 0;
  while (pet::elapsed(millis(), start) < seconds * 1000) {
    if (pace != Pace::Listen && pet::timeReached(millis(), next)) {
      next += pause(pace);
      sendPing(++number);
    }
    net::PartyFrame frame;
    while (net::partyReceive(frame)) count(boards, frame);
    delay(1);
  }
  for (const Heard& b : boards) {
    if (!b.count) continue;
    const uint32_t sent = b.last - b.first + 1;
    Serial.printf("ping: from ..%02X:%02X %lu of %lu frames, %.1f %% lost, %ld dBm\n", b.mac[4], b.mac[5],
                  (unsigned long)b.count, (unsigned long)sent, 100.0 * (sent - b.count) / sent,
                  long(b.rssiSum / int32_t(b.count)));
  }
  printStats();
  net::stopParty();
  Serial.println("ping: done");
}

Pace paceOf(const char* word) {
  if (word && !std::strcmp(word, "fixed")) return Pace::Fixed;
  return word && !std::strcmp(word, "listen") ? Pace::Listen : Pace::Random;
}

void run(char* line) {
  char* save = nullptr;
  const char* cmd = strtok_r(line, " ", &save);
  const char* arg = strtok_r(nullptr, " ", &save);
  const char* how = strtok_r(nullptr, " ", &save);
  if (!cmd) return;
  if (!std::strcmp(cmd, "open")) Serial.println(openRadio() ? "open: ready" : "open: failed");
  else if (!std::strcmp(cmd, "close")) net::stopParty(), Serial.println("close: ok");
  else if (!std::strcmp(cmd, "cycle")) cycle(arg ? std::atoi(arg) : 20);
  else if (!std::strcmp(cmd, "ping")) ping(arg ? uint32_t(std::atoi(arg)) : 20, paceOf(how));
  else if (!std::strcmp(cmd, "stats")) printStats();
  else Serial.println("open | close | cycle [n] | ping [s] [random|fixed|listen] | stats");
}

void readConsole() {
  static char line[80];
  static size_t n = 0;
  while (Serial.available()) {
    const char ch = char(Serial.read());
    if (ch == '\n' || ch == '\r') {
      line[n] = '\0';
      n = 0;
      run(line);
    } else if (n + 1 < sizeof(line)) {
      line[n++] = ch;
    }
  }
}

}  // namespace

void setup() {
  Serial.begin(115200);
  net::begin();
}

void loop() {
  readConsole();
  net::PartyFrame frame;
  while (net::partyReceive(frame)) {
  }
  delay(2);
}
