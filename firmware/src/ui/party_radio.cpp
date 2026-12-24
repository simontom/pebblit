#include "party_radio.h"

#include <Arduino.h>

#include <cstring>
#include <new>

#include "pet_games.h"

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
  if (company_ == nullptr) return;
  ++counters_.sent;
  company_->crowd.air().send(data, len);
}

bool PartyRadio::receive(uint32_t now, net::PartyFrame& out) {
  if (usesRadio() && net::partyReceive(out)) return true;
  pet::AirFrame frame;
  if (company_ == nullptr || !company_->crowd.receive(now, frame)) return false;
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
  if (company_ == nullptr) return;
  uint8_t mac[6];
  net::partyMac(mac);
  company_->crowd.open(now, mac);
}

void PartyRadio::step(uint32_t now) {
  if (company_ == nullptr) return;
  company_->crowd.step(now);
  company_->hands.step(now, company_->crowd);
}

bool PartyRadio::invite(uint8_t friends, uint8_t lossPercent, bool alsoRadio) {
  company_.reset();  // there is no room for two
  company_.reset(new (std::nothrow) Company(friends, lossPercent, esp_random()));
  alsoRadio_ = alsoRadio;
  if (company_ == nullptr) return false;
  company_->crowd.setGamesRev(pet::games::kGamesRev);
  return true;
}

}  // namespace app
