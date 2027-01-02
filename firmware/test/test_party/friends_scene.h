// A visit on a board without pictures: what a tester with a serial console and three keys gets to read. The visit is
// the real one; the board, its radio and its games are not. The friends say that they play, but never end a game: a
// round takes its whole 90 s.
#pragma once
#include <unity.h>

#include <algorithm>
#include <cstdio>
#include <cstring>
#include <iterator>
#include <optional>

#include "../pet_test_helpers.h"
#include "party_command.h"
#include "friend_visit.h"

namespace scene {

using namespace pet;
using T = PartyText;

constexpr uint32_t kLoopMs = 20;
constexpr uint8_t kRev = 7;  // the rules of the games, on every board

inline const char* nameOf(T what) {
  static char text[kStripChars + 1];
  partyText(what, {}, text, sizeof(text));
  return text;
}

// Reads the keys and presses the one with this label, again and again until that counts. `tick`: one loop of the board.
template <class Tick>
void pressKey(FriendVisit& visit, const uint32_t& now, T label, Tick tick) {
  for (int loops = 0; loops < 100; ++loops, tick()) {
    const PartyText(&keys)[3] = visit.page().keys;
    const int at = int(std::find(keys, keys + 3, label) - keys);
    if (at == 3 || !visit.key(now, Button(at), Press::Down)) continue;
    if (Button(at) == Button::Mid) visit.key(now, Button::Mid, Press::Short);
    return;
  }
  TEST_FAIL_MESSAGE(nameOf(label));
}

class Radio final : public IVisitRadio {
 public:
  explicit Radio(uint32_t seed) : seed_(seed) {}
  bool start() override {
    on_ = pretend != PartyVerb::RadioBusy;
    state = pretend == PartyVerb::RadioFail ? RadioState::Failed : slow ? RadioState::Starting : RadioState::Ready;
    return on_;
  }
  bool on() const override { return on_; }
  RadioState poll(uint32_t) override { return state; }
  void stop() override { on_ = false; }
  PartyIdentity comeOut(uint32_t now) override {
    const PartyIdentity me = {{2, 0, 0, 0, 0, 99}, 0x500 + now, seed_};
    if (crowd) crowd->open(now, me.mac);
    return me;
  }
  void deliver(uint32_t now, Party& party) override {
    if (!crowd) return;
    crowd->step(now);
    AirFrame frame;
    takeFrames(now, party, frame, [this, now](AirFrame& next) { return crowd->receive(now, next); });
  }
  void send(const uint8_t* data, size_t len) override {
    ++sent;
    if (crowd) crowd->air().send(data, len);
  }

  std::optional<PartyCrowd> crowd;
  PartyVerb pretend = PartyVerb::RadioOk;
  bool slow = false;  // it stays with Starting until the test changes `state`
  RadioState state = RadioState::Ready;
  uint32_t sent = 0;

 private:
  uint32_t seed_;
  bool on_ = false;
};

struct Board final : IVisitBoard {
  enum class Screen : uint8_t { Home, Leaf, Game };

  Board() { th::freshPet(own); }
  Pet& pet() override { return own; }
  uint32_t epoch() const override { return clock; }
  void petChanged() override { ++changes; }
  void savePet() override { ++saves; }
  void loadPals(Pals& out) override { out = stored; }
  bool storePals(const Pals& pals) override {
    if (storeWorks) stored = pals;
    return storeWorks;
  }

  void loadKnown(KnownFriends& out) override { out = known; }
  bool storeKnown(const KnownFriends& now) override {
    if (storeWorks) known = now;
    return storeWorks;
  }

  bool leafShown() const override { return screen == Screen::Leaf; }
  bool gameShown(Game game) const override { return screen == Screen::Game && game == mine.game; }
  void showLeaf(uint32_t) override { screen = Screen::Leaf; }
  void showHome(uint32_t, const char* words) override {
    screen = Screen::Home;
    ++waysHome;
    std::snprintf(goodbye, sizeof(goodbye), "%s", words);
  }
  void letGoOfKeys() override { ++letGo; }

  void startGame(const MyGame& start) override {
    mine = start;
    screen = Screen::Game;
  }
  uint8_t pointsSoFar(Game) const override { return points; }
  void gameOver() override { ++gamesOver; }

  Pet own;
  Pals stored;
  KnownFriends known;
  uint32_t clock = th::kStart;
  Screen screen = Screen::Home;
  MyGame mine;
  uint8_t points = 0;
  char goodbye[kBoxChars + 1] = "";  // until somebody has read it
  bool storeWorks = true;
  int changes = 0, saves = 0, gamesOver = 0, waysHome = 0, letGo = 0;  // how often it was asked for that
};

enum class Place : uint8_t { Strip = 1, Box = 2, Key = 4, Card = 8, Toast = 16 };

class FriendsScene {
 public:
  explicit FriendsScene(uint32_t seed) : radio(seed), seed_(seed) {}

  // One line of the table: a console command, `btn`, `wait <s>` for the patience of the tester, `tap <s>` when it
  // presses in my own game meanwhile, `game <points>` when that ends, or `best <points>` when that was a new best.
  void say(const char* line) {
    unsigned number = 0;
    PetState& pet = board.own.s;
    if (std::sscanf(line, "wait %u", &number) == 1) return run(number * 1000);
    if (std::sscanf(line, "tap %u", &number) == 1) return tap(number);
    if (std::sscanf(line, "set full %u", &number) == 1) pet.full = uint8_t(number);
    else if (std::sscanf(line, "set joy %u", &number) == 1) pet.joy = uint8_t(number);
    else if (std::sscanf(line, "set energy %u", &number) == 1) pet.energy = uint8_t(number);
    else if (std::sscanf(line, "time %u", &number) == 1) board.clock = number;
    else if (std::sscanf(line, "game %u", &number) == 1) endGame(uint8_t(number), false);
    else if (std::sscanf(line, "best %u", &number) == 1) endGame(uint8_t(number), true);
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
    for (const uint32_t since = now; now - since < ms;) tick();
  }
  void press(T label) {
    pressKey(visit, now, label, [this] { tick(); });
    read();  // the board may draw before the next loop
  }
  void hold() {  // MIDDLE
    for (int loops = 0; loops < 100; ++loops, tick()) {
      if (!visit.key(now, Button::Mid, Press::Down)) continue;
      visit.key(now, Button::Mid, Press::Long);
      return read();
    }
    TEST_FAIL_MESSAGE("no press counts");
  }
  // Has this text been on the screen so far? With any name or number in it.
  bool shown(T what) const { return shown_[unsigned(what)] != 0; }
  bool shownIn(Place place, T what) const { return (shown_[unsigned(what)] & uint8_t(place)) != 0; }
  bool cardNamedGain() const { return cardNamedGain_; }  // on its line, `+8 joy  +3 dew`
  void forgetShown() {
    std::fill(std::begin(shown_), std::end(shown_), uint8_t(0));
    cardNamedGain_ = false;
  }

  uint32_t now = 0xFFFFD000u;
  Radio radio;
  Board board;
  FriendVisit visit{radio, board};

 private:
  void tick() {
    now += kLoopMs;
    visit.step(now);
    if (board.goodbye[0] != '\0') readGoodbye();
    read();
    if (board.leafShown()) visit.drawn();
  }

  // --- the screen
  void note(Place place, T what) {
    if (what != kNoText) shown_[unsigned(what)] |= uint8_t(place);
  }
  void note(Place place, const ShownLine& line) {
    TEST_ASSERT_TRUE_MESSAGE(line.what == kNoText || line.text[0] != '\0', "a text without letters");
    note(place, line.what);
  }
  void read() {
    if (!board.leafShown()) return;
    const VisitWords words = visit.words(now);
    for (const ShownLine& key : words.keys) note(Place::Key, key);
    for (const ShownLine& line : words.box) note(Place::Box, line);
    note(Place::Strip, words.strip);
    for (const ShownLine* line : {&words.together, &words.cardLine}) note(Place::Card, *line);
    if (words.cardLine.what == kNoText && words.cardLine.text[0] != '\0') cardNamedGain_ = true;
    if (visit.screen() != PartyScreen::Round) return;
    RoundRow rows[kPartyMax];
    const int n = visit.roundShow().rows(visit.party(), visit.round(), rows);
    for (int i = 0; i < n; ++i) note(Place::Card, rows[i].what);
  }
  // Which text is this toast? Only its letters reach the board.
  void readGoodbye() {
    for (T what : {T::Bye, T::ByeWithJoy, T::ByeWithDew, T::CalmRiver, T::DriftsOn, T::WifiStillBusy,
                   T::RadioFailed}) {
      char text[kBoxChars + 1];
      const unsigned gain = what == T::ByeWithDew ? rules::kSupperDew : rules::kSupperJoy;
      partyText(what, {"", "", gain, 0}, text, sizeof(text));
      if (std::strcmp(text, board.goodbye) != 0) continue;
      note(Place::Toast, what);
      board.goodbye[0] = '\0';
      return;
    }
    TEST_FAIL_MESSAGE(board.goodbye);
  }

  // --- the console, the keys and my own game
  void party(const char* line) {
    const PartyCommand command = readPartyCommand(line);
    TEST_ASSERT_TRUE_MESSAGE(command.verb != PartyVerb::Unknown, line);
    const char* answer = visit.run(now, command, radio.crowd ? &*radio.crowd : nullptr);
    if (answer != nullptr) return TEST_ASSERT_EQUAL_STRING_MESSAGE("ok", answer, line);
    switch (command.verb) {
      case PartyVerb::Sim:
        radio.crowd.emplace(uint8_t(command.value), command.lossPercent, seed_);
        radio.crowd->setGamesRev(kRev);
        break;
      case PartyVerb::Open: visit.open(now, kRev); break;
      case PartyVerb::Leave: board.screen = Board::Screen::Home; break;
      case PartyVerb::RadioBusy:
      case PartyVerb::RadioFail:
      case PartyVerb::RadioOk: radio.pretend = command.verb; break;
      case PartyVerb::PayOff: visit.setPays(false); break;
      default: TEST_FAIL_MESSAGE(line);
    }
  }
  void button(const char* which) {
    if (std::strcmp(which, "m long") == 0) return hold();
    const T label = visit.page().keys[*which == 'l' ? 0 : *which == 'm' ? 1 : 2];
    TEST_ASSERT_TRUE_MESSAGE(label != kNoText, "an empty key");
    press(label);
  }
  void tap(unsigned seconds) {
    for (unsigned i = 0; i < seconds; ++i) {
      if (visit.playing()) visit.gameKey(now);
      run(1000);
    }
  }
  void endGame(uint8_t points, bool best) {
    TEST_ASSERT_TRUE_MESSAGE(visit.playing(), "no game runs");
    visit.gameEnded(now, points, best);
  }

  uint32_t seed_;
  uint8_t shown_[kPartyTexts] = {};  // the places where it stood
  bool cardNamedGain_ = false;
};

}  // namespace scene
