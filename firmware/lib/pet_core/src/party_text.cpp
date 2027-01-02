#include "party_text.h"

#include <cstdio>
#include <cstring>

namespace pet {
namespace {

struct Entry {
  PartyText what;
  TextPlace place;
  const char* text;  // {a} {b}: words, {n} {m}: numbers
};

constexpr TextPlace kStrip = TextPlace::Strip, kBox = TextPlace::Box, kKey = TextPlace::Key;
using T = PartyText;

constexpr Entry kTexts[] = {
    {T::WifiBusy, kBox, "WiFi busy, one moment"},
    {T::WifiStillBusy, kBox, "WiFi is still busy"},
    {T::RadioFailed, kBox, "the radio did not start"},
    {T::TryAgain, kBox, "please try again"},
    {T::Listening, kBox, "listening..."},
    {T::NoLeafYet, kBox, "no leaf out yet"},
    {T::SetOne, kBox, "set one, friends can join"},
    {T::LeafNear, kBox, "a leaf is near..."},
    {T::OneMoment, kBox, "one moment"},
    {T::SetByFriend, kBox, "{a} set a leaf"},
    {T::HereOf, kBox, "{n} of {m} here"},
    {T::OrOwnLeaf, kBox, "or set your own leaf"},
    {T::LeafFull, kBox, "the leaf is full"},
    {T::OtherTime, kBox, "a leaf from another time"},
    {T::NeedsVersion, kBox, "needs the same version"},
    {T::Reaching, kBox, "reaching {a}..."},
    {T::NoAnswer, kBox, "no answer from {a}"},

    {T::LeafIsSet, kStrip, "your leaf is set"},
    {T::HowToJoin, kBox, "friends: Menu > Friends"},
    {T::OtherLeaf, kStrip, "{a} has a leaf too"},
    {T::AtTheLeaf, kStrip, "{n} at the leaf"},
    {T::HoldHome, kStrip, "hold MIDDLE: home"},
    {T::StayingUp, kStrip, "staying up for friends"},

    {T::Joins, kStrip, "{a} joins the leaf!"},
    {T::WavesGoodbye, kStrip, "{a} waves goodbye"},
    {T::MistHides, kStrip, "mist hides {a}"},
    {T::IsBack, kStrip, "{a} is back!"},
    {T::LostSight, kBox, "lost sight of {a}"},
    {T::GrewUp, kStrip, "{a} grew up!"},
    {T::KeepsLeaf, kStrip, "{a} keeps the leaf"},
    {T::YouKeepLeaf, kStrip, "you keep the leaf now"},

    {T::Hello, kStrip, "a supper for {n}!"},
    {T::Bring, kStrip, "what will you bring?"},
    {T::LookAlike, kStrip, "great minds pick alike!"},
    {T::LookTwo, kStrip, "two kinds of treat!"},
    {T::LookThree, kStrip, "a bit of everything!"},
    {T::Serve, kStrip, "serve your friends!"},
    {T::Feeds, kStrip, "{a} feeds {b}!"},
    {T::RiverServes, kStrip, "the river serves {a}"},
    {T::FavouriteDish, kStrip, "{a}: a favourite!"},
    {T::BerryTreat, kStrip, "{a}: ooh, a berry!"},
    {T::TeaFor, kStrip, "tea for {a}"},
    {T::Thanks, kStrip, "how to say thank you?"},
    {T::Finale, kStrip, "thank you, river!"},
    {T::CardTitle, kStrip, "one leaf, {n} stones"},
    {T::CardAlone, kStrip, "one leaf, one stone"},
    {T::LovelyEvening, kBox, "what a lovely evening"},
    {T::HappyAgain, kBox, "happy all over again"},
    {T::NextIsYours, kBox, "next supper is yours"},
    {T::StillHungry, kBox, "still a little hungry"},
    {T::SupperJoy, kStrip, "+{n} joy from the supper"},
    {T::SupperDew, kStrip, "+{n} dew from the supper"},
    {T::NewFriend, kStrip, "new friend: {a}!"},

    {T::LeaveAsk, kBox, "leave the leaf?"},
    {T::Bye, kBox, "bye for now!"},
    {T::ByeWithJoy, kBox, "+{n} joy, bye for now!"},
    {T::ByeWithDew, kBox, "+{n} dew, bye for now!"},
    {T::CalmRiver, kBox, "a calm river today"},
    {T::DriftsOn, kBox, "the leaf drifts on"},

    {T::AskingFriends, kBox, "asking friends..."},
    {T::Invitation, kBox, "{a}: {b}?"},
    {T::WaitingFor, kBox, "waiting for {a}"},
    {T::MaybeLater, kBox, "maybe later"},
    {T::GameStarts, kBox, "{b} in {n}"},
    {T::TooSleepy, kBox, "too sleepy - will watch"},
    {T::GamesUpdate, kBox, "games need an update"},
    {T::Together, kBox, "together {n} {b}"},
    {T::WhatATeam, kBox, "what a team!"},
    {T::LovelyRound, kBox, "a lovely round!"},
    {T::StillPlaying, kBox, "..."},
    {T::Rested, kBox, "rested"},
    {T::InTheMist, kBox, "in the mist"},
    {T::YouMade, kStrip, "you made {n}!"},
    {T::YouMadeBest, kStrip, "you made {n}! new best!"},
    {T::NextGame, kStrip, "next game is yours"},

    {T::KeyBack, kKey, "Back"},
    {T::KeyRetry, kKey, "Retry"},
    {T::KeySetLeaf, kKey, "Set leaf"},
    {T::KeyJoin, kKey, "Join"},
    {T::KeyNext, kKey, "Next"},
    {T::KeyHome, kKey, "Home"},
    {T::KeyStay, kKey, "Stay"},
    {T::KeyWave, kKey, "Wave"},
    {T::KeyGlow, kKey, "Glow"},
    {T::KeySupper, kKey, "Supper"},
    {T::KeyPlay, kKey, "Play"},
    {T::KeyCracker, kKey, "Cracker"},
    {T::KeyDrop, kKey, "Drop"},
    {T::KeyBerry, kKey, "Berry"},
    {T::KeyLeft, kKey, "<"},
    {T::KeyServe, kKey, "Serve"},
    {T::KeyRight, kKey, ">"},
    {T::KeySplash, kKey, "Splash"},
    {T::KeyHop, kKey, "Hop"},
    {T::KeyOk, kKey, "OK"},
    {T::KeyUp, kKey, "Up"},
    {T::KeyDown, kKey, "Down"},
    {T::KeyWatch, kKey, "Watch"},
    {T::KeyPlayToo, kKey, "Play!"},
    {T::KeyAgain, kKey, "Again"},
    {T::KeyLeaf, kKey, "Leaf"},
};

constexpr bool inOrder() {
  for (unsigned i = 0; i < sizeof(kTexts) / sizeof(kTexts[0]); ++i)
    if (unsigned(kTexts[i].what) != i) return false;
  return true;
}
static_assert(sizeof(kTexts) / sizeof(kTexts[0]) == kPartyTexts && inOrder(), "one line per PartyText, in its order");

// Appends to a buffer and cuts what does not fit.
class Line {
 public:
  Line(char* out, size_t cap) : out_(out), cap_(cap) {
    if (cap_) out_[0] = '\0';
  }
  void add(char letter) {
    if (used_ + 1 >= cap_) return;
    out_[used_++] = letter;
    out_[used_] = '\0';
  }
  void add(const char* words) {
    while (*words) add(*words++);
  }
  void add(unsigned number) {
    char digits[11];
    std::snprintf(digits, sizeof(digits), "%u", number);
    add(digits);
  }

 private:
  char* out_;
  size_t cap_, used_ = 0;
};

void addArg(Line& line, char which, const TextArgs& args) {
  switch (which) {
    case 'a': line.add(args.a); break;
    case 'b': line.add(args.b); break;
    case 'n': line.add(args.n); break;
    default: line.add(args.m); break;
  }
}

}  // namespace

TextPlace placeOf(PartyText what) { return kTexts[unsigned(what)].place; }

void partyText(PartyText what, const TextArgs& args, char* out, size_t cap) {
  Line line(out, cap);
  for (const char* p = kTexts[unsigned(what)].text; *p; ++p) {
    if (*p == '{') {
      addArg(line, p[1], args);
      p += 2;  // to the closing bracket
    } else {
      line.add(*p);
    }
  }
}

void friendName(const PartyCard& card, char out[kCardNameLen + 1]) {
  const char* form = stageName(card.stage);
  const char* name = card.name[0] ? card.name : std::strlen(form) <= kCardNameLen ? form : "a friend";
  Line(out, kCardNameLen + 1).add(name);
}

void ownName(const PartyCard& card, char out[kCardNameLen + 1]) {
  Line(out, kCardNameLen + 1).add(card.name[0] ? card.name : "Pebblit");
}

void gainLine(const SupperGain& gain, char* out, size_t cap) {
  Line line(out, cap);
  if (gain.joy) {
    line.add('+');
    line.add(unsigned(gain.joy));
    line.add(" joy");
  }
  if (gain.joy && gain.dew) line.add("  ");
  if (gain.dew) {
    line.add('+');
    line.add(unsigned(gain.dew));
    line.add(" dew");
  }
}

void goodbyeLine(PartyText words, const SupperGain& gain, char* out, size_t cap) {
  TextArgs args;
  args.n = gain.joy ? gain.joy : gain.dew;
  if (args.n != 0) words = gain.joy ? PartyText::ByeWithJoy : PartyText::ByeWithDew;
  if (cap != 0) out[0] = '\0';
  if (words != kNoText) partyText(words, args, out, cap);
}

PartyText lookText(uint8_t kindsOfDish) {
  if (kindsOfDish >= 3) return PartyText::LookThree;
  return kindsOfDish == 2 ? PartyText::LookTwo : PartyText::LookAlike;
}

const char* unitName(Game game, unsigned count) {
  static const char* const kUnits[] = {"leaves", "glows", "lifts", "steps", "drips", "skips", "crossings"};
  static const char* const kOne[] = {"leaf", "glow", "lift", "step", "drip", "skip", "crossing"};
  static_assert(sizeof(kUnits) / sizeof(kUnits[0]) == kGameCount, "a unit per game");
  static_assert(sizeof(kOne) / sizeof(kOne[0]) == kGameCount, "a unit per game");
  if (uint8_t(game) >= kGameCount) return "";
  return (count == 1 ? kOne : kUnits)[uint8_t(game)];
}

}  // namespace pet
