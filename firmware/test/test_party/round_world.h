// Game rounds of several boards on one bad link. Each player says yes, no or nothing, and its game takes a while.
// Whatever goes wrong: no board plays a round twice, or one that its player has not accepted, and each player can read
// and press what fits the round.
#pragma once
#include <unity.h>

#include <algorithm>
#include <iterator>
#include <optional>

#include "party_round.h"
#include "party_world.h"
#include "round_show.h"

namespace world {

enum class Habit : uint8_t { Plays, Watches, Silent };  // Silent: the player has walked away
constexpr uint8_t kAllGames = 0x7F;
constexpr uint32_t kLongestGameMs = 12000;

class Rounds {
 public:
  explicit Rounds(World& w) : w_(&w) {
    for (uint8_t i = 0; i < kAirBoards; ++i) begin(i);
  }

  struct Player {
    std::optional<PartyRound> round;
    RoundShow show;
    Habit habit = Habit::Plays;
    uint32_t awayUntil = 0;
    bool plays = false;        // its game runs
    uint32_t endsAt = 0;       // on the clock of the world, like all times here
    uint32_t startsAt = 0;     // the start that its last game was given
    uint32_t yes = 0;          // the seed of the last round that it accepted
    uint32_t starts = 0, done = 0;
    uint32_t cards = 0;   // loops with a card on the screen
    uint8_t seconds = 3;  // of the countdown on the screen
    uint8_t score = 0;
    uint32_t seeds[40] = {};  // of the games that it has started
  };

  PartyRound& round(uint8_t i) { return *player[i].round; }
  Party& party(uint8_t i) { return w_->party[i]; }
  bool awake(uint8_t i) const { return w_->time >= player[i].awayUntil; }

  void tick() {
    w_->tick();
    for (uint8_t i = 0; i < kAirBoards; ++i) {
      if (awake(i)) step(i);
    }
  }
  void run(uint32_t ms) {
    for (const uint32_t end = w_->time + ms; w_->time < end;) tick();
  }
  // Until `board` is in that phase.
  void until(uint8_t board, PartyPhase phase, uint32_t limitMs, const char* what) {
    for (const uint32_t end = w_->time + limitMs; w_->time < end;) {
      if (party(board).table().phase == phase) return;
      tick();
    }
    TEST_ASSERT_TRUE_MESSAGE(party(board).table().phase == phase, w_->label(what));
  }
  void ask(uint8_t board, Game game) {
    for (const uint32_t end = w_->time + 20000; w_->time < end; tick()) {
      if (awake(board) && askOnce(board, game)) return;
    }
    TEST_FAIL_MESSAGE(w_->label("cannot ask for a game"));
  }

  void stall(uint8_t i, uint32_t ms) {
    w_->stall(i, ms);
    player[i].awayUntil = w_->time + ms;
  }
  void unplug(uint8_t i) {
    w_->unplug(i);
    player[i].awayUntil = kForever;
    player[i].plays = false;
  }
  void plugIn(uint8_t i) {
    w_->plugIn(i);
    player[i].awayUntil = 0;
    player[i].plays = false;
    begin(i);
  }

  Player player[kAirBoards];

 private:
  void begin(uint8_t i) {
    PartyCard card = bench::cardOf(uint8_t(i + 1));
    card.games = kAllGames;
    party(i).setCard(card);
    party(i).setGamesRev(1);
    player[i].round.emplace(party(i));
    player[i].show = {};
  }
  bool press(uint8_t i, PartyText key) {
    return player[i].show.press(w_->now(i), key, party(i), round(i), true);
  }
  // Through the list of games.
  bool askOnce(uint8_t i, Game game) {
    if (!round(i).mayPropose()) return false;
    const RoundShow& show = player[i].show;
    press(i, PartyText::KeyPlay);
    TEST_ASSERT_TRUE_MESSAGE(show.listOpen(), w_->label("no list of games"));
    for (int k = 0; k < kGameCount && show.marked() != game; ++k) press(i, PartyText::KeyDown);
    if (show.marked() != game) return false;
    press(i, PartyText::KeyPlay);
    TEST_ASSERT_FALSE_MESSAGE(show.listOpen(), w_->label("the list stays open"));
    return round(i).asking();
  }

  void step(uint8_t i) {
    Player& p = player[i];
    const uint32_t now = w_->now(i);
    round(i).step(now);
    p.show.step(now, party(i), round(i));
    look(i);
    const bool answers = p.habit != Habit::Silent && round(i).asked() && w_->rng.below(25) == 0;
    if (answers) press(i, p.habit == Habit::Plays ? PartyText::KeyPlayToo : PartyText::KeyWatch);
    if (party(i).live().roundState() == RoundState::Ready) p.yes = party(i).table().seed;
    Game game = Game::Leaves;
    uint32_t seed = 0, at = 0;
    bool slowDance = false;
    if (round(i).takeStart(game, seed, at, slowDance)) start(i, seed, w_->time - (now - at));
    if (p.plays) play(i);
  }
  // What the player reads fits the round.
  void look(uint8_t i) {
    const RoundShow& show = player[i].show;
    const PartyPage page = show.page(w_->now(i), party(i), round(i));
    const bool offered = page.keys[1] == PartyText::KeyPlayToo;
    TEST_ASSERT_TRUE_MESSAGE(offered == round(i).asked(), w_->label("Play! on the wrong page"));
    TEST_ASSERT_TRUE_MESSAGE(show.listOpen() == party(i).live().choosing(), w_->label("the list and its bit"));
    TEST_ASSERT_FALSE_MESSAGE(show.on() && round(i).playing(), w_->label("a page over my own game"));
    const uint8_t before = player[i].seconds;
    const bool counting = page.line1 == PartyText::GameStarts;
    player[i].seconds = counting ? page.n : uint8_t(3);
    TEST_ASSERT_TRUE_MESSAGE(!counting || (page.n >= 1 && page.n <= before), w_->label("seconds"));
    if (!show.cardUp()) return;
    RoundRow rows[kPartyMax];
    uint16_t points = 0;
    for (int k = show.rows(party(i), round(i), rows); k-- > 0;) points = uint16_t(points + rows[k].score);
    TEST_ASSERT_EQUAL_UINT16_MESSAGE(round(i).total(), points, w_->label("the rows and their sum"));
    ++player[i].cards;
  }
  void start(uint8_t i, uint32_t seed, uint32_t at) {
    Player& p = player[i];
    TEST_ASSERT_TRUE_MESSAGE(p.habit == Habit::Plays, w_->label("starts without a yes"));
    TEST_ASSERT_EQUAL_UINT32_MESSAGE(p.yes, seed, w_->label("starts another round than it accepted"));
    const uint32_t* const end = std::cend(p.seeds);
    TEST_ASSERT_TRUE_MESSAGE(std::find(std::cbegin(p.seeds), end, seed) == end, w_->label("starts a round twice"));
    p.seeds[p.starts++ % std::size(p.seeds)] = seed;
    p.plays = true;
    p.startsAt = at;
    p.score = 0;
    p.endsAt = w_->time + 1000 + w_->rng.below(kLongestGameMs - 1000);
  }
  void play(uint8_t i) {
    Player& p = player[i];
    if (w_->time >= p.endsAt) {
      const bool left = w_->rng.below(5) == 0;
      round(i).report(p.score, left ? RoundState::Left : RoundState::Done, false);
      if (left) p.show.iLeft();
      else ++p.done;
      p.plays = false;
    } else if (w_->rng.below(40) == 0 && p.score < 50) {
      round(i).report(++p.score, RoundState::Playing, false);
    }
  }

  World* w_;
};

}  // namespace world
