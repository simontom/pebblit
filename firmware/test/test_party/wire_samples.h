// Two good frames for the wire suites. Their bytes are written by hand from the tables in the spec.
#pragma once
#include <cstdio>
#include <cstring>

#include "party_wire.h"

namespace wire {

constexpr uint8_t kGoldenSeat[49] = {
    'P',  'b',  'G',  1,                             // magic, version
    2,    0,    0x34, 0x12,                          // SEAT, flags, seq
    0xD4, 0xC3, 0xB2, 0xA1, 0x04, 0x03, 0x02, 0x01,  // table, from
    0x0D, 0xF0, 0xFE, 0xCA, 2,    7,    0x21, 3,     // to, Sit, epoch, newest round, games revision
    'M',  'O',  'S',  'S',  0,    0,    0,    0,     // name
    4,    0x03, 0x20, 0x31, 0x42, 0x53, 0x50, 0x7F,  // Cobble, raindrop + sick, motif, games
    0xA5, 9,    0x0E, 0x31, 0x03, 0x21, 0x53, 12, 5,  // Live
};

// An unnamed guest on seat 0, seat 1 is held for FERN who left the round, host MOSS on seat 2, seat 3 is empty.
constexpr uint8_t kGoldenTable[176] = {
    'P',  'b',  'G',  1,                             // magic, version
    1,    0x02, 0xFF, 0xFF,                          // TABLE, slow dance, seq
    0xD4, 0xC3, 0xB2, 0xA1, 0x04, 0x03, 0x02, 0x01,  // table, from
    0xFE, 0x12, 4,    4,                             // epoch, host seat 2 + one guest heard, seats, Playing
    0x2C, 0x01, 0x21, 0x16,                          // 3.00 s left, round, Lamb proposed by seat 1
    0xEF, 0xBE, 0xAD, 0xDE,                          // game seed
    5,    9,    0x07, 3,                             // Finale, supper, players, games revision
    // seat 0
    1,    2,    0,    0,    0,    0,    0x22, 0x44, 0x33, 0x22, 0x11,  // Here, MAC, nonce
    0,    0,    0,    0,    0,    0,    0,    0,                       // no name
    1,    0x00, 0x20, 0x20, 0x20, 0x20, 0x20, 0x08,                    // Pebbling, cracker, motif, Dance only
    0,    0,    0,    0,    0,    0,    0,    0,    0,                 // Live
    // seat 1
    3,    2,    0,    0,    0,    0,    0x33, 0x88, 0x77, 0x66, 0x55,  // Held
    'F',  'E',  'R',  'N',  0,    0,    0,    0,
    10,   0x01, 0x20, 0x20, 0x20, 0x20, 0x20, 0x7F,                    // Puddingstone, raindrop
    0,    9,    0,    0,    0,    0x21, 0x05, 40,   0,                 // left the round with 40 points
    // seat 2
    1,    2,    0,    0,    0,    0,    0x11, 0x04, 0x03, 0x02, 0x01,
    'M',  'O',  'S',  'S',  0,    0,    0,    0,
    4,    0x03, 0x20, 0x31, 0x42, 0x53, 0x50, 0x7F,
    0xA5, 9,    0x0E, 0x31, 0x03, 0x21, 0x53, 12,   5,
    // seat 3
    0,    0,    0,    0,    0,    0,    0,    0,    0,    0,    0,    0,
    0,    0,    0,    0,    0,    0,    0,    0,    0,    0,    0,    0,
    0,    0,    0,    0,    0,    0,    0,    0,    0,    0,    0,    0,
};

constexpr uint8_t kGuestMac[6] = {2, 0, 0, 0, 0, 0x22}, kHostMac[6] = {2, 0, 0, 0, 0, 0x11},
                  kFernMac[6] = {2, 0, 0, 0, 0, 0x33};

inline pet::PartyCard mossCard() {
  pet::PartyCard card;
  std::snprintf(card.name, sizeof(card.name), "MOSS");
  card.stage = pet::Stage::Cobble;
  card.favourite = pet::Food::Raindrop;
  card.sick = true;
  const pet::Pet::MotifStep motif[] = {{0, 2}, {1, 3}, {2, 4}, {3, 5}, {0, 5}};
  std::memcpy(card.motif, motif, sizeof(motif));
  card.games = 0x7F;
  return card;
}

inline pet::PartyLive busyLive() {
  pet::PartyLive live;
  live.setWave(5);
  live.setGlow(10);
  live.supper = 9;
  live.setBrought(pet::Dish::Raindrop);
  live.setThanks(pet::ThankYou::Hop);
  live.setServes(17);
  live.setServedSeat(1);
  live.servedMask = 0x03;  // seats 0 and 1
  live.round = 0x21;
  live.setRoundState(pet::RoundState::Playing);
  live.setBest(true);
  live.setFedToday(true);
  live.score = 12;
  live.proposal = 5;
  return live;
}

inline pet::SeatFrame goldenSeat() {
  pet::SeatFrame f;
  f.head.seq = 0x1234;
  f.head.table = 0xA1B2C3D4u;
  f.head.from = 0x01020304u;
  f.to = 0xCAFEF00Du;
  f.want = pet::SeatWant::Sit;
  f.epoch = 7;
  f.newestRound = 0x21;
  f.gamesRev = 3;
  f.card = mossCard();
  f.live = busyLive();
  return f;
}

inline pet::SeatRecord seatRecord(pet::SeatState state, const uint8_t (&mac)[6], uint32_t nonce,
                                  const pet::PartyCard& card) {
  pet::SeatRecord seat;
  seat.state = state;
  std::memcpy(seat.mac, mac, sizeof(mac));
  seat.nonce = nonce;
  seat.card = card;
  return seat;
}

inline pet::PartyCard plainCard(const char* name, pet::Stage stage, uint8_t games) {
  pet::PartyCard card;
  std::snprintf(card.name, sizeof(card.name), "%s", name);
  card.stage = stage;
  for (pet::Pet::MotifStep& step : card.motif) step = {0, 2};
  card.games = games;
  return card;
}

inline pet::TableFrame goldenTable() {
  pet::TableFrame t;
  t.head.seq = 0xFFFF;
  t.head.table = 0xA1B2C3D4u;
  t.head.from = 0x01020304u;
  t.slowDance = true;
  t.epoch = 254;
  t.hostSeat = 2;
  t.guestsHeard = 1;
  t.seatCount = 4;
  t.phase = pet::PartyPhase::Playing;
  t.left10ms = 300;
  t.round = 0x21;
  t.game = pet::Game::Lamb;
  t.proposer = 1;
  t.seed = 0xDEADBEEFu;
  t.course = pet::Course::Finale;
  t.supper = 9;
  t.players = 0x07;
  t.gamesRev = 3;
  t.seats[0] = seatRecord(pet::SeatState::Here, kGuestMac, 0x11223344u, plainCard("", pet::Stage::Pebbling, 0x08));
  t.seats[1] = seatRecord(pet::SeatState::Held, kFernMac, 0x55667788u,
                          plainCard("FERN", pet::Stage::Puddingstone, 0x7F));
  t.seats[1].card.favourite = pet::Food::Raindrop;
  t.seats[1].live.supper = 9;
  t.seats[1].live.round = 0x21;
  t.seats[1].live.setRoundState(pet::RoundState::Left);
  t.seats[1].live.score = 40;
  t.seats[2] = seatRecord(pet::SeatState::Here, kHostMac, 0x01020304u, mossCard());
  t.seats[2].live = busyLive();
  t.seats[3].card = mossCard();  // an empty seat may hold leftovers: they are not sent
  return t;
}

inline pet::FrameKind kindOf(const uint8_t* data, size_t len) {
  pet::TableFrame table;
  pet::SeatFrame seat;
  return pet::decode(data, len, kHostMac, table, seat);
}

}  // namespace wire
