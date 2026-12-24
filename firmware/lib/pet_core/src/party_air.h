// A simulated radio (Feature 7): it loses, doubles, delays and overtakes frames, so the session rules can be tested
// on a PC, and the console can seat virtual friends on one board. Pure C++17, and nothing is allocated.
#pragma once
#include <cstddef>
#include <cstdint>

#include "party.h"
#include "party_wire.h"
#include "pcg32.h"
#include "spsc_ring.h"

namespace pet {

constexpr uint8_t kAirBoards = kPartyMax + 1;  // one more than find a seat
constexpr uint8_t kAirRing = 16;               // frames that wait for a busy board; the newest are dropped

// What a board hears.
struct AirFrame {
  uint8_t mac[6];
  uint8_t len;
  int8_t rssi;
  uint32_t rxMs;
  uint8_t data[kFrameMax];
};

// A frame in the air, stored once for all who will hear it.
struct AirPacket {
  struct Copy {
    uint8_t to;
    uint32_t due;
  };
  uint8_t data[kFrameMax];
  uint8_t len = 0, from = 0;
  uint8_t flying = 0;   // copies on their way
  uint8_t waiting = 0;  // copies that a ring holds; 0 and 0: the packet is free
  Copy copies[2 * (kAirBoards - 1)] = {};
};

struct AirQuality {
  uint8_t lossPercent = 0, doublePercent = 0;
  uint16_t delayMs = 0;  // at most
  uint16_t aheadMs = 0;  // a frame can be stamped that much later than the loop's `now`
};

class FakeAir {
 public:
  // The caller owns the packets: their number is the memory it can spare.
  FakeAir(AirPacket* packets, size_t count, uint32_t seed);
  void setBoard(uint8_t board, const uint8_t mac[6]);
  void setQuality(const AirQuality& quality) { quality_ = quality; }
  void cut(uint8_t from, uint8_t to, bool on);  // one direction

  IPartyAir& port(uint8_t board) { return ports_[board]; }  // what this board sends into
  void advance(uint32_t now);                               // before the boards take their turns
  bool receive(uint8_t board, AirFrame& out);               // false: nothing is waiting
  uint32_t overrun() const { return overrun_; }             // frames dropped because no packet was free

 private:
  struct Port final : IPartyAir {
    void send(const uint8_t* data, size_t len) override { air->carry(board, data, len); }
    FakeAir* air = nullptr;
    uint8_t board = 0;
    uint8_t mac[6] = {};
    bool deafTo[kAirBoards] = {};
  };
  struct Arrival {
    AirPacket* packet;
    uint32_t rxMs;
  };
  void carry(uint8_t from, const uint8_t* data, size_t len);
  bool happens(uint8_t percent) { return rng_.below(100) < percent; }

  AirPacket* packets_;
  size_t count_;
  Pcg32 rng_;
  AirQuality quality_;
  uint32_t now_ = 0, overrun_ = 0;
  Port ports_[kAirBoards];
  SpscRing<Arrival, kAirRing> rings_[kAirBoards];
};

}  // namespace pet
