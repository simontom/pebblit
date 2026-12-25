// One board under test. The test plays everybody around it, frame by frame.
#pragma once
#include <unity.h>

#include <algorithm>
#include <cstdio>
#include <cstring>
#include <initializer_list>

#include "party.h"
#include "party_wire.h"

namespace bench {

using namespace pet;

constexpr uint8_t kMe = 1, kFern = 2, kPip = 3, kOlga = 4;  // boards, by the last byte of their MAC
constexpr uint32_t kMyNonce = 0x500;

struct Mac {
  explicit Mac(uint8_t board) { bytes[5] = board; }
  uint8_t bytes[6] = {2, 0, 0, 0, 0, 0};
};

constexpr uint32_t nonceOf(uint8_t board) { return board == kMe ? kMyNonce : board * 0x100u; }

inline PartyCard cardOf(uint8_t board) {
  constexpr const char* kNames[] = {"", "MOSS", "FERN", "PIP", "OLGA"};
  PartyCard card;
  std::snprintf(card.name, sizeof(card.name), "%s", board < 5 ? kNames[board] : "");
  card.stage = Stage::Cobble;
  for (Pet::MotifStep& step : card.motif) step = {0, 2};
  return card;
}

inline SeatRecord recordOf(uint8_t board, SeatState state = SeatState::Here) {
  SeatRecord seat;
  seat.state = state;
  std::memcpy(seat.mac, Mac(board).bytes, sizeof(seat.mac));
  seat.nonce = nonceOf(board);
  seat.card = cardOf(board);
  return seat;
}

constexpr uint32_t kTable = 0x7AB1E;

// The table of boards[0], which sits on `hostSeat`; the others follow on the free seats from 0 on.
inline TableFrame tableOf(std::initializer_list<uint8_t> boards, uint8_t hostSeat = 0, uint8_t epoch = 1) {
  TableFrame t;
  t.head.table = kTable;
  t.epoch = epoch;
  t.hostSeat = hostSeat;
  t.guestsHeard = uint8_t(boards.size() - 1);
  uint8_t next = 0;
  for (uint8_t board : boards) {
    const bool host = board == *boards.begin();
    if (!host && next == hostSeat) ++next;
    t.seats[host ? hostSeat : next++] = recordOf(board);
  }
  t.head.from = nonceOf(*boards.begin());
  return t;
}

inline TableFrame goodbye(TableFrame t) {
  t.goodbye = true;
  return t;
}

inline SeatFrame seatOf(uint8_t board, SeatWant want, uint32_t to = kMyNonce, uint32_t table = kTable) {
  SeatFrame s;
  s.head.table = table;
  s.head.from = nonceOf(board);
  s.to = to;
  s.want = want;
  s.card = cardOf(board);
  return s;
}

struct Bench : IPartyAir {
  Bench() { party.open(now, identity(), cardOf(kMe)); }

  static PartyIdentity identity(uint32_t nonce = kMyNonce) {
    PartyIdentity id = {};
    std::memcpy(id.mac, Mac(kMe).bytes, sizeof(id.mac));
    id.nonce = nonce;
    id.seed = 77;
    return id;
  }

  // Everything it sends must be a frame that the others accept.
  void send(const uint8_t* data, size_t len) override {
    TableFrame t;
    SeatFrame s;
    lastKind = decode(data, len, Mac(kMe).bytes, t, s);
    TEST_ASSERT_TRUE_MESSAGE(lastKind == FrameKind::Table || lastKind == FrameKind::Seat, "sent a bad frame");
    if (lastKind == FrameKind::Table) table = t;
    else if (s.want != SeatWant::Leave) seat = s;
    else if (++leaves > 0) leave = s;
    if (lastKind == FrameKind::Table && t.goodbye) ++goodbyes;
    ++sent;
    sentAt = now;
  }

  // A leaf of my own, with these guests on the seats from 1 on.
  void host(std::initializer_list<uint8_t> guests = {}) {
    party.setLeaf(now);
    run(10);
    for (uint8_t board : guests) guest(board, SeatWant::Knock);
    run(70);
  }

  // A guest of my table speaks to me.
  void guest(uint8_t board, SeatWant want) { hear(board, seatOf(board, want, kMyNonce, party.table().head.table)); }

  // Board `board` says something. The number of the frame is filled in, so each one is newer than the last.
  template <class Frame>
  void hear(uint8_t board, const Frame& frame) {
    hear(board, frame, now);
  }
  template <class Frame>
  void hear(uint8_t board, Frame frame, uint32_t rxMs) {  // stamped by the radio at `rxMs`
    frame.head.seq = ++seqOf[board];
    uint8_t bytes[kFrameMax];
    const size_t len = encode(frame, bytes, sizeof(bytes));
    party.onFrame(now, rxMs, Mac(board).bytes, rssi, bytes, len);
  }

  // A leaf whose board speaks another version of the protocol.
  void hearOtherVersion() {
    TableFrame t = tableOf({6});
    t.head.seq = ++seqOf[6];
    uint8_t bytes[kFrameMax];
    const size_t len = encode(t, bytes, sizeof(bytes));
    bytes[3] = kWireVersion + 1;
    party.onFrame(now, now, Mac(6).bytes, -50, bytes, len);
  }

  // What the player sees on that seat; an empty record when nobody is there.
  SeatRecord at(uint8_t index) const {
    const SeatRecord* record = party.seat(index);
    return record == nullptr ? SeatRecord{} : *record;
  }

  // The next news must be this one. `name` as the player reads it.
  void expect(PartyEventKind kind, const char* name = "") {
    PartyEvent event = {};
    TEST_ASSERT_TRUE_MESSAGE(party.pollEvent(event), "no news");
    TEST_ASSERT_EQUAL_INT(int(kind), int(event.kind));
    if (*name != '\0') TEST_ASSERT_EQUAL_STRING(name, event.name);
  }
  void expectNoNews() {
    PartyEvent event = {};
    TEST_ASSERT_FALSE_MESSAGE(party.pollEvent(event), "unexpected news");
  }

  // `nonce` leaves its host for good: the third Leave ends it.
  void expectThreeLeaves(uint32_t nonce) {
    run(200);
    TEST_ASSERT_EQUAL_UINT32(3, leaves);
    TEST_ASSERT_EQUAL_UINT32(nonce, leave.head.from);
    leaves = 0;
  }

  // Listed and pressed: I knock at the table of FERN.
  void joinFern(const TableFrame& t) {
    hear(kFern, t);
    TEST_ASSERT_TRUE(party.join(now, 0));
    run(10);
  }

  // I sit at the table of FERN, on my seat in `t`.
  void sitWithFern(const TableFrame& t) {
    TableFrame before = t;
    for (SeatRecord& record : before.seats) {
      if (record.nonce == kMyNonce) record = {};
    }
    joinFern(before);
    hear(kFern, t);
    TEST_ASSERT_TRUE(party.state() == PartyState::Seated);
  }

  void run(uint32_t ms, uint32_t stepMs = 10) {
    const uint32_t end = now + ms;
    while (now != end) {
      now += std::min(stepMs, end - now);
      party.step(now);
    }
  }

  uint32_t now = 5000;
  int8_t rssi = -50;  // of the frames that it hears
  uint32_t sent = 0, sentAt = 0;
  uint16_t seqOf[16] = {};
  uint32_t leaves = 0, goodbyes = 0;  // that it sent, as a guest and as a host
  SeatFrame leave;                    // the last Leave
  FrameKind lastKind = FrameKind::Bad;
  TableFrame table;  // the last of each kind that it sent
  SeatFrame seat;    // no Leave
  Party party{*this};
};

}  // namespace bench
