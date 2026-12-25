// A friend that comes to the leaf by itself (Feature 7): a whole session and its supper, and a small script that
// presses the keys. The console seats such friends on one board, and a second board can be one. Pure C++17, and nothing
// is allocated.
//
//   while (a frame waits for it) friend.onFrame(...);
//   friend.step(now);
#pragma once
#include <cstdint>

#include "party.h"
#include "party_round.h"
#include "supper.h"

namespace pet {

constexpr uint32_t kThinkMinMs = 1000, kThinkMaxMs = 3000;  // before each key
constexpr uint32_t kFriendLeafMs = 3000;    // no leaf near for that long: it sets one, if it is the one to do so
constexpr uint32_t kFriendSupperMs = 8000;  // as the host: nobody has come for that long, so it starts the supper

// The friends of the console: 0 MOSS, 1 FERN, any other the widest name there is.
PartyCard friendCard(uint8_t which);

class PartyFriend final : private IPartyAir {
 public:
  explicit PartyFriend(IPartyAir& air) : air_(&air) {}
  PartyFriend(const PartyFriend&) = delete;  // its session speaks through it
  PartyFriend& operator=(const PartyFriend&) = delete;

  void open(uint32_t now, const PartyIdentity& me, const PartyCard& card);
  void onFrame(uint32_t now, uint32_t rxMs, const uint8_t mac[6], int8_t rssi, const uint8_t* data, size_t len);
  void step(uint32_t now);

  void leave(uint32_t now);  // goes home, and stays there until back()
  void back(uint32_t now);
  void mute(uint32_t now, uint32_t ms);  // out of range for so long: it is not heard and hears nothing
  bool skip(uint32_t now) { return supper_.skip(now); }  // as the host

  void setCard(const PartyCard& card);
  void setStage(Stage stage);
  void setName(const char* name);  // letters and spaces, cut to 8; "" = unnamed
  void setSick(bool sick);
  void setsLeaf(bool on) { setsLeaf_ = on; }        // when it finds none; one friend of a group is enough
  void setOldVersion(bool on) { oldVersion_ = on; }  // its frames are of another version, and so are ours to it
  void setOtherRules(bool on) { otherRules_ = on; }  // it says that its games have other rules

  void setGamesRev(uint8_t rev) { party_.setGamesRev(rev); }  // of the games that round() will be played with
  void setPlaysAlong(bool on) { playsAlong_ = on; }           // its answer to an invitation
  void setSkill(uint8_t skill) { skill_ = skill; }            // 0-100, for whoever plays its games

  // Whoever drives the friend plays its games with this, and asks the others for one with propose().
  PartyRound& round() { return round_; }
  const Party& party() const { return party_; }
  const Supper& supper() const { return supper_; }
  const PartyCard& card() const { return card_; }
  bool oldVersion() const { return oldVersion_; }
  bool otherRules() const { return otherRules_; }
  bool playsAlong() const { return playsAlong_; }
  uint8_t skill() const { return skill_; }

 private:
  // It thinks again whenever this changes.
  struct Scene {
    PartyState state = PartyState::Off;
    PartyPhase phase = PartyPhase::Gather;
    Course course = Course::Hello;
    uint8_t pets = 0;
  };

  void send(const uint8_t* data, size_t len) override;
  void think(uint32_t now);
  void act(uint32_t now);
  bool joinLeaf(uint32_t now);
  void lookForLeaf(uint32_t now);
  void gather(uint32_t now);
  void dine(uint32_t now);
  void greet();

  IPartyAir* air_;
  Party party_{*this};
  PartyRound round_{party_};
  Supper supper_{party_};
  Pcg32 rng_;
  PartyIdentity me_ = {};
  PartyCard card_;

  Scene scene_;
  uint32_t sceneAt_ = 0, actAt_ = 0;
  bool muted_ = false;
  uint32_t mutedUntil_ = 0;
  bool setsLeaf_ = false, oldVersion_ = false, otherRules_ = false;
  bool playsAlong_ = true;
  uint8_t skill_ = 50;
};

}  // namespace pet
