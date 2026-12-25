// What the player reads, may press and sees move at a leaf supper (Feature 7). The table "The supper" of
// docs/superpowers/FEATURE7_FRIEND_VISITS_SPEC.md. The rules of the evening are in supper.h. Pure C++17.
#pragma once
#include <cstdint>

#include "party.h"
#include "party_moves.h"
#include "party_page.h"
#include "supper.h"
#include "supper_pay.h"

namespace pet {

// When each movement of a pet began, 0: not yet.
struct SupperActs {
  uint32_t hopAt = 0, splashAt = 0, glowAt = 0, chewAt = 0, sparkleAt = 0;
};

class SupperShow {
 public:
  void step(uint32_t now, Party& party, const Supper& supper);  // each loop, after Supper::step()

  bool on() const { return on_; }  // a course or the card is on the screen
  Course course() const { return course_; }  // which one, while on()
  PartyPage page(Party& party, const Supper& supper) const;
  uint32_t courseAt() const { return courseAt_; }                  // when it began
  uint16_t timeLeft(uint32_t now, const Party& party) const;       // of 1000; 0xFFFF: no limit
  const SupperActs& of(uint8_t seat) const { return acts_[seat < kPartyMax ? seat : 0]; }

  uint8_t picked() const { return picked_; }  // the friend that Serve would feed, or kNoSeat
  void pick(const Party& party, const Supper& supper, int step);  // -1: the one before it, +1: the next
  void closeCard() { closed_ = true; }
  // What the card says about my pet. NotYet: nothing, also while no card is on the screen.
  CardLine cardLine(uint32_t now, const Supper& supper, const SupperPay& pay, bool hungry) const;

  bool telling(uint32_t now) const { return said_[0].what != kNoText && elapsed(now, saidAt_) < kLineMs * lines(); }
  PartyText text(uint32_t now, char* out, size_t cap) const;  // who feeds whom, and how it tastes

 private:
  static constexpr uint32_t kLineMs = 1000;
  struct Line {
    PartyText what = kNoText;
    char a[kCardNameLen + 1] = "", b[kCardNameLen + 1] = "";
  };
  struct Seen {  // of one pet; an older copy of its Live takes nothing back
    uint32_t nonce = 0;  // who sits there, 0: nobody
    uint8_t supper = 0;  // that it eats, 0: none
    uint8_t servedMask = 0;
    HeardCount serves;
    ThankYou thanks = ThankYou::None;
  };

  uint32_t lines() const { return said_[1].what == kNoText ? 1 : 2; }
  void followCourse(uint32_t now, const Party& party, const Supper& supper);
  void followPet(uint32_t now, Party& party, const Supper& supper, uint8_t seat);
  void showServe(uint32_t now, const Party& party, uint8_t server, uint8_t guest, Dish dish, bool tell);
  void showRiver(uint32_t now, const Party& party, const Supper& supper);
  void keepPick(const Party& party, const Supper& supper);

  bool on_ = false, card_ = false, closed_ = false;
  Course course_ = Course::Hello;
  uint32_t courseAt_ = 0;
  uint32_t lengthMs_ = 0;
  uint8_t picked_ = kNoSeat;
  uint32_t jumps_ = 0;  // of the choice, by itself: the friend has gone
  uint8_t myServes_ = 0;
  SupperActs acts_[kPartyMax] = {};
  Seen seen_[kPartyMax] = {};
  Line said_[2];
  uint32_t saidAt_ = 0;
};

PartyText cardText(CardLine line);  // kNoText for NotYet, and for Gain: that is a gainLine()

}  // namespace pet
