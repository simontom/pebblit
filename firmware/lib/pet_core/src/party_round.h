// A round of a game that the friends around a leaf play at the same time, each on its own board (Feature 7): who
// asks for it, who plays, when it starts, and what all of them have together. The rules are the sections "How it plays"
// and "Round rules" of docs/superpowers/FEATURE7_FRIEND_VISITS_SPEC.md. Pure C++17. It knows no game but its number,
// its seed and the scores, so a screen or a script can drive it:
//
//   round.step(now);                                          // each loop, after Party::step()
//   if (round.takeStart(game, seed, startMs, slowDance)) ...  // start that game now
//   round.report(score, RoundState::Playing, false);          // while it runs, and pressed(now) with each press
//   round.report(score, RoundState::Done, best);              // once, at its end; Left: it was left before that
#pragma once
#include <cstdint>

#include "party.h"
#include "pet.h"

namespace pet {

constexpr uint32_t kProposalMs = 5000;  // a Play! that no host took up is forgotten
constexpr uint32_t kOfferMs = 15000;    // the time to answer
constexpr uint32_t kCountdownMs = 3000;
constexpr uint32_t kCancelMs = 500;  // a new host cancels no start that is closer: some would not hear of it in time
constexpr uint32_t kRoundMs = 90000;  // the others wait no longer for a player
constexpr uint32_t kResultsMs = 8000;
constexpr uint32_t kLateMs = 5000;   // whoever hears of the start later than this only watches
constexpr uint32_t kOnTimeMs = 250;  // up to here the game starts at the time of all, else at its own
constexpr uint32_t kRestMs = 30000;  // without a press: games that wait for one end as if left

// A seat in the round of the table.
struct RoundSeat {
  bool plays = false;                   // one of the players, also when it is gone by now
  RoundState state = RoundState::None;  // None: it has not answered
  uint8_t score = 0;
  bool best = false;
};

class PartyRound {
 public:
  explicit PartyRound(Party& party) : party_(&party) {}

  void step(uint32_t now);

  // The keys. false: nothing happened, because it is not the time for it.
  void choosing(bool open);  // the list of games is on the screen: a supper that starts by itself waits a while
  bool mayPropose() const;
  bool somebodyFree() const;  // besides me: alone there is no round
  bool propose(uint32_t now, Game game);  // when the host takes it up I am a player: this was my Play!
  bool asking() const { return party_->live().proposal != 0; }  // the host has not taken it up yet
  bool asked() const;                     // the offer of a friend waits for my answer
  bool answer(bool play);
  bool again(uint32_t now);  // the same game once more, while the results are shown

  // My own game.
  bool takeStart(Game& game, uint32_t& seed, uint32_t& startMs, bool& slowDance);  // true once per accepted round
  bool takeTooLate();  // once: I wanted to play, and they do it without me
  void pressed(uint32_t now) { pressedAt_ = now; }
  bool rested(uint32_t now) const;                          // without a press for too long: end the game as if left
  void report(uint8_t score, RoundState state, bool best);  // Watch: my pet is too sleepy after all

  // What a screen shows. The game, who asked for it and who sits there are in Party.
  bool rulesMatch() const;      // false: "games need an update"
  uint8_t commonGames() const;  // that everybody here can play, bit int(Game)
  RoundSeat of(uint8_t seat) const;
  bool playing() const { return party_->live().roundState() == RoundState::Playing; }  // my own game runs
  bool missesCard() const;   // my game ends when the card with its points is up already, or gone
  bool mineOnTable() const;  // the round of my game has not been cleared away yet: its points are there to be seen
  bool waitsFor(uint8_t seat) const;  // the offer waits for its answer
  bool busy(uint8_t seat) const;  // still plays while the others have gone on: nobody asks it or waits for it
  uint16_t goal() const;
  uint16_t total() const;
  uint8_t secondsLeft(uint32_t now) const;  // of the phase, rounded up

 private:
  // A number alone is not enough: a new host may be behind and use one again.
  struct RoundId {
    uint8_t round = 0;
    uint32_t seed = 0;
    Game game = Game::Leaves;
    bool operator==(const RoundId& o) const { return round == o.round && seed == o.seed && game == o.game; }
  };

  const TableFrame& table() const { return party_->table(); }
  bool isHere(uint8_t seat) const;
  bool isThere(uint8_t seat) const;  // here or in the mist
  const PartyLive* liveOf(uint8_t seat) const;  // nullptr: nobody there. My own is newer than what the host says
  void ask(uint32_t now, Game game);
  RoundId thisRound() const;
  bool invited(uint8_t seat) const;  // the offer on the table asks that pet, whether it has answered or not
  void forgetRound();
  void say(RoundState state);

  void followTable();
  void followProposal(uint32_t now);
  void followStart(uint32_t now);

  void takeOver(uint32_t now);
  void hostStep(uint32_t now);
  void takeUpProposal(uint32_t now);
  bool everyoneAnswered() const;
  void closeOffer(uint32_t now);
  uint8_t stillIn() const;

  Party* party_;
  uint32_t table_ = 0;  // the leaf I sit at, 0: none

  bool kept_ = false;   // I was its host at the last step

  uint32_t proposedAt_ = 0;
  PartyPhase proposedIn_ = PartyPhase::Gather;
  RoundId mine_;     // I have answered it
  RoundId started_;  // the last one that I played: nothing starts it twice

  bool due_ = false;      // my game may start
  bool tooLate_ = false;  // they do not wait for it
  uint32_t startMs_ = 0;
  uint32_t pressedAt_ = 0;
};

}  // namespace pet
