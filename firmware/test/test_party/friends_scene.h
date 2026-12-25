// The Friends scene without its pictures: what a tester with a serial console and three keys gets to read. It drives
// the same pure code as scene_party.cpp, scene_supper.cpp and party_games.cpp, in the same order. No test builds
// those files: stepSession(), stepSupper(), stepRound(), endGame(), goHome(), preparePage(), read() and press() are
// copies, so change both together.
#pragma once
#include <unity.h>

#include <cstdio>
#include <cstring>
#include <optional>

#include "../pet_test_helpers.h"
#include "party_command.h"
#include "party_life.h"
#include "party_moves.h"
#include "party_page.h"
#include "round_show.h"
#include "supper_pay.h"
#include "supper_show.h"

namespace scene {

using namespace pet;
using T = PartyText;

constexpr uint32_t kLoopMs = 20;

class FriendsScene {
 public:
  explicit FriendsScene(uint32_t seed) : seed_(seed) { th::freshPet(pet_); }

  // One line of the table: a console command, `btn`, `wait <s>` for the patience of the tester, `tap <s>` when it
  // presses in my own game meanwhile, or `game <points>` when that ends.
  void say(const char* line) {
    unsigned number = 0;
    if (std::sscanf(line, "wait %u", &number) == 1) return run(number * 1000);
    if (std::sscanf(line, "tap %u", &number) == 1) return tap(number);
    if (std::sscanf(line, "set full %u", &number) == 1) pet_.s.full = uint8_t(number);
    else if (std::sscanf(line, "set joy %u", &number) == 1) pet_.s.joy = uint8_t(number);
    else if (std::sscanf(line, "set energy %u", &number) == 1) pet_.s.energy = uint8_t(number);
    else if (std::sscanf(line, "time %u", &number) == 1) epoch_ = number;
    else if (std::sscanf(line, "game %u", &number) == 1) endGame(uint8_t(number));
    else if (std::strncmp(line, "btn ", 4) == 0) button(line + 4);
    else party(line);
    run(100);
  }
  // Several lines, with `;` between them.
  void play(const char* lines) {
    char line[80];
    while (*lines != '\0') {
      const size_t length = std::strcspn(lines, ";");
      std::snprintf(line, sizeof(line), "%.*s", int(length), lines);
      say(line);
      lines += length;
      lines += std::strspn(lines, "; ");
    }
  }
  void run(uint32_t ms) {
    for (const uint32_t since = now_; now_ - since < ms;) tick();
  }
  // Has this text been on the screen so far? With any name or number in it.
  bool shown(T what) const { return shown_[unsigned(what)]; }
  bool cardNamedGain() const { return cardNamedGain_; }  // on its line, `+8 joy  +3 dew`

 private:
  struct Air final : IPartyAir {
    explicit Air(std::optional<PartyCrowd>& friends) : crowd(&friends) {}
    void send(const uint8_t* data, size_t len) override {
      if (crowd->has_value()) (*crowd)->air().send(data, len);
    }
    std::optional<PartyCrowd>* crowd;
  };

  // --- the loop
  void tick() {
    now_ += kLoopMs;
    if (open_ && !got_ && request_.ask(now_) && radio_ != PartyVerb::RadioBusy) {
      got_ = true;
      request_.got();
    }
    if (radioState() == RadioState::Ready) stepSession();
    if (!open_) return;
    if (!round_.playing()) {  // else my game is on the screen
      preparePage();
      read();
    }
    const T home = patience_.step(now_, radioState(), player_);
    if (home != kNoText) goHome(home);
  }
  RadioState radioState() const {
    if (!got_) return request_.state();
    return radio_ == PartyVerb::RadioFail ? RadioState::Failed : RadioState::Ready;
  }
  void stepSession() {
    if (!met_) {
      met_ = true;
      const PartyIdentity me = {{2, 0, 0, 0, 0, 99}, 0x500 + now_, seed_};
      if (crowd_) crowd_->open(now_, me.mac);
      player_.open(now_, me, cardFor(pet_, 0x7F));
      lobby_.open(now_);
    }
    if (crowd_) {
      crowd_->step(now_);
      AirFrame frame;
      takeFrames(now_, player_, frame, [this](AirFrame& next) { return crowd_->receive(now_, next); });
    }
    player_.step(now_);
    stepRound();
    stepSupper();
  }
  void stepRound() {
    round_.step(now_);
    Game game;
    uint32_t seed, startMs;
    bool slowDance;
    if (open_ && round_.takeStart(game, seed, startMs, slowDance)) round_.report(0, RoundState::Playing, false);
    if (round_.rested(now_)) {
      round_.report(0, RoundState::Left, false);
      roundShow_.iLeft();
      news_.say(T::Rested);
    }
    roundShow_.step(now_, player_, round_);
  }
  void tap(unsigned seconds) {
    for (unsigned i = 0; i < seconds; ++i) {
      round_.pressed(now_);
      run(1000);
    }
  }
  void endGame(uint8_t points) {
    TEST_ASSERT_TRUE_MESSAGE(round_.playing(), "no game runs");
    round_.report(points, RoundState::Done, false);
    if (round_.missesCard()) news_.say(T::YouMade, points);
  }
  SupperGain stepSupper() {
    const bool fed = fedToday(pet_, pals_);
    supper_.setFedToday(fed);
    supper_.step(now_);
    if (!supper_.settled()) pay_ = {false, fed, {}};
    SupperGain gain;
    if (supper_.takeSettlement()) {
      pay_ = paySupper(pet_, pals_, paying_ ? [](const Pals&) { return true; } : [](const Pals&) { return false; });
      gain = pay_.gain;
    }
    show_.step(now_, player_, supper_);
    const bool cardSaysIt = !round_.playing() && cardLine() == CardLine::Gain;
    const bool told = !open_ || cardSaysIt;
    if (!told) news_.say(gain);
    return gain;
  }
  void goHome(T words) {
    open_ = got_ = met_ = false;
    player_.leave(now_);
    const SupperGain gain = stepSupper();
    char line[kBoxChars + 1];
    goodbyeLine(words, gain, line, sizeof(line));
    if (line[0] != '\0') noteLine(line);
    while (player_.state() != PartyState::Off) player_.step(now_ += kLoopMs);
  }

  // --- the screen
  void preparePage() {
    if (show_.on()) page_ = show_.page(player_, supper_);
    else if (roundShow_.on()) page_ = roundShow_.page(now_, player_, round_);
    else page_ = lobby_.page(now_, radioState(), player_);
    leaveBox_.cover(page_, player_);
    guard_.follow(now_, page_);
    if (!toldLate_ && player_.atLeaf() && pet_.inQuietHours(epoch_)) {
      toldLate_ = true;
      news_.say(T::StayingUp);
    }
    const T notice = roundShow_.takeNotice();
    if (notice != kNoText) news_.say(notice);
    news_.step(now_, player_, page_);
  }
  void read() {
    for (T key : page_.keys) note(key);
    const bool telling = show_.on() && show_.telling(now_);
    const bool newsInBox = news_.showing() && news_.aboutMyKnock();
    if (leaveBox_.open() || newsInBox || !(news_.showing() || telling)) note(page_.strip);
    if (leaveBox_.open() || !newsInBox) {
      note(page_.line1);
      note(page_.line2);
    }
    note(cardText(cardLine()));
    if (cardLine() == CardLine::Gain) cardNamedGain_ = true;
    if (leaveBox_.open() && news_.aboutMyKnock()) return;
    if (!show_.on() && roundShow_.cardUp()) readRows();
    char line[40] = "";
    if (news_.showing()) news_.text(line, sizeof(line));
    else if (telling) show_.text(now_, line, sizeof(line));
    if (line[0] != '\0') noteLine(line);
  }
  void readRows() {
    RoundRow rows[kPartyMax];
    for (int i = 0, n = roundShow_.rows(player_, round_, rows); i < n; ++i) note(rows[i].what);
  }
  CardLine cardLine() const { return show_.cardLine(now_, supper_, pay_, pet_.s.full < rules::kCallBelow); }
  void note(T what) {
    if (what != kNoText) shown_[unsigned(what)] = true;
  }
  // Which text is this line? The news keep that to themselves.
  void noteLine(const char* line) {
    for (T what : {T::Joins, T::WavesGoodbye, T::MistHides, T::IsBack, T::LostSight, T::GrewUp, T::KeepsLeaf,
                   T::YouKeepLeaf, T::StayingUp, T::LeafFull, T::NoAnswer, T::Feeds, T::RiverServes, T::FavouriteDish,
                   T::BerryTreat, T::TeaFor, T::SupperJoy, T::SupperDew, T::Bye, T::ByeWithJoy, T::ByeWithDew,
                   T::CalmRiver, T::DriftsOn, T::WifiStillBusy, T::RadioFailed, T::MaybeLater, T::TooSleepy,
                   T::GamesUpdate, T::YouMade, T::OneMoment, T::Rested}) {
      const bool dew = what == T::SupperDew || what == T::ByeWithDew;
      for (const char* a : kNames) {
        for (const char* b : kNames) {
          char text[40];
          partyText(what, {a, b, dew ? rules::kSupperDew : rules::kSupperJoy, 0}, text, sizeof(text));
          if (std::strcmp(text, line) == 0) return note(what);
        }
      }
    }
    TEST_FAIL_MESSAGE(line);
  }

  // --- the console and the keys
  void party(const char* line) {
    const PartyCommand command = readPartyCommand(line);
    TEST_ASSERT_TRUE_MESSAGE(command.verb != PartyVerb::Unknown, line);
    if (standsForKey(command.verb)) pressed();
    const char* answer =
        runPartyCommand(now_, command, {player_, supper_, round_, crowd_ ? &*crowd_ : nullptr, page_.leaf, fit()});
    if (answer != nullptr) return TEST_ASSERT_EQUAL_STRING_MESSAGE("ok", answer, line);
    switch (command.verb) {
      case PartyVerb::Sim: crowd_.emplace(uint8_t(command.value), command.lossPercent, seed_); break;
      case PartyVerb::Open:
        open_ = true;
        roundShow_ = RoundShow();
        request_ = RadioRequest(now_);
        lobby_ = PartyLobby(now_);
        patience_ = PartyPatience(now_);
        break;
      case PartyVerb::RadioBusy:
      case PartyVerb::RadioFail:
      case PartyVerb::RadioOk: radio_ = command.verb; break;
      case PartyVerb::PayOff: paying_ = false; break;
      default: TEST_FAIL_MESSAGE(line);
    }
  }
  bool fit() const { return pet_.canPlay() == Reaction::Ok; }
  void pressed() {
    patience_.pressed(now_);
    supper_.pressed(now_);
  }
  void button(const char* which) {
    pressed();
    while (!guard_.open(now_)) tick();  // new labels
    if (std::strcmp(which, "m long") == 0) {
      TEST_ASSERT_TRUE_MESSAGE(leaveBox_.ask(player_), which);
      return;
    }
    const T key = page_.keys[*which == 'l' ? 0 : *which == 'm' ? 1 : 2];
    TEST_ASSERT_TRUE_MESSAGE(key != kNoText, "an empty key");
    press(key);
  }
  void press(T key) {
    news_.keyActs();
    if (roundShow_.press(now_, key, player_, round_, fit())) return;
    switch (key) {
      case T::KeyNext: guard_.chose(lobby_.next(player_.leaves())); break;
      case T::KeyHome: goHome(T::Bye); break;
      case T::KeySupper: supper_.start(now_); break;
      case T::KeyCracker: supper_.bring(now_, Dish::Cracker); break;
      case T::KeyDrop: supper_.bring(now_, Dish::Raindrop); break;
      case T::KeyBerry: supper_.bring(now_, Dish::Berry); break;
      case T::KeyServe: supper_.serve(now_, show_.picked()); break;
      case T::KeyOk: show_.closeCard(); break;
      default: TEST_FAIL_MESSAGE("the table needs no such key");
    }
  }

  static constexpr const char* kNames[] = {"MOSS",     "FERN", "WWWWWWWW", "PIP", "REED", "HAZEL", "TARN",
                                           "Pebbling", "Pebblit"};  // my own pet has no name

  uint32_t seed_, now_ = 0xFFFFD000u, epoch_ = th::kStart;
  Pet pet_;
  Pals pals_;
  std::optional<PartyCrowd> crowd_;
  Air air_{crowd_};
  Party player_{air_};
  PartyRound round_{player_};
  Supper supper_{player_};
  RoundShow roundShow_;
  SupperShow show_;
  SupperPay pay_;
  RadioRequest request_;
  PartyLobby lobby_;
  PartyPatience patience_;
  KeyGuard guard_;
  LeaveBox leaveBox_;
  NewsLine news_;
  PartyPage page_;
  PartyVerb radio_ = PartyVerb::RadioOk;
  bool open_ = false, got_ = false, met_ = false, toldLate_ = false, paying_ = true;
  bool shown_[kPartyTexts] = {};
  bool cardNamedGain_ = false;
};

}  // namespace scene
