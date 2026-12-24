#include "party_air.h"

#include <algorithm>
#include <cstring>

#include "time_math.h"

namespace pet {
namespace {

constexpr int8_t kAirRssi = -50;

}  // namespace

FakeAir::FakeAir(AirPacket* packets, size_t count, uint32_t seed) : packets_(packets), count_(count), rng_(seed) {
  std::fill(packets_, packets_ + count_, AirPacket{});
  for (uint8_t i = 0; i < kAirBoards; ++i) {
    ports_[i].air = this;
    ports_[i].board = i;
  }
}

void FakeAir::setBoard(uint8_t board, const uint8_t mac[6]) {
  std::memcpy(ports_[board].mac, mac, sizeof(ports_[board].mac));
}

void FakeAir::cut(uint8_t from, uint8_t to, bool on) { ports_[to].deafTo[from] = on; }

void FakeAir::carry(uint8_t from, const uint8_t* data, size_t len) {
  AirPacket* const packet = std::find_if(packets_, packets_ + count_,
                                         [](const AirPacket& p) { return p.flying == 0 && p.waiting == 0; });
  if (packet == packets_ + count_ || len > kFrameMax) {
    ++overrun_;
    return;
  }
  std::memcpy(packet->data, data, len);
  packet->len = uint8_t(len);
  packet->from = from;
  for (uint8_t to = 0; to < kAirBoards; ++to) {
    if (to == from || ports_[to].deafTo[from]) continue;
    const int copies = happens(quality_.doublePercent) ? 2 : 1;
    for (int i = 0; i < copies; ++i) {
      if (happens(quality_.lossPercent)) continue;
      packet->copies[packet->flying++] = {to, now_ + rng_.below(quality_.delayMs + 1u)};
    }
  }
}

void FakeAir::advance(uint32_t now) {
  now_ = now;
  for (AirPacket* packet = packets_; packet < packets_ + count_; ++packet) {
    for (uint8_t i = packet->flying; i-- > 0;) {
      const AirPacket::Copy copy = packet->copies[i];
      if (!timeReached(now, copy.due)) continue;
      packet->copies[i] = packet->copies[--packet->flying];
      if (rings_[copy.to].push({packet, now + rng_.below(quality_.aheadMs + 1u)})) ++packet->waiting;
    }
  }
}

bool FakeAir::receive(uint8_t board, AirFrame& out) {
  Arrival arrival = {};
  if (!rings_[board].pop(arrival)) return false;
  AirPacket& packet = *arrival.packet;
  std::memcpy(out.mac, ports_[packet.from].mac, sizeof(out.mac));
  std::memcpy(out.data, packet.data, packet.len);
  out.len = packet.len;
  out.rssi = kAirRssi;
  out.rxMs = arrival.rxMs;
  --packet.waiting;
  return true;
}

}  // namespace pet
