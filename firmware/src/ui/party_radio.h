// Where the frames of the Friends scene come from and go to (Feature 7). The scene knows no other radio.
#pragma once
#include "hal/net.h"
#include "party.h"
#include "party_life.h"

namespace app {

class PartyRadio final : public pet::IPartyAir {
 public:
  bool start();  // false: it is taken, ask again
  bool on() const { return on_; }           // from the start until stop(), also when the start has failed
  pet::RadioState poll(uint32_t now);       // finishes the start; call every loop while it is on
  void send(const uint8_t* data, size_t len) override;
  bool receive(net::PartyFrame& out);       // false: nothing is waiting
  void stop();                              // harmless when it is off

 private:
  bool on_ = false;
};

}  // namespace app
