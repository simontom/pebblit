#include "friend_bench.h"

#include <Arduino.h>

#include <cstdlib>
#include <cstring>

#include "net.h"
#include "party_friend.h"
#include "party_text.h"

namespace bench {
namespace {

struct RadioAir final : pet::IPartyAir {
  void send(const uint8_t* data, size_t len) override { net::partySend(data, len); }
};

struct Seen {  // a line is printed when one of these changes
  pet::PartyState state;
  pet::PartyPhase phase;
  pet::Course course;
  uint32_t table;
  uint8_t epoch, supper, mySeat, hostSeat, servedMask, dish, thanks;
  pet::SeatState seats[pet::kPartyMax];
};

RadioAir air;
pet::PartyFriend player(air);  // `friend` is a word of C++
bool runs = false;
Seen seen = {};
uint32_t steppedAt = 0, longestStep = 0;

template <size_t N>
const char* word(const char* const (&words)[N], int i) {
  return size_t(i) < N ? words[i] : "?";
}

Seen look(const pet::Party& party) {
  const pet::TableFrame& t = party.table();
  Seen now = {};  // every byte is set: two of them are compared as memory
  now.state = party.state();
  now.mySeat = party.mySeat();
  if (now.mySeat == pet::kNoSeat) return now;
  now.phase = t.phase;
  now.course = t.course;
  now.table = t.head.table;
  now.epoch = t.epoch;
  now.supper = t.supper;
  now.hostSeat = t.hostSeat;
  for (uint8_t i = 0; i < pet::kPartyMax; ++i) {
    const pet::SeatRecord* const seat = party.seat(i);
    if (seat != nullptr) now.seats[i] = seat->state;
    if (seat == nullptr || i != now.mySeat) continue;
    now.servedMask = seat->live.servedMask;
    now.dish = uint8_t(seat->live.brought());
    now.thanks = uint8_t(seat->live.thanks());
  }
  return now;
}

void printSeats(const pet::Party& party) {
  static const char* const kSeat[] = {"empty", "here", "away", "held"};
  for (uint8_t i = 0; i < pet::kPartyMax; ++i) {
    const pet::SeatRecord* const seat = party.seat(i);
    if (seat == nullptr) continue;
    char name[pet::kCardNameLen + 1];
    pet::friendName(seat->card, name);
    Serial.printf(" %s%s=%s", name, i == party.table().hostSeat ? "*" : "", word(kSeat, int(seat->state)));
  }
}

void print(uint32_t now, const Seen& s) {
  static const char* const kState[] = {"off", "looking", "joining", "seated", "rejoining", "hosting", "parting"};
  static const char* const kPhase[] = {"gather", "supper", "offer", "countdown", "playing", "results"};
  static const char* const kCourse[] = {"hello", "bring", "look", "serve", "thanks", "finale", "card"};
  Serial.printf("friend: %lu %s", (unsigned long)now, word(kState, int(s.state)));
  if (s.mySeat != pet::kNoSeat) {
    const bool dines = s.phase == pet::PartyPhase::Supper;
    Serial.printf(" table %08lX epoch %u %s %u", (unsigned long)s.table, s.epoch,
                  dines ? word(kCourse, int(s.course)) : word(kPhase, int(s.phase)), s.supper);
    printSeats(player.party());
    Serial.printf(" | brought %u served %X thanks %u", s.dish, s.servedMask, s.thanks);
  }
  Serial.println();
}

bool openRadio() {
  const uint32_t t0 = millis();
  while (!net::startParty()) {
    if (pet::elapsed(millis(), t0) > 15000) return false;
    delay(5);
  }
  while (net::pollParty(millis()) == net::PartyLink::Starting) delay(1);
  return net::pollParty(millis()) == net::PartyLink::Ready;
}

void start(uint8_t who, bool setsLeaf) {
  if (runs) stop();
  runs = openRadio();
  if (!runs) {
    Serial.println("friend: no radio");
    return;
  }
  pet::PartyIdentity me = {};
  net::partyMac(me.mac);
  me.nonce = esp_random() | 1u;
  me.seed = esp_random();
  player.setsLeaf(setsLeaf);
  player.open(millis(), me, pet::friendCard(who));
  seen = {};
  steppedAt = millis();
  longestStep = 0;
  Serial.printf("friend: ready, board ..%02X:%02X\n", me.mac[4], me.mac[5]);
}

void stop() {
  const uint32_t t0 = millis();
  player.leave(t0);
  while (pet::elapsed(millis(), t0) < 2 * pet::kPartMs) friendStep(millis()), delay(1);  // its goodbye
  net::stopParty();
  runs = false;
  Serial.println("friend: off");
}

void printTable() {
  const net::PartyStats s = net::partyStats();
  print(millis(), look(player.party()));
  Serial.printf("table: %u confirmed, %u leaves near, longest step gap %lu ms, sent %lu refused %lu received %lu "
                "dropped %lu foreign %lu, heap %lu\n",
                player.party().confirmedFriends(millis()), unsigned(player.party().leaves().size()),
                (unsigned long)longestStep, (unsigned long)s.sent, (unsigned long)s.sendFailed,
                (unsigned long)s.received, (unsigned long)s.dropped, (unsigned long)s.foreign,
                (unsigned long)ESP.getFreeHeap());
  longestStep = 0;
}

// Something about the friend that runs.
bool change(const char* cmd, const char* arg, uint32_t now) {
  if (!std::strcmp(cmd, "leave")) player.leave(now);
  else if (!std::strcmp(cmd, "back")) player.back(now);
  else if (!std::strcmp(cmd, "mute")) player.mute(now, 1000 * uint32_t(arg ? std::atoi(arg) : 10));
  else if (!std::strcmp(cmd, "sick")) player.setSick(true);
  else if (!std::strcmp(cmd, "well")) player.setSick(false);
  else if (!std::strcmp(cmd, "rules")) player.setOtherRules(true);
  else if (!std::strcmp(cmd, "old")) player.setOldVersion(true);
  else return false;
  Serial.printf("friend: %lu > %s %s\n", (unsigned long)now, cmd, arg ? arg : "");
  return true;
}

}  // namespace

bool friendRuns() { return runs; }

bool friendCommand(const char* cmd, const char* arg, const char* how) {
  if (!std::strcmp(cmd, "friend")) {
    if (arg && !std::strcmp(arg, "off")) {
      if (runs) stop();
    } else {
      start(uint8_t(arg ? std::atoi(arg) : 0), how && !std::strcmp(how, "leaf"));
    }
    return true;
  }
  if (!runs) return false;
  if (std::strcmp(cmd, "table") != 0) return change(cmd, arg, millis());
  printTable();
  return true;
}

void friendStep(uint32_t now) {
  longestStep = max(longestStep, pet::elapsed(now, steppedAt));
  steppedAt = now;
  net::pollParty(now);
  net::PartyFrame f = {};
  while (net::partyReceive(f)) player.onFrame(now, f.rxMs, f.mac, f.rssi, f.data, f.len);
  player.step(now);
  const Seen s = look(player.party());
  if (std::memcmp(&s, &seen, sizeof(s)) == 0) return;
  seen = s;
  print(now, s);
}

}  // namespace bench
