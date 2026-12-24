#include "party_radio.h"

#include <Arduino.h>

#include <cstring>
#include <new>

namespace app {

bool PartyRadio::start() {
  if (pretend_ == Pretend::Taken) return false;
  broken_ = pretend_ == Pretend::Broken;
  counters_ = {};
  on_ = broken_ || !usesRadio() || net::startParty();
  return on_;
}

pet::RadioState PartyRadio::poll(uint32_t now) {
  if (broken_) return pet::RadioState::Failed;
  if (!usesRadio()) return pet::RadioState::Ready;
  switch (net::pollParty(now)) {
    case net::PartyLink::Ready: return pet::RadioState::Ready;
    case net::PartyLink::Failed: return pet::RadioState::Failed;
    default: return pet::RadioState::Starting;
  }
}

void PartyRadio::send(const uint8_t* data, size_t len) {
  if (usesRadio()) net::partySend(data, len);
  if (crowd_ == nullptr) return;
  ++counters_.sent;
  crowd_->air().send(data, len);
}

bool PartyRadio::receive(uint32_t now, net::PartyFrame& out) {
  if (usesRadio() && net::partyReceive(out)) return true;
  pet::AirFrame frame;
  if (crowd_ == nullptr || !crowd_->receive(now, frame)) return false;
  static_assert(sizeof(frame.data) <= sizeof(out.data));
  std::memcpy(out.mac, frame.mac, sizeof(out.mac));
  std::memcpy(out.data, frame.data, frame.len);
  out.len = frame.len;
  out.rssi = frame.rssi;
  out.rxMs = frame.rxMs;
  ++counters_.heard;
  return true;
}

void PartyRadio::stop() {
  if (on_) net::stopParty();
  on_ = false;
}

void PartyRadio::comeOut(uint32_t now) {
  if (crowd_ == nullptr) return;
  uint8_t mac[6];
  net::partyMac(mac);
  crowd_->open(now, mac);
}

void PartyRadio::step(uint32_t now) {
  if (crowd_ != nullptr) crowd_->step(now);
}

bool PartyRadio::invite(uint8_t friends, uint8_t lossPercent, bool alsoRadio) {
  crowd_.reset();  // there is no room for two
  crowd_.reset(new (std::nothrow) pet::PartyCrowd(friends, lossPercent, esp_random()));
  alsoRadio_ = alsoRadio;
  return crowd_ != nullptr;
}

}  // namespace app
