#include "friend_bench.h"

#include <Arduino.h>

#include <algorithm>
#include <cstdlib>
#include <cstring>
#include <optional>

#include "net.h"
#include "party_friend.h"
#include "party_text.h"
#include "pet_games.h"
#include "round_player.h"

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
  uint8_t round, score;
  pet::Game game;
  pet::RoundState play;
  pet::SeatState seats[pet::kPartyMax];
};

RadioAir air;
std::optional<pet::PartyFriend> player;  // a new one each time; `friend` is a word of C++
pet::games::RoundPlayer hands;           // that play its games
uint8_t skill = 50;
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
  now.round = t.round;
  now.game = t.game;
  for (uint8_t i = 0; i < pet::kPartyMax; ++i) {
    const pet::SeatRecord* const seat = party.seat(i);
    if (seat != nullptr) now.seats[i] = seat->state;
    if (seat == nullptr || i != now.mySeat) continue;
    now.servedMask = seat->live.servedMask;
    now.dish = uint8_t(seat->live.brought());
    now.thanks = uint8_t(seat->live.thanks());
    now.play = seat->live.roundState();
    now.score = seat->live.score;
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

void printRound(const Seen& s) {
  static const char* const kPlay[] = {"-", "watch", "ready", "playing", "done", "left"};
  Serial.printf(" | %s %u: %s %u, together %u of %u", pet::gameName(s.game), s.round, word(kPlay, int(s.play)), s.score,
                player->round().total(), player->round().goal());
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
    printSeats(player->party());
    if (dines) Serial.printf(" | brought %u served %X thanks %u", s.dish, s.servedMask, s.thanks);
    else if (s.phase != pet::PartyPhase::Gather) printRound(s);
  }
  Serial.println();
}

void stop() {
  const uint32_t t0 = millis();
  player->leave(t0);
  while (pet::elapsed(millis(), t0) < 2 * pet::kPartMs) friendStep(millis()), delay(1);  // its goodbye
  net::stopParty();
  runs = false;
  Serial.println("friend: off");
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
  player.emplace(air);
  player->setsLeaf(setsLeaf);
  player->setGamesRev(pet::games::kGamesRev);
  player->open(millis(), me, pet::friendCard(who));
  seen = {};
  steppedAt = millis();
  longestStep = 0;
  Serial.printf("friend: ready, board ..%02X:%02X\n", me.mac[4], me.mac[5]);
}

void printTable() {
  const net::PartyStats s = net::partyStats();
  print(millis(), look(player->party()));
  Serial.printf("table: %u confirmed, %u leaves near, longest step gap %lu ms, sent %lu refused %lu received %lu "
                "dropped %lu foreign %lu, heap %lu\n",
                player->party().confirmedFriends(millis()), unsigned(player->party().leaves().size()),
                (unsigned long)longestStep, (unsigned long)s.sent, (unsigned long)s.sendFailed,
                (unsigned long)s.received, (unsigned long)s.dropped, (unsigned long)s.foreign,
                (unsigned long)ESP.getFreeHeap());
  longestStep = 0;
}

const char* offer(const char* key, uint32_t now) {
  pet::Game game;
  if (key == nullptr || !pet::gameByKey(key, game)) return "no such game";
  return player->round().propose(now, game) ? "asked" : "not now";
}

// Something about the friend that runs.
bool change(const char* cmd, const char* arg, uint32_t now) {
  if (!std::strcmp(cmd, "leave")) player->leave(now);
  else if (!std::strcmp(cmd, "back")) player->back(now);
  else if (!std::strcmp(cmd, "mute")) player->mute(now, 1000 * uint32_t(arg ? std::atoi(arg) : 10));
  else if (!std::strcmp(cmd, "sick")) player->setSick(true);
  else if (!std::strcmp(cmd, "well")) player->setSick(false);
  else if (!std::strcmp(cmd, "rules")) player->setOtherRules(true);
  else if (!std::strcmp(cmd, "old")) player->setOldVersion(true);
  else if (!std::strcmp(cmd, "play")) player->setPlaysAlong(true);
  else if (!std::strcmp(cmd, "watch")) player->setPlaysAlong(false);
  else if (!std::strcmp(cmd, "skill")) skill = uint8_t(std::clamp(arg ? std::atoi(arg) : 50, 0, 100));
  else if (!std::strcmp(cmd, "offer")) Serial.printf("friend: %s\n", offer(arg, now));
  else return false;
  Serial.printf("friend: %lu > %s %s\n", (unsigned long)now, cmd, arg ? arg : "");
  return true;
}

}  // namespace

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
  while (net::partyReceive(f)) player->onFrame(now, f.rxMs, f.mac, f.rssi, f.data, f.len);
  player->step(now);
  hands.step(now, player->round(), player->party().mySeat(), skill);
  const Seen s = look(player->party());
  if (std::memcmp(&s, &seen, sizeof(s)) == 0) return;
  seen = s;
  print(now, s);
}

}  // namespace bench
