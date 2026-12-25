// What the player reads and may press when friends play a game together (Feature 7): the list of games, the invitation,
// the countdown and the result card. The table "How it plays" of docs/superpowers/FEATURE7_FRIEND_VISITS_SPEC.md. The
// rules of a round are in party_round.h. Pure C++17.
#pragma once
#include <cstdint>

#include "party.h"
#include "party_page.h"
#include "party_round.h"

namespace pet {

// One player on the result card.
struct RoundRow {
  uint8_t seat = 0;
  PartyText what = kNoText;  // `...`, `rested` or `in the mist`; kNoText: its score
  uint8_t score = 0;
  bool best = false;
};

class RoundShow {
 public:
  void step(uint32_t now, const Party& party, PartyRound& round);  // each loop, after PartyRound::step()

  // false: the leaf is on the screen, with its own page, or my own game.
  bool on() const { return view_ != View::Leaf; }
  // While on(). On the card line1 is what all have together, and line2 the verdict() once there is one.
  PartyPage page(uint32_t now, const Party& party, const PartyRound& round) const;
  // Does what a key of page() says, and Play at the leaf. false: not one of its keys. `fit`: my pet can play now.
  bool press(uint32_t now, PartyText key, const Party& party, PartyRound& round, bool fit);
  PartyText takeNotice();  // a short message for the strip, once: too sleepy, games need an update, maybe later,
                          // next game is yours

  bool listOpen() const { return view_ == View::List; }
  void closeList(PartyRound& round);  // also with a held MIDDLE
  uint8_t games() const { return games_; }  // those on the list, bit int(Game)
  Game marked() const { return marked_; }

  bool cardUp() const { return view_ == View::Card; }
  int rows(const Party& party, const PartyRound& round, RoundRow (&out)[kPartyMax]) const;  // in table order
  PartyText verdict(const PartyRound& round) const;  // `what a team!`, `a lovely round!`; kNoText: not over yet

  void iLeft() { closed_ = true; }  // I left my game: back to the leaf, not to the card

 private:
  static constexpr uint8_t kLongest = kCountdownMs / 1000;
  enum class View : uint8_t { Leaf, List, Asking, Asked, Waiting, Countdown, Card };

  View viewOf(const Party& party, const PartyRound& round) const;
  void look(const Party& party, PartyRound& round);
  void tellTheEnd(const Party& party, PartyRound& round);
  void noteSeats(const Party& party);
  void openList(const Party& party, PartyRound& round, bool fit);
  void move(int step);
  bool pressInList(uint32_t now, PartyText key, PartyRound& round, bool fit);
  bool pressAsked(PartyText key, PartyRound& round, bool fit);
  bool pressOnCard(uint32_t now, PartyText key, PartyRound& round, bool fit);
  PartyText rowText(const Party& party, const PartyRound& round, uint8_t seat) const;

  View view_ = View::Leaf;
  uint8_t games_ = 0;
  Game marked_ = Game::Leaves;
  uint32_t jumps_ = 0;  // of the mark, by itself: somebody here cannot play that game
  uint8_t round_ = 0;  // the last one that was on the table
  uint32_t seed_ = 0;
  // To its start. A guest knows it to a few milliseconds, and a new host may know it a little better: this never grows.
  uint8_t seconds_ = kLongest;
  bool over_ = false;    // its results are on the table
  bool closed_ = false;  // the card of this round
  bool hoping_ = false;  // I asked, or was asked, and it is not decided yet
  SeatState seats_[kPartyMax] = {};  // at the last step
  uint8_t wentHome_ = 0;             // Held seats of pets that said goodbye, one bit per seat
  PartyText notice_ = kNoText;
};

// For the strip during a game: a short name and the score, so that all players fit side by side.
constexpr size_t kChipChars = 12;
void chipText(const char* name, uint8_t score, int players, char* out, size_t cap);

}  // namespace pet
