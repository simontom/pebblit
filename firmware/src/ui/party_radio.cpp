#include "party_radio.h"

namespace app {

bool PartyRadio::start() {
  on_ = net::startParty();
  return on_;
}

pet::RadioState PartyRadio::poll(uint32_t now) {
  switch (net::pollParty(now)) {
    case net::PartyLink::Ready: return pet::RadioState::Ready;
    case net::PartyLink::Failed: return pet::RadioState::Failed;
    default: return pet::RadioState::Starting;
  }
}

void PartyRadio::send(const uint8_t* data, size_t len) { net::partySend(data, len); }

bool PartyRadio::receive(net::PartyFrame& out) { return net::partyReceive(out); }

void PartyRadio::stop() {
  if (on_) net::stopParty();
  on_ = false;
}

}  // namespace app
