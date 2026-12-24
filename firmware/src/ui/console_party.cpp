// Serial console, friend visits (Feature 7): `party open|leave|stat`. The keys themselves are `btn`.
#include <Arduino.h>

#include <cstring>

#include "party_ui.h"
#include "ui_internal.h"

namespace app {
namespace {

const char* stateName(pet::PartyState state) {
  static const char* const kNames[] = {"off", "looking", "joining", "seated", "rejoining", "hosting", "parting"};
  static_assert(sizeof(kNames) / sizeof(kNames[0]) == size_t(pet::PartyState::Parting) + 1, "one name per state");
  return kNames[int(state)];
}

void printSeats(const pet::Party& party) {
  static const char* const kSeat[] = {"empty", "here", "away", "held"};
  static_assert(sizeof(kSeat) / sizeof(kSeat[0]) == size_t(pet::SeatState::Held) + 1, "one word per state of a seat");
  for (uint8_t i = 0; i < pet::kWireSeats; ++i) {
    const pet::SeatRecord* seat = party.seat(i);
    if (seat == nullptr) continue;
    char name[pet::kCardNameLen + 1];
    pet::friendName(seat->card, name);
    Serial.printf("  seat %d: %s %s ..%02X:%02X%s%s\n", i, name, kSeat[int(seat->state)], seat->mac[4], seat->mac[5],
                  i == party.mySeat() ? " (me)" : "", i == party.table().hostSeat ? " (host)" : "");
  }
}

void printParty() {
  const PartyUi& ui = partyUi();
  const pet::Party& party = ui.party;
  const net::PartyStats radio = net::partyStats();
  Serial.printf("party: %s, radio %s, %s, %d here, epoch %d, %d leaves near\n", ui.open ? "open" : "closed",
                ui.radio ? "on" : "off", stateName(party.state()), party.hereCount(), party.table().epoch,
                party.leaves().size());
  printSeats(party);
  Serial.printf("  sent %lu refused %lu received %lu dropped %lu foreign %lu | heap %lu largest %lu\n",
                (unsigned long)radio.sent, (unsigned long)radio.sendFailed, (unsigned long)radio.received,
                (unsigned long)radio.dropped, (unsigned long)radio.foreign, (unsigned long)ESP.getFreeHeap(),
                (unsigned long)heap_caps_get_largest_free_block(MALLOC_CAP_8BIT));
}

}  // namespace

void cmdParty(AppContext& c, const char* arg, int n) {
  const uint32_t now = millis();
  if (n >= 2 && !std::strcmp(arg, "open")) {
    c.lastInputMs = now;
    const pet::Reaction welcome = c.pet->canVisit();
    const bool comes = welcome == pet::Reaction::Ok || welcome == pet::Reaction::Asleep;
    if (comes) openFriends(c, now);  // else the scene stays, say the hatching one
    Serial.println(comes ? "ok" : "refused");
  } else if (n >= 2 && !std::strcmp(arg, "leave")) {
    if (partyOpen()) c.scene = Scene::Home;
    Serial.println("ok");
  } else {
    printParty();
  }
}

}  // namespace app
