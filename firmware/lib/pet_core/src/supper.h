// The leaf supper (Feature 7): how long each course takes, what a pet does by itself, who fed whom, and when the
// evening counts. The rules are the sections "The supper" and "Supper rules in code" of
// docs/superpowers/FEATURE7_FRIEND_VISITS_SPEC.md. Pure C++17: the same object runs on the board, in the tests and in
// a virtual friend.
#pragma once
#include <cstdint>

#include "party.h"
#include "supper_company.h"

namespace pet {

constexpr uint32_t kIdleActMs = 7000;        // that long without a press, and the pet acts by itself
constexpr uint32_t kServeGapMs = 900;        // from one serve to the next
constexpr uint32_t kNewGuestMs = 4000;       // nobody waits for a guest that has sat for less
constexpr uint32_t kTooFewMs = 8000;         // fewer than two pets here for that long: the supper is over
constexpr uint32_t kAutoSupperMs = 60000;    // a supper starts by itself
constexpr uint32_t kChoosingMs = 20000;      // and waits that much longer while somebody chooses a game
constexpr uint32_t kSharedSupperMs = 20000;  // together with a friend for that long: it counts
constexpr uint32_t kCardMs = 6000;

struct CourseTime {
  uint32_t minMs, maxMs;  // it ends at the first when everybody has acted, and in any case at the last
};
CourseTime courseTime(Course course, uint8_t pets);
Dish favouriteDish(const PartyCard& card);

// The line about the own pet. NotYet: it has eaten along for less than 20 s, so nobody can say yet what it gets.
// StillHungry may follow (SupperShow::cardLine()): that is not for the table to know.
enum class CardLine : uint8_t { Gain, LovelyEvening, HappyAgain, NextIsYours, NotYet, StillHungry };

class Supper {
 public:
  explicit Supper(Party& party) : party_(&party) {}

  void step(uint32_t now);  // once per loop, after Party::step()

  // The keys. false: nothing happened, because it is not the time for it.
  bool start(uint32_t now);  // as the host, with a friend here
  bool bring(uint32_t now, Dish dish);
  bool serve(uint32_t now, uint8_t seat);
  bool thank(uint32_t now, ThankYou thanks);
  void pressed(uint32_t now) { pressedAt_ = now; }  // any other key: the pet waits for me a little longer
  bool skip(uint32_t now);  // the console: as the host, ends the course or the wait for one. false: neither

  void setFedToday(bool fed) { fedToday_ = fed; }  // my pet has had its supper of the day; the friends see it

  // What the table shows.
  bool eating() const;            // my pet eats along; else it came too late and watches
  bool eats(uint8_t seat) const;  // so does the pet on that seat
  Dish broughtBy(uint8_t seat) const;           // to this supper: the leaf shows it
  bool served(uint8_t seat) const;              // by a friend. Whoever is not when Serve ends gets a berry of the river
  uint8_t eaters() const;                       // pets that are here and eat: the time of Serve goes by them
  uint8_t nextUnserved(uint8_t from) const;     // the next friend round the table whose plate is empty, or kNoSeat
  Dish plateOf(uint8_t seat, bool& tea) const;  // None: it is empty. With `tea` a cup stands there instead of the dish
  bool takeTea();                               // true once per supper: a friend brought tea, give it to my sick pet

  // The end. A supper is settled at its card, or on any way out before: also after Party::leave(), so step() once more.
  bool takeSettlement();  // true once per supper, when my pet has earned it: then paySupper()
  bool settled() const { return settled_; }  // until the next one begins
  const Company& settledWith() const { return settledWith_; }  // who ate along at the last one that was settled
  bool cardUp() const;    // the card is on the screen, also when the host's word of it was lost
  CardLine cardLine(bool fedBefore, const SupperGain& gain) const;

 private:
  struct Plate {
    Dish dish = Dish::None;
    bool tea = false;
  };

  bool in(Course course) const;
  const PartyLive& liveOf(uint8_t seat) const;  // of a taken seat; my own is newer than what the host says
  bool hungry(uint8_t seat) const;              // here, eats along, and nobody has served it yet

  void followTable();
  void followSeats(uint32_t now);
  void followCourse(uint32_t now);
  void joinSupper(uint32_t now);
  void noteServes();
  void countTime(uint32_t now);
  void settle(uint32_t now);
  void actAlone(uint32_t now);
  void choose(uint32_t now, Dish dish);

  void hostStep(uint32_t now);
  bool waitedFor(uint32_t now, uint8_t seat) const;
  bool hasActed(uint8_t seat) const;
  bool everyoneActed(uint32_t now) const;
  void nextCourse(uint32_t now);
  void waitForSupper(uint32_t now);

  Party* party_;
  uint32_t table_ = 0;  // the leaf I sit at, 0: none

  // What the table showed at the last step.
  PartyPhase phase_ = PartyPhase::Gather;
  Course course_ = Course::Hello;
  uint8_t supper_ = 0;
  uint32_t courseAt_ = 0;  // when I saw it begin

  bool fedToday_ = false;
  uint32_t pressedAt_ = 0;
  uint32_t serveAgainAt_ = 0;

  uint32_t nonce_[kPartyMax] = {};  // who sits there, or who did last
  Plate plates_[kPartyMax] = {};
  uint8_t noted_[kPartyMax] = {};  // the serves of that seat that are on a plate already, one bit per seat
  bool teaCame_ = false, teaWaits_ = false;

  uint32_t companyAt_ = 0;  // two pets were here

  // The last supper that I ate, and the time that I spent at it together with a friend. A new host may bring it back.
  uint32_t mealTable_ = 0;
  uint8_t meal_ = 0;
  uint32_t steppedAt_ = 0, sharedMs_ = 0;
  Company company_, settledWith_;  // a settled one is read when the next supper has begun already
  bool settled_ = false, settlementWaits_ = false;
  bool cardMissed_ = false;  // it was settled without a card: shown for a while from settledAt_ on
  uint32_t settledAt_ = 0;

  // As the host: pets that I have heard since they came or since I keep the table, and from when on.
  uint8_t heard_ = 0;
  uint32_t heardAt_[kPartyMax] = {};
  uint32_t gatherAt_ = 0;  // the wait for a supper that starts by itself
  uint8_t choosing_ = 0;   // who had the list of games open at the last step
};

}  // namespace pet
