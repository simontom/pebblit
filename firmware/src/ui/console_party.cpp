// Serial console, friend visits (Feature 7): `party ...`. What the words mean, and what needs nothing but the session
// and the virtual friends, is in party_command. Here is the rest. The keys themselves are `btn`.
#include <Arduino.h>

#include "hal/save.h"
#include "party_command.h"
#include "party_ui.h"
#include "ui_internal.h"

namespace app {
namespace {

using pet::PartyVerb;

// --- party stat
const char* stateName(pet::PartyState state) {
  static const char* const kNames[] = {"off", "looking", "joining", "seated", "rejoining", "hosting", "parting"};
  static_assert(sizeof(kNames) / sizeof(kNames[0]) == size_t(pet::PartyState::Parting) + 1, "one name per state");
  return kNames[int(state)];
}

const char* phaseName(const pet::TableFrame& table) {
  static const char* const kPhases[] = {"gather", "supper", "offer", "countdown", "playing", "results"};
  static const char* const kCourses[] = {"hello", "bring", "look", "serve", "thanks", "finale", "card"};
  return table.phase == pet::PartyPhase::Supper ? kCourses[int(table.course)] : kPhases[int(table.phase)];
}

void printMode(const PartyRadio& radio, bool pays) {
  static const char* const kPretends[] = {"", ", as if it were taken", ", as if it were broken"};
  const pet::PartyCrowd* crowd = radio.crowd();
  Serial.printf("  mode: %s", radio.usesRadio() ? "radio" : "no radio");
  if (crowd != nullptr) Serial.printf(", %d virtual friends with %d%% loss", crowd->size(), crowd->lossPercent());
  Serial.printf("%s, pay %s\n", kPretends[int(radio.pretended())], pays ? "on" : "off");
}

void printSeats(const pet::Party& party) {
  static const char* const kSeat[] = {"empty", "here", "away", "held"};
  static_assert(sizeof(kSeat) / sizeof(kSeat[0]) == size_t(pet::SeatState::Held) + 1, "one word per state of a seat");
  for (uint8_t i = 0; i < pet::kWireSeats; ++i) {
    const pet::SeatRecord* seat = party.seat(i);
    if (seat == nullptr) continue;
    char name[pet::kCardNameLen + 1];
    pet::friendName(seat->card, name);
    Serial.printf("  seat %d: %s %s ..%02X:%02X%s%s", i, name, kSeat[int(seat->state)], seat->mac[4], seat->mac[5],
                  i == party.mySeat() ? " (me)" : "", i == party.table().hostSeat ? " (host)" : "");
    if (party.rssi(i) != 0) Serial.printf(" %d dBm, loss %d%%", party.rssi(i), party.lossPercent(i));
    Serial.println();
  }
}

// The round on the table, with every player.
void printRound(const pet::Party& party, const pet::PartyRound& round, uint32_t now) {
  static const char* const kPlays[] = {"no answer", "watches", "ready", "plays", "done", "left"};
  static_assert(sizeof(kPlays) / sizeof(kPlays[0]) == size_t(pet::RoundState::Left) + 1, "one word per state");
  const pet::TableFrame& t = party.table();
  if (t.phase < pet::PartyPhase::Offer) return;
  Serial.printf("  round %d: %s, %d s left, %d of %d points\n", t.round, pet::gameName(t.game),
                round.secondsLeft(now), round.total(), round.goal());
  for (uint8_t i = 0; i < pet::kPartyMax; ++i) {
    const pet::RoundSeat seat = round.of(i);
    if (party.seat(i) == nullptr) continue;
    Serial.printf("    seat %d: %s, %s, %d%s\n", i, seat.plays ? "player" : "no player", kPlays[int(seat.state)],
                  seat.score, seat.best ? ", its best" : "");
  }
}

void printCounters(const PartyRadio& radio) {
  const net::PartyStats air = net::partyStats();
  Serial.printf("  sent %lu refused %lu received %lu dropped %lu foreign %lu | heap %lu largest %lu\n",
                (unsigned long)air.sent, (unsigned long)air.sendFailed, (unsigned long)air.received,
                (unsigned long)air.dropped, (unsigned long)air.foreign, (unsigned long)ESP.getFreeHeap(),
                (unsigned long)heap_caps_get_largest_free_block(MALLOC_CAP_8BIT));
  if (radio.crowd() == nullptr) return;
  const PartyRadio::Counters friends = radio.counters();
  Serial.printf("  virtual friends: sent %lu received %lu dropped %lu\n", (unsigned long)friends.sent,
                (unsigned long)friends.heard, (unsigned long)radio.crowd()->dropped());
}

void printParty(const AppContext& c) {
  const pet::FriendVisit& visit = friendVisit();
  const PartyRadio& radio = partyRadio();
  const pet::Party& party = visit.party();
  Serial.printf("party: %s, radio %s, %s, %d here, epoch %d, %s, %d leaves near\n", visit.isOpen() ? "open" : "closed",
                radio.on() ? "on" : "off", stateName(party.state()), party.hereCount(), party.table().epoch,
                phaseName(party.table()), party.leaves().size());
  printMode(radio, visit.pays());
  printSeats(party);
  printRound(party, visit.round(), millis());
  printCounters(radio);
  pet::Pals stored;
  save::loadPals(stored);
  pet::KnownFriends known;
  save::loadKnown(known);
  Serial.printf("  supper today: %s, the next day of the pet in %d min, %d of %d friends known\n",
                pet::fedToday(*c.pet, stored) ? "had it" : "not yet", c.pet->minutesToNextDay(), known.count(),
                pet::kKnownMax);
}

// --- what only the board can do
const char* open(AppContext& c, uint32_t now) {
  if (partyOpen()) return "party: Friends is open already";
  if (c.anim == Anim::Farewell) return "busy: the pet is leaving, try again in a few seconds";
  c.lastInputMs = now;
  const pet::Reaction welcome = c.pet->canVisit();
  if (welcome == pet::Reaction::Asleep) return "party: it sleeps, wake it first (btn m at Home, twice)";
  if (welcome != pet::Reaction::Ok) return "refused";  // the hatching scene stays
  openFriends(c, now);
  return partyOpen() ? "ok" : "refused";
}

const char* invite(PartyRadio& radio, const pet::PartyCommand& command) {
  if (partyOpen() || radio.on()) return "party: go home first (party leave)";
  if (command.verb == PartyVerb::SimOff) radio.sendHome();
  else if (!radio.invite(uint8_t(command.value), command.lossPercent, command.air)) return "party: not enough memory";
  return "ok";
}

// nullptr: it has printed all there is to say.
const char* runOnBoard(AppContext& c, const pet::PartyCommand& command, uint32_t now) {
  pet::FriendVisit& visit = friendVisit();
  PartyRadio& radio = partyRadio();
  switch (command.verb) {
    case PartyVerb::Stat: printParty(c); return nullptr;
    case PartyVerb::Open: return open(c, now);
    case PartyVerb::Leave:
      if (partyOpen()) c.scene = Scene::Home;
      return "ok";
    case PartyVerb::Sim:
    case PartyVerb::SimOff: return invite(radio, command);
    case PartyVerb::RadioOk: radio.pretend(PartyRadio::Pretend::Nothing); return "ok";
    case PartyVerb::RadioBusy: radio.pretend(PartyRadio::Pretend::Taken); return "ok";
    case PartyVerb::RadioFail: radio.pretend(PartyRadio::Pretend::Broken); return "ok";
    case PartyVerb::StampClear: return visit.forgetSupper() ? "ok" : "party: the stamp could not be stored";
    case PartyVerb::FriendsClear: return visit.forgetFriends() ? "ok" : "party: that could not be stored";
    case PartyVerb::PayOn: visit.setPays(true); return "ok";
    case PartyVerb::PayOff: visit.setPays(false); return "ok";
    default: return pet::kPartyUsage;
  }
}

}  // namespace

void cmdParty(AppContext& c, const char* line) {
  const uint32_t now = millis();
  pet::FriendVisit& visit = friendVisit();
  const pet::PartyCommand command = pet::readPartyCommand(line);
  const char* answer = visit.run(now, command, partyRadio().crowd());
  if (pet::standsForKey(command.verb)) c.lastInputMs = now;
  if (answer == nullptr) answer = runOnBoard(c, command, now);
  if (answer != nullptr) Serial.println(answer);
}

}  // namespace app
