// A visit to friends (Feature 7), from the menu item until the way home: it opens the radio and the session, follows
// both, starts and ends my games, pays my supper, and says what is read and what the keys do. The board around it only
// draws what it says and does what it asks for, so a test can play whole evenings without one. Pure C++17.
#pragma once
#include <cstdint>

#include "keepsake.h"
#include "party.h"
#include "party_command.h"
#include "party_life.h"
#include "party_moves.h"
#include "party_page.h"
#include "party_round.h"
#include "pet.h"
#include "pet_interfaces.h"
#include "round_show.h"
#include "supper.h"
#include "supper_pay.h"
#include "supper_show.h"

namespace pet {

// Where the frames come from and go to.
class IVisitRadio : public IPartyAir {
 public:
  virtual bool start() = 0;                  // false: it is taken, ask again
  virtual bool on() const = 0;               // from the start until stop(), also when the start has failed
  virtual RadioState poll(uint32_t now) = 0;  // each loop while it is on
  virtual void stop() = 0;                   // harmless when it is off
  virtual PartyIdentity comeOut(uint32_t now) = 0;       // once per visit, when it is ready: who I am this time
  virtual void deliver(uint32_t now, Party& party) = 0;  // each loop: what my friends have sent
};

// A game that all play at the same time, each on its own board.
struct MyGame {
  Game game = Game::Leaves;
  uint32_t seed = 0;  // the same for all who play
  uint8_t seat = 0;
  uint32_t startMs = 0;  // now, or a bit earlier
  bool slowDance = false;
};

class IVisitBoard : public IPalsStore, public IKnownStore {
 public:
  virtual Pet& pet() = 0;
  virtual uint32_t epoch() const = 0;  // the clock on the wall
  virtual void petChanged() = 0;       // save it some time
  virtual void savePet() = 0;          // save it now
  virtual void loadPals(Pals& out) = 0;
  virtual void loadKnown(KnownFriends& out) = 0;

  // --- the screen
  virtual bool leafShown() const = 0;
  virtual bool gameShown(Game game) const = 0;
  virtual void showLeaf(uint32_t now) = 0;
  virtual void showHome(uint32_t now, const char* goodbye) = 0;  // "": without a word
  virtual void letGoOfKeys() = 0;  // a button that is down now means nothing until it is pressed again

  // --- my game
  virtual void startGame(const MyGame& mine) = 0;
  virtual uint8_t pointsSoFar(Game game) const = 0;
  virtual void gameOver() = 0;  // the next one that I play alone has luck of its own again
};

// A line on the screen. kNoText with letters in it: none of the texts, but what a supper gave, `+8 joy`.
struct ShownLine {
  PartyText what = kNoText;  // for the tests: the screen needs only the letters
  char text[kStripChars + 1] = "";  // the longest place. "" = nothing stands there
};

struct VisitWords {
  ShownLine strip;   // nothing: clock and name, as everywhere
  ShownLine box[2];  // over any screen; both nothing = no box
  ShownLine keys[3];
  ShownLine together, cardLine;  // of a card; a supper has only the second one
};

enum class PartyScreen : uint8_t { Table, Supper, Round };  // Round: the card of a game together

struct ShownPet {
  uint8_t seat = 0;     // gives the colour
  bool seated = false;  // false: my own pet, and it has no seat
  const PartyCard* card = nullptr;  // until the next step() or key()
  bool own = false;
  uint8_t mist = 0;                 // 0 clear, 3 nearly gone
  uint32_t waveAt = 0, glowAt = 0;  // when it began, 0: not yet
};
constexpr int kShownPets = kPartyMax + 1;  // all at the table, and mine that has no seat

class FriendVisit {
 public:
  FriendVisit(IVisitRadio& radio, IVisitBoard& board) : radio_(radio), board_(board), party_(radio) {}
  FriendVisit(const FriendVisit&) = delete;  // its parts know each other
  FriendVisit& operator=(const FriendVisit&) = delete;

  void open(uint32_t now, uint8_t gamesRev);  // for a pet with canVisit() == Ok
  bool isOpen() const { return open_; }
  void step(uint32_t now);  // each loop, also after the way home: the goodbye takes a moment
  void drawn() { drawn_ = true; }  // the leaf has been on the screen: the start of the radio may hold the loop up

  // --- the player
  void touched(uint32_t now);  // somebody is there: a key, or the console in place of one
  bool key(uint32_t now, Button button, Press how);  // at the leaf. false: it began too early to mean anything
  bool playing() const { return open_ && game_.running && board_.gameShown(game_.game); }  // a game with friends
  bool gameKey(uint32_t now);  // false: that press was meant for the screen before the game
  void gameEnded(uint32_t now, uint8_t points, bool best);
  void gameLeft(uint32_t now);
  // Returns the line to print; nullptr: that command is for the board. `crowd`: nullptr without `party sim`.
  const char* run(uint32_t now, const PartyCommand& command, PartyCrowd* crowd);

  // --- the screen
  PartyScreen screen() const;
  const PartyPage& page() const { return page_; }  // as it was in the last step
  VisitWords words(uint32_t now) const;
  int pets(uint32_t now, ShownPet (&out)[kShownPets]) const;  // in the order of the table
  uint32_t myGlowAt() const { return glowAt(party_.mySeat()); }
  const PartyCard& card() const { return card_; }
  const SupperShow& supperShow() const { return supperShow_; }
  const RoundShow& roundShow() const { return roundShow_; }

  // --- the parts, for the pictures and what the console prints
  const Party& party() const { return party_; }
  const Supper& supper() const { return supper_; }
  const PartyRound& round() const { return round_; }
  bool pays() const { return pays_; }
  void setPays(bool on) { pays_ = on; }
  bool forgetSupper();  // the pet may be paid again today. false: that could not be stored
  bool forgetFriends();  // each friend is new again. false: as above

 private:
  struct Play {
    bool running = false;  // from its start until it ends or is left
    Game game = Game::Leaves;
    uint32_t startedAt = 0;
  };

  // --- the radio and the session
  void askForRadio(uint32_t now);
  RadioState radioState(uint32_t now) { return radio_.on() ? radio_.poll(now) : request_.state(); }
  void stepRadio(uint32_t now);
  void stepSession(uint32_t now);
  SupperGain stepSupper(uint32_t now);  // what a supper that ended just now has brought
  SupperGain end(uint32_t now);
  void goHome(uint32_t now, PartyText words);

  // --- my game
  void stepRound(uint32_t now);
  void startMine(uint32_t now);
  void finishMine(uint8_t points, RoundState how, bool best);
  void dropGame();  // it ends in another way than by itself: unpaid
  void showLeaf(uint32_t now);

  // --- keys and words
  bool fit() const { return board_.pet().canPlay() == Reaction::Ok; }
  void preparePage(uint32_t now);
  void press(uint32_t now, PartyText key);
  bool pressSupper(uint32_t now, PartyText key);
  void wave();
  void glow();
  void writePage(VisitWords& out) const;
  void writeNews(uint32_t now, VisitWords& out) const;
  void writeSupperCard(uint32_t now, VisitWords& out) const;
  void writeRoundCard(uint32_t now, VisitWords& out) const;
  CardLine cardLine(uint32_t now) const;  // what the card of the supper says about my pet
  uint32_t glowAt(uint8_t seat) const;  // the newest glow of a pet; kNoSeat: mine while it has no seat

  IVisitRadio& radio_;  // mine from its start until the goodbye is out, a moment after the way home
  IVisitBoard& board_;
  bool open_ = false;
  bool drawn_ = false;
  bool met_ = false;       // the session of this visit runs
  bool toldLate_ = false;  // "staying up for friends" was said

  Party party_;
  PartyCard card_;  // of my own pet, now
  PartyCard told_;  // as the friends have it
  Supper supper_{party_};
  SupperShow supperShow_;
  Pals pals_;         // the day of the last paid supper
  KnownFriends known_;  // who has brought a keepsake
  bool pays_ = true;  // the console can switch the rewards off
  SupperPay pay_;     // what the supper on the screen has brought
  PartyRound round_{party_};
  RoundShow roundShow_;
  Play game_;

  RadioRequest request_;
  PartyLobby lobby_;
  PartyPatience patience_;
  LeaveBox leaveBox_;
  KeyGuard guard_;
  NewsLine news_;
  PartyMoves moves_;
  PartyPage page_;  // what is on the screen, and what its keys mean
};

}  // namespace pet
