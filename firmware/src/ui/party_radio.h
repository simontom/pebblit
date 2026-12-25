// Where the frames of the Friends scene come from and go to (Feature 7): the radio, the virtual friends of `party sim`,
// or both. The scene does not care. Without that command it is the radio and nothing else.
#pragma once
#include <memory>

#include "crowd_player.h"
#include "friend_visit.h"
#include "hal/net.h"
#include "party_crowd.h"

namespace app {

class PartyRadio final : public pet::IVisitRadio {
 public:
  bool start() override;
  bool on() const override { return on_; }
  pet::RadioState poll(uint32_t now) override;  // finishes the start
  void stop() override;
  pet::PartyIdentity comeOut(uint32_t now) override;  // the virtual friends come with me
  void deliver(uint32_t now, pet::Party& party) override;
  void send(const uint8_t* data, size_t len) override;

  // --- the console, only while it is off
  enum class Pretend : uint8_t { Nothing, Taken, Broken };
  bool invite(uint8_t friends, uint8_t lossPercent, bool alsoRadio);  // false: no memory. Until sendHome()
  void sendHome() { company_.reset(); }
  void pretend(Pretend what) { pretend_ = what; }  // from the next start on

  pet::PartyCrowd* crowd() const { return company_ ? &company_->crowd : nullptr; }  // nullptr: no virtual friends
  bool usesRadio() const { return company_ == nullptr || alsoRadio_; }
  Pretend pretended() const { return pretend_; }
  struct Counters {
    uint32_t sent = 0, heard = 0;
  };
  Counters counters() const { return counters_; }  // of the virtual friends, since the last start

 private:
  bool receive(uint32_t now, net::PartyFrame& out);  // false: nothing is waiting

  struct Company {
    Company(uint8_t friends, uint8_t lossPercent, uint32_t seed) : crowd(friends, lossPercent, seed) {}
    pet::PartyCrowd crowd;
    pet::games::CrowdPlayer hands;
  };
  std::unique_ptr<Company> company_;
  bool alsoRadio_ = false;
  Pretend pretend_ = Pretend::Nothing;

  bool on_ = false;
  bool broken_ = false;  // this start has "failed"
  Counters counters_;
};

}  // namespace app
