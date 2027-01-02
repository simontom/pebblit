#include "party_command.h"

#include <algorithm>
#include <cstdlib>
#include <cstring>

#include "name_rules.h"

namespace pet {
namespace {

using V = PartyVerb;

// --- reading

constexpr uint8_t kWordsMax = 6;
constexpr uint32_t kMuteMaxS = 600, kStageMax = kStageCount - 1;

struct Words {
  char word[kWordsMax][12] = {};  // what is longer is cut, and then it is no word of a command
  uint8_t count = 0;

  explicit Words(const char* line) {
    while (*(line += std::strspn(line, " ")) != '\0' && count < kWordsMax) {
      const size_t length = std::strcspn(line, " ");
      std::memcpy(word[count++], line, std::min(length, sizeof(word[0]) - 1));
      line += length;
    }
  }
  bool is(uint8_t index, const char* what) const { return index < count && std::strcmp(word[index], what) == 0; }
};

bool readNumber(const char* word, uint32_t min, uint32_t max, uint32_t& out) {
  if (*word == '\0' || word[std::strspn(word, "0123456789")] != '\0') return false;
  const unsigned long number = std::strtoul(word, nullptr, 10);
  if (number < min || number > max) return false;
  out = uint32_t(number);
  return true;
}

bool readName(const char* word, char out[kCardNameLen + 1]) {
  if (std::strcmp(word, "-") == 0) return true;
  if (*word == '\0' || !std::all_of(word, word + std::strlen(word), nameCharOk)) return false;
  std::memcpy(out, word, std::min<size_t>(std::strlen(word), kCardNameLen));
  return true;
}

struct Form {
  const char *first, *second;
  V verb;
};
constexpr Form kForms[] = {
    {"stat", "", V::Stat},           {"open", "", V::Open},           {"leave", "", V::Leave},
    {"set", "", V::SetLeaf},         {"join", "", V::Join},           {"supper", "", V::Supper},
    {"skip", "", V::Skip},           {"hostgone", "", V::HostGone},   {"sim", "off", V::SimOff},
    {"yes", "", V::Yes},             {"no", "", V::No},
    {"radio", "ok", V::RadioOk},     {"radio", "busy", V::RadioBusy}, {"radio", "fail", V::RadioFail},
    {"stamp", "clear", V::StampClear}, {"friends", "clear", V::FriendsClear},
    {"pay", "on", V::PayOn},         {"pay", "off", V::PayOff},
};
constexpr Form kFriendForms[] = {
    {"back", "", V::FriendBack}, {"leave", "", V::FriendLeave}, {"sick", "", V::FriendSick},
    {"grow", "", V::FriendGrow}, {"old", "", V::FriendOld},     {"rules", "", V::FriendRules},
    {"play", "", V::FriendPlay}, {"watch", "", V::FriendWatch},
};

// The words from `from` on are this form, and no more.
template <size_t N>
V findForm(const Form (&forms)[N], const Words& words, uint8_t from) {
  const uint8_t count = uint8_t(words.count - from);
  for (const Form& form : forms) {
    const bool two = form.second[0] != '\0';
    if (count == (two ? 2 : 1) && words.is(from, form.first) && (!two || words.is(uint8_t(from + 1), form.second)))
      return form.verb;
  }
  return V::Unknown;
}

// party sim <1-3> [loss %] [air]
void readSim(const Words& words, PartyCommand& c) {
  if (!readNumber(words.word[2], 1, kCrowdMax, c.value)) return;
  for (uint8_t i = 3; i < words.count; ++i) {
    uint32_t loss = 0;
    if (words.is(i, "air")) c.air = true;
    else if (readNumber(words.word[i], 0, 100, loss)) c.lossPercent = uint8_t(loss);
    else return;
  }
  c.verb = V::Sim;
}

void readTable(const Words& words, PartyCommand& c) {
  if (words.count != 3) return;
  c.full = words.is(2, "full");
  c.value = c.full ? 1 : words.is(2, "two") ? 2 : words.is(2, "four") ? 4 : 0;
  if (c.value > 0) c.verb = V::Table;
}

void readOffer(const Words& words, PartyCommand& c) {
  if (words.count == 3 && gameByKey(words.word[2], c.game)) c.verb = V::Offer;
}

// party skill <n> <0-100>
void readSkill(const Words& words, PartyCommand& c) {
  uint32_t who = 0;
  if (words.count != 4 || !readNumber(words.word[2], 1, kCrowdMax, who)) return;
  c.who = uint8_t(who);
  if (readNumber(words.word[3], 0, 100, c.value)) c.verb = V::FriendSkill;
}

// party friend <n> <what> [value]
void readFriend(const Words& words, PartyCommand& c) {
  uint32_t who = 0;
  if (words.count < 4 || !readNumber(words.word[2], 1, kCrowdMax, who)) return;
  c.who = uint8_t(who);
  const char* const value = words.word[4];
  if (words.count == 5) {
    if (words.is(3, "mute") && readNumber(value, 1, kMuteMaxS, c.value)) c.verb = V::FriendMute;
    if (words.is(3, "stage") && readNumber(value, 1, kStageMax, c.value)) c.verb = V::FriendStage;
    if (words.is(3, "name") && readName(value, c.name)) c.verb = V::FriendName;
    if (words.is(3, "offer") && gameByKey(value, c.game)) c.verb = V::FriendOffer;
  } else {
    c.verb = findForm(kFriendForms, words, 3);
  }
}

// --- doing

constexpr const char* kOk = "ok";
constexpr const char* kNotOpen = "party: Friends is not open yet (party open)";
constexpr const char* kTired = "party: your pet is too tired to play";

bool visiting(const Party& party) { return party.state() != PartyState::Off && party.state() != PartyState::Parting; }

Stage nextStage(Stage stage) {
  switch (stage) {
    case Stage::Dewstone: return Stage::Pebbling;
    case Stage::Pebbling: return Stage::Child;
    case Stage::Child: return Stage::Teen;
    case Stage::Teen: return Stage::Brightstone;
    default: return Stage::Elder;
  }
}

const char* join(uint32_t now, const PartyDesk& desk) {
  if (desk.player.join(now, desk.leaf)) return kOk;
  for (uint8_t i = 0; i < desk.player.leaves().size(); ++i) {
    if (desk.player.join(now, i)) return kOk;
  }
  return "party: there is no leaf to join";
}

const char* skip(uint32_t now, const PartyDesk& desk) {
  PartyFriend* const host = desk.crowd != nullptr ? desk.crowd->hostOf(desk.player) : nullptr;
  const bool guest = desk.player.mySeat() != kNoSeat && !desk.player.hosting();
  const bool skipped = guest ? host != nullptr && host->skip(now) : desk.supper.skip(now);
  return skipped ? kOk : "party: there is nothing to skip";
}

const char* offer(uint32_t now, Game game, const PartyDesk& desk) {
  if (!desk.fit) return kTired;
  return desk.round.propose(now, game) ? kOk : "party: nobody can play that with you now";
}

const char* answer(bool play, const PartyDesk& desk) {
  if (!desk.round.asked()) return "party: no friend asks you for a game";
  if (play && !desk.fit) return kTired;
  desk.round.answer(play);
  return kOk;
}

const char* runForPlayer(uint32_t now, const PartyCommand& command, const PartyDesk& desk) {
  if (!visiting(desk.player)) return kNotOpen;
  switch (command.verb) {
    case V::SetLeaf:
      if (desk.player.state() != PartyState::Looking) return "party: you are at a leaf already, or on the way to one";
      desk.player.setLeaf(now);
      return kOk;
    case V::Join: return join(now, desk);
    case V::Supper: return desk.supper.start(now) ? kOk : "party: only the host can start it, with a friend here";
    case V::Offer: return offer(now, command.game, desk);
    case V::Yes: return answer(true, desk);
    case V::No: return answer(false, desk);
    default: return skip(now, desk);
  }
}

const char* change(const PartyCommand& command, PartyFriend& f) {
  const Stage stage = f.card().stage;
  switch (command.verb) {
    case V::FriendSick: f.setSick(!f.card().sick); break;
    case V::FriendStage: f.setStage(Stage(command.value)); break;
    case V::FriendName: f.setName(command.name); break;
    case V::FriendOld: f.setOldVersion(!f.oldVersion()); break;
    case V::FriendRules: f.setOtherRules(!f.otherRules()); break;
    case V::FriendPlay: f.setPlaysAlong(true); break;
    case V::FriendWatch: f.setPlaysAlong(false); break;
    case V::FriendSkill: f.setSkill(uint8_t(command.value)); break;
    default:
      if (stage == Stage::Elder) return "party: an Elder is as old as it gets";
      f.setStage(nextStage(stage));
  }
  return kOk;
}

const char* runForFriend(uint32_t now, const PartyCommand& command, const PartyDesk& desk) {
  PartyFriend* const f = desk.crowd->who(command.who);
  if (f == nullptr) return "party: there is no such friend";
  if (command.verb > V::FriendMute) return change(command, *f);
  if (!visiting(desk.player)) return kNotOpen;
  if (command.verb == V::FriendBack) {
    if (visiting(f->party())) return "party: it is here already";
    f->back(now);
    return kOk;
  }
  if (!visiting(f->party())) return "party: it is at home";
  if (command.verb == V::FriendOffer) {
    return f->round().propose(now, command.game) ? kOk : "party: it cannot ask for that now";
  }
  if (command.verb == V::FriendLeave) f->leave(now);
  else f->mute(now, command.value * 1000);
  return kOk;
}

}  // namespace

const char* const kPartyUsage =
    "party open|set|join|supper|skip|leave|stat|hostgone | sim off|<1-3> [loss %] [air] | table full|two|four |"
    " offer <game>|yes|no | skill <n> <0-100> |"
    " radio busy|fail|ok | stamp clear | friends clear | pay on|off |"
    " friend <n> back|leave|mute <s>|sick|grow|stage <1-10>|name <letters or ->|old|rules|offer <game>|play|watch";

bool standsForKey(PartyVerb verb) { return verb >= V::SetLeaf && verb <= V::No; }

PartyCommand readPartyCommand(const char* line) {
  const Words words(line);
  PartyCommand command;
  if (words.count == 1) command.verb = V::Stat;
  else if (words.is(1, "table")) readTable(words, command);
  else if (words.is(1, "friend")) readFriend(words, command);
  else if (words.is(1, "sim") && !words.is(2, "off")) readSim(words, command);
  else if (words.is(1, "skill")) readSkill(words, command);
  else if (words.is(1, "offer")) readOffer(words, command);
  else command.verb = findForm(kForms, words, 1);
  return command;
}

const char* runPartyCommand(uint32_t now, const PartyCommand& command, const PartyDesk& desk) {
  const V verb = command.verb;
  if (verb >= V::SetLeaf && verb <= V::Skip) return runForPlayer(now, command, desk);
  const bool friends = verb >= V::FriendBack && verb <= V::FriendSkill;
  if (!friends && verb != V::Table && verb != V::HostGone) return nullptr;
  if (desk.crowd == nullptr) return "party: there are no virtual friends (party sim 2)";
  if (friends) return runForFriend(now, command, desk);
  if (!visiting(desk.player)) return kNotOpen;
  if (verb == V::HostGone) {
    return desk.crowd->hostGone(now, desk.player) ? kOk : "party: no friend keeps a leaf now";
  }
  desk.crowd->setLeaves(uint8_t(command.value), command.full);
  return kOk;
}

}  // namespace pet
