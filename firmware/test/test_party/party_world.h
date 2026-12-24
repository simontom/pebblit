// Up to five boards on one bad link, each with its own clock and its own idea of the table.
#pragma once
#include <unity.h>

#include <algorithm>
#include <cstdio>
#include <cstring>
#include <optional>

#include "party.h"
#include "party_air.h"
#include "party_bench.h"

namespace world {

using namespace pet;

#ifdef PET_NATIVE
constexpr uint32_t kRuns = 200, kLongRuns = 40;
constexpr uint8_t kRecorded = 100;
#else
constexpr uint32_t kRuns = 2, kLongRuns = 1;  // on the board
constexpr uint8_t kRecorded = 20;
#endif
constexpr uint32_t kTickMs = 20, kNever = 0xFFFFFFFFu, kForever = 0xFFFFFFFFu;
constexpr uint8_t kNobody = 0xFF;

// The bad link of the spec's figures: 20 % doubles, up to 400 ms late, stamps up to 100 ms ahead of the loop.
constexpr AirQuality badLink(uint8_t lossPercent) { return {lossPercent, 20, 400, 100}; }

constexpr uint32_t everybody(uint8_t boards) { return (1u << boards) - 1u; }

class World {
 public:
  World(uint8_t boards, uint32_t seed, const AirQuality& quality)
      : boards_(boards), seed_(seed), quality_(quality), rng(seed, 5), air(packets_, 64, seed) {
    air.setQuality(quality);
    for (uint8_t i = 0; i < boards_; ++i) {
      mouths_[i].world = this;
      mouths_[i].board = i;
      air.setBoard(i, bench::Mac(uint8_t(i + 1)).bytes);
      offset_[i] = i == seed % boards ? 0xFFFFF000u : rng.next();  // one clock wraps after 4 s
      open(i);
    }
  }

  void open(uint8_t i) {
    PartyIdentity id = {};
    std::memcpy(id.mac, bench::Mac(uint8_t(i + 1)).bytes, sizeof(id.mac));
    id.nonce = rng.next() | 1u;
    id.seed = rng.next();
    party[i].open(now(i), id, bench::cardOf(uint8_t(i + 1)));
  }

  uint32_t now(uint8_t i) const { return time + offset_[i]; }

  // Board 0 sets a leaf, and the others press Join as soon as they see it.
  void gather(uint8_t boards) {
    party[0].setLeaf(now(0));
    for (uint8_t i = 1; i < boards; ++i) wish[i] = 0;
  }
  void gather() { gather(boards_); }

  void tick() {
    time += kTickMs;
    air.advance(time);
    AirFrame f = {};
    for (uint8_t i = 0; i < boards_; ++i) {
      if (time < busyUntil_[i]) continue;
      const PartyState before = party[i].state();
      while (air.receive(i, f)) party[i].onFrame(now(i), f.rxMs + offset_[i], f.mac, f.rssi, f.data, f.len);
      pressJoin(i);
      party[i].step(now(i));
      const bool guest = before == PartyState::Seated || before == PartyState::Rejoining;
      if (guest && party[i].hosting()) ++takeovers;
    }
  }

  // --- what goes wrong

  void stall(uint8_t i, uint32_t ms) { busyUntil_[i] = time + ms; }  // its loop stands still, the radio goes on
  void unplug(uint8_t i) { busyUntil_[i] = kForever; }
  void plugIn(uint8_t i) {  // it restarts, and knows nothing any more
    busyUntil_[i] = 0;
    AirFrame f = {};
    while (air.receive(i, f)) {}
    party[i] = Party(mouths_[i]);
    open(i);
  }
  void mute(uint8_t i, bool on) {  // nobody hears it
    for (uint8_t k = 0; k < boards_; ++k) air.cut(i, k, on);
  }
  void deafen(uint8_t i, bool on) {  // it hears nobody
    for (uint8_t k = 0; k < boards_; ++k) air.cut(k, i, on);
  }
  void takeAway(uint8_t i, bool on) {  // out of range
    mute(i, on);
    deafen(i, on);
  }

  // Somebody has recorded everything, and sends an old frame again from the address it came from.
  void replayOne() {
    const Recorded& old = recorded_[rng.below(kRecorded)];
    if (old.len == 0) return;
    for (uint8_t i = 0; i < boards_; ++i) {
      if (time < busyUntil_[i]) continue;
      party[i].onFrame(now(i), now(i), bench::Mac(uint8_t(old.from + 1)).bytes, -50, old.data, old.len);
    }
  }

  uint8_t hostAmong(uint32_t mask) const {
    for (uint8_t i = 0; i < boards_; ++i) {
      if (((mask >> i) & 1u) != 0 && party[i].hosting()) return i;
    }
    return kNobody;
  }
  void run(uint32_t ms) {
    for (const uint32_t end = time + ms; time < end;) tick();
  }

  // Do the boards of `mask`, and only they, sit together, and does each of them see all the others?
  bool whole(uint32_t mask) const {
    int hosts = 0;
    for (uint8_t i = 0; i < boards_; ++i) {
      if (((mask >> i) & 1u) == 0) continue;
      const PartyState state = party[i].state();
      if (state != PartyState::Hosting && state != PartyState::Seated) return false;
      hosts += state == PartyState::Hosting;
      if (seen(i) != mask) return false;
    }
    return hosts == 1;
  }

  // Milliseconds until whole(mask), or kNever.
  uint32_t until(uint32_t mask, uint32_t limitMs) {
    for (const uint32_t start = time; time - start < limitMs;) {
      tick();
      if (whole(mask)) return time - start;
    }
    return kNever;
  }

  // They must sit together within `limitMs`, and stay so for a while: no ghost, no second host.
  uint32_t expectWhole(uint32_t mask, uint32_t limitMs, const char* what) {
    const uint32_t took = until(mask, limitMs);
    TEST_ASSERT_TRUE_MESSAGE(took != kNever, label(what));
    return took;
  }
  void expectStaysWhole(uint32_t mask, uint32_t ms, const char* what) {
    for (const uint32_t end = time + ms; time < end;) {
      tick();
      TEST_ASSERT_TRUE_MESSAGE(whole(mask), label(what));
    }
  }

  // For the message of a failed assert.
  const char* label(const char* what) const {
    static char line[96];
    std::snprintf(line, sizeof(line), "%s: seed %lu, %u boards, %u %% loss, at %lu ms", what, (unsigned long)seed_,
                  unsigned(boards_), unsigned(quality_.lossPercent), (unsigned long)time);
    return line;
  }

 private:
  // Whatever a board says, the others must be able to use it.
  struct Mouth final : IPartyAir {
    void send(const uint8_t* data, size_t len) override {
      TableFrame t;
      SeatFrame s;
      const FrameKind kind = decode(data, len, bench::Mac(uint8_t(board + 1)).bytes, t, s);
      const bool good = kind == FrameKind::Table || kind == FrameKind::Seat;
      TEST_ASSERT_TRUE_MESSAGE(good, world->label("sent a bad frame"));
      world->remember(board, data, len);
      world->air.port(board).send(data, len);
    }
    World* world = nullptr;
    uint8_t board = 0;
  };

  struct Recorded {
    uint8_t from = 0, len = 0;
    uint8_t data[kFrameMax] = {};
  };

  void remember(uint8_t from, const uint8_t* data, size_t len) {
    Recorded& place = recorded_[nextRecord_++ % kRecorded];
    place.from = from;
    place.len = uint8_t(len);
    std::memcpy(place.data, data, len);
  }

  // The boards that board `i` sees at its table, itself included; 0 when its own seat is not its own.
  uint32_t seen(uint8_t i) const {
    uint32_t mask = 0;
    for (uint8_t s = 0; s < kPartyMax; ++s) {
      const SeatRecord* seat = party[i].seat(s);
      if (seat == nullptr) continue;
      if (seat->state != SeatState::Here) return 0;
      mask |= 1u << (seat->mac[5] - 1);
      if ((seat->mac[5] == i + 1) != (s == party[i].mySeat())) return 0;
    }
    return mask;
  }

  void pressJoin(uint8_t i) {
    if (wish[i] == kNobody) return;
    for (uint8_t k = 0; k < party[i].leaves().size(); ++k) {
      if (party[i].leaves().at(k)->mac[5] != wish[i] + 1 || !party[i].join(now(i), k)) continue;
      wish[i] = kNobody;
      return;
    }
  }

  uint8_t boards_;
  uint32_t seed_;
  AirQuality quality_;
  AirPacket packets_[64];
  Mouth mouths_[kAirBoards];
  uint32_t offset_[kAirBoards] = {};
  uint32_t busyUntil_[kAirBoards] = {};
  Recorded recorded_[kRecorded];
  uint32_t nextRecord_ = 0;

 public:
  Pcg32 rng;
  uint32_t time = 0;
  uint32_t takeovers = 0;  // guests that became the host
  FakeAir air;
  uint8_t wish[kAirBoards] = {kNobody, kNobody, kNobody, kNobody, kNobody};  // whose leaf it joins, once it is listed
  Party party[kAirBoards] = {Party(mouths_[0]), Party(mouths_[1]), Party(mouths_[2]), Party(mouths_[3]),
                             Party(mouths_[4])};
};

// One at a time and static: the loop stack of the board is small.
inline World& fresh(uint8_t boards, uint32_t seed, const AirQuality& quality) {
  static std::optional<World> world;
  world.emplace(boards, seed, quality);
  return *world;
}

// The usual start: the first `seated` of `boards` sit at the leaf of board 0, and it has been so for a while.
inline World& atTheLeaf(uint8_t boards, uint32_t seed, uint8_t lossPercent, uint8_t seated) {
  World& w = fresh(boards, seed, badLink(lossPercent));
  w.gather(seated);
  w.expectWhole(everybody(seated), 20000, "not seated");
  w.run(w.rng.below(3000));
  w.expectWhole(everybody(seated), 2000, "not seated any more");
  w.takeovers = 0;
  return w;
}

// One guest takes over for each host that is lost. But each counts from the last frame that it heard itself: when 30 %
// are lost, the second in line may have heard nothing for 1.5 s longer than the first, and then both take over. It is
// rare, and the lower seat wins as soon as they hear each other.
inline bool takeoversFit(uint32_t takeovers, uint32_t losses, uint8_t lossPercent) {
  return takeovers == losses || (lossPercent > 0 && takeovers == losses + 1);
}

// Every case runs without loss and with 30 %.
template <class Case>
void inManyRuns(Case one) {
  for (uint8_t loss : {0, 30}) {
    for (uint32_t run = 0; run < kLongRuns; ++run) one(loss, run);
  }
}

// How long something took in many runs.
class Times {
 public:
  void add(uint32_t ms) { ms_[count_++] = ms; }
  uint32_t median() { return at(count_ / 2); }
  uint32_t worst() { return at(count_ - 1); }

 private:
  uint32_t at(uint32_t place) {
    std::sort(ms_, ms_ + count_);
    return ms_[place];
  }
  uint32_t ms_[2 * kRuns] = {};
  uint32_t count_ = 0;
};

}  // namespace world
