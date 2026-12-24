// Bench for the party radio on a bare board. Commands over serial, 115200 baud:
//   open / close   radio on and off
//   cycle [n]      n times on and off (default 20): times and the heap that does not come back
//   ping [s] [how] counts what the other boards send, and sends 20 frames a second itself (default 20 s).
//                  how: random (default) | fixed (every 50 ms: boards may stay in step) | listen
//   stats          radio counters and heap
//   restart        as if the power had failed
//   friend ...     a scripted friend that comes to the leaf: see friend_bench.h
#include <Arduino.h>

#include <cstdlib>
#include <cstring>

#include "friend_bench.h"
#include "net.h"
#include "party_wire.h"
#include "time_math.h"

namespace {

constexpr uint8_t kPingType = 0xEE;  // no frame of a party: Pebblits nearby drop it
constexpr size_t kPingLen = 176;     // as long as a table for four
constexpr uint32_t kPingEveryMs = 50, kPingSpreadMs = 30;
constexpr uint32_t kClosingMs = 1000;  // at the end a board only repeats how many frames it has sent

enum class Pace : uint8_t { Random, Fixed, Listen };

struct Ping {
  uint32_t run;     // random, new for each `ping`
  uint32_t number;  // from 1 on, 0 in a closing frame
  uint32_t total;   // only in a closing frame
};

struct Heard {  // the newest run of one other board
  uint8_t mac[6];
  uint32_t run, first, last, total, count;
  int32_t rssiSum;
};

bool openRadio() {
  if (net::pollParty(millis()) == net::PartyLink::Ready) return true;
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

void sendPing(const Ping& ping) {
  uint8_t frame[kPingLen] = {};
  std::memcpy(frame, pet::kWireMagic, sizeof(pet::kWireMagic));
  frame[3] = pet::kWireVersion;
  frame[4] = kPingType;
  std::memcpy(frame + 5, &ping, sizeof(ping));
  net::partySend(frame, sizeof(frame));
}

void count(Heard (&boards)[4], const net::PartyFrame& frame) {
  if (frame.len != kPingLen || frame.data[4] != kPingType) return;
  Ping ping;
  std::memcpy(&ping, frame.data + 5, sizeof(ping));
  for (Heard& b : boards) {
    if (b.run && std::memcmp(b.mac, frame.mac, 6) != 0) continue;
    if (b.run != ping.run) {
      b = {};
      std::memcpy(b.mac, frame.mac, 6);
      b.run = ping.run;
    }
    if (ping.total) {
      b.total = ping.total;
      return;
    }
    if (!b.count) b.first = ping.number;
    b.last = ping.number;
    ++b.count;
    b.rssiSum += frame.rssi;
    return;
  }
}

void printHeard(const Heard& b) {
  const uint32_t sent = b.total ? b.total : b.last;
  Serial.printf("ping: from ..%02X:%02X %lu of %lu frames, %s%.1f %% lost, heard %lu to %lu, %ld dBm\n", b.mac[4], b.mac[5],
                (unsigned long)b.count, (unsigned long)sent, b.total ? "" : "at least ",
                100.0 * (sent - b.count) / sent, (unsigned long)b.first, (unsigned long)b.last,
                b.count ? long(b.rssiSum / int32_t(b.count)) : 0L);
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
  const uint32_t start = millis(), sendMs = seconds * 1000;
  uint32_t next = start;
  Ping mine = {esp_random() | 1u, 0, 0};
  while (pet::elapsed(millis(), start) < sendMs + kClosingMs) {
    if (pace != Pace::Listen && pet::timeReached(millis(), next)) {
      next += pause(pace);
      const bool closing = pet::elapsed(millis(), start) >= sendMs;
      if (closing) sendPing({mine.run, 0, mine.number});
      else ++mine.number, sendPing(mine);
    }
    net::PartyFrame frame;
    while (net::partyReceive(frame)) count(boards, frame);
    delay(1);
  }
  if (!boards[0].run) Serial.println("ping: nobody heard");
  for (const Heard& b : boards)
    if (b.run) printHeard(b);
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
  if (!cmd || bench::friendCommand(cmd, arg, how)) return;
  if (!std::strcmp(cmd, "restart")) ESP.restart();
  if (bench::friendRuns()) {
    Serial.println("a friend runs here: friend off");
    return;
  }
  if (!std::strcmp(cmd, "open")) Serial.println(openRadio() ? "open: ready" : "open: failed");
  else if (!std::strcmp(cmd, "close")) net::stopParty(), Serial.println("close: ok");
  else if (!std::strcmp(cmd, "cycle")) cycle(arg ? std::atoi(arg) : 20);
  else if (!std::strcmp(cmd, "ping")) ping(arg ? uint32_t(std::atoi(arg)) : 20, paceOf(how));
  else if (!std::strcmp(cmd, "stats")) printStats();
  else Serial.println("open | close | cycle [n] | ping [s] [random|fixed|listen] | stats | restart | friend <0-2> [leaf]");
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
  if (bench::friendRuns()) bench::friendStep(millis());
  delay(2);
}
