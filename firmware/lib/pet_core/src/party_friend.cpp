#include "party_friend.h"

#include <algorithm>
#include <cstring>
#include <iterator>

#include "name_rules.h"

namespace pet {
namespace {

// Places in a frame, as the spec gives them.
constexpr size_t kVersionAt = 3, kTypeAt = 4, kTableRulesAt = 31, kSeatRulesAt = 23;
constexpr uint8_t kTypeTable = 1;
constexpr uint8_t kOtherVersion = kWireVersion + 1;

constexpr uint8_t kAllGames = (1u << kGameCount) - 1u;
constexpr uint64_t kScriptStream = 0x5C1D;  // its own luck, not that of its session

}  // namespace

PartyCard friendCard(uint8_t which) {
  struct Who {
    const char* name;
    Stage stage;
    Food favourite;
    Pet::MotifStep motif[kMotifSteps];
  };
  static constexpr Who kFriends[] = {
      {"MOSS", Stage::Cobble, Food::Cracker, {{0, 3}, {2, 2}, {0, 2}, {1, 4}, {3, 3}}},
      {"FERN", Stage::Child, Food::Raindrop, {{1, 2}, {1, 2}, {3, 5}, {0, 2}, {1, 3}}},
      {"WWWWWWWW", Stage::Puddingstone, Food::Cracker, {{3, 4}, {2, 4}, {1, 2}, {2, 2}, {0, 5}}},
  };
  const Who& who = kFriends[std::min<size_t>(which, std::size(kFriends) - 1)];
  PartyCard card;
  std::copy(who.name, who.name + std::strlen(who.name), card.name);
  card.stage = who.stage;
  card.favourite = who.favourite;
  std::copy(std::begin(who.motif), std::end(who.motif), card.motif);
  card.games = kAllGames;
  return card;
}

// --- its board

void PartyFriend::open(uint32_t now, const PartyIdentity& me, const PartyCard& card) {
  me_ = me;
  card_ = card;
  rng_ = Pcg32(me.seed, kScriptStream);
  party_.open(now, me_, card_);
}

void PartyFriend::leave(uint32_t now) { party_.leave(now); }

void PartyFriend::back(uint32_t now) {
  me_.nonce = rng_.next() | 1u;  // never 0
  me_.seed = rng_.next();        // or the session would draw the numbers of the last visit again
  party_.open(now, me_, card_);
}

void PartyFriend::mute(uint32_t now, uint32_t ms) {
  muted_ = true;
  mutedUntil_ = now + ms;
}

void PartyFriend::setCard(const PartyCard& card) {
  card_ = card;
  party_.setCard(card_);
}

void PartyFriend::setStage(Stage stage) {
  card_.stage = stage;
  party_.setCard(card_);
}

void PartyFriend::setName(const char* name) {
  char* end = card_.name;
  for (; *name != '\0' && end < card_.name + kCardNameLen; ++name) {
    if (nameCharOk(*name)) *end++ = *name;
  }
  std::fill(end, std::end(card_.name), '\0');
  party_.setCard(card_);
}

void PartyFriend::setSick(bool sick) {
  card_.sick = sick;
  party_.setCard(card_);
}

void PartyFriend::send(const uint8_t* data, size_t len) {
  if (muted_ || len <= kTypeAt || len > kFrameMax) return;
  uint8_t bytes[kFrameMax];
  std::memcpy(bytes, data, len);
  if (oldVersion_) bytes[kVersionAt] = kOtherVersion;
  if (otherRules_) ++bytes[bytes[kTypeAt] == kTypeTable ? kTableRulesAt : kSeatRulesAt];
  air_->send(bytes, len);
}

void PartyFriend::onFrame(uint32_t now, uint32_t rxMs, const uint8_t mac[6], int8_t rssi, const uint8_t* data,
                          size_t len) {
  if (muted_) return;
  if (!oldVersion_ || len <= kVersionAt || len > kFrameMax) return party_.onFrame(now, rxMs, mac, rssi, data, len);
  uint8_t bytes[kFrameMax];
  std::memcpy(bytes, data, len);
  bytes[kVersionAt] = data[kVersionAt] == kOtherVersion ? kWireVersion : kOtherVersion;
  party_.onFrame(now, rxMs, mac, rssi, bytes, len);
}

// --- its player

void PartyFriend::step(uint32_t now) {
  if (muted_ && timeReached(now, mutedUntil_)) muted_ = false;
  party_.step(now);
  round_.step(now);
  supper_.step(now);
  if (supper_.takeSettlement()) supper_.setFedToday(true);
  const TableFrame& t = party_.table();
  const Scene scene = {party_.state(), t.phase, t.course, party_.hereCount()};
  if (scene.state != scene_.state || scene.phase != scene_.phase || scene.course != scene_.course ||
      scene.pets != scene_.pets) {
    scene_ = scene;
    sceneAt_ = now;
    think(now);
  }
  if (!timeReached(now, actAt_)) return;
  think(now);
  act(now);
}

void PartyFriend::think(uint32_t now) { actAt_ = now + kThinkMinMs + rng_.below(kThinkMaxMs - kThinkMinMs + 1); }

void PartyFriend::act(uint32_t now) {
  if (scene_.state == PartyState::Looking) return lookForLeaf(now);
  if (scene_.state != PartyState::Hosting && scene_.state != PartyState::Seated) return;  // at home, or on its way
  if (round_.playing()) return;  // its hands are busy
  switch (scene_.phase) {
    case PartyPhase::Gather: return gather(now);
    case PartyPhase::Supper: return dine(now);
    case PartyPhase::Offer: round_.answer(playsAlong_); return;
    default: return;  // it plays, or looks at the result
  }
}

bool PartyFriend::joinLeaf(uint32_t now) {
  for (uint8_t i = 0; i < party_.leaves().size(); ++i) {
    if (party_.join(now, i)) return true;
  }
  return false;
}

void PartyFriend::lookForLeaf(uint32_t now) {
  if (joinLeaf(now)) return;
  if ((setsLeaf_ || oldVersion_) && elapsed(now, sceneAt_) >= kFriendLeafMs) party_.setLeaf(now);
}

void PartyFriend::gather(uint32_t now) {
  if (scene_.pets == 1 && joinLeaf(now)) return;  // somebody else has set a leaf too
  const bool hungry = !party_.live().fedToday();
  if (hungry && elapsed(now, sceneAt_) >= kFriendSupperMs && supper_.start(now)) return;
  greet();
}

void PartyFriend::dine(uint32_t now) {
  switch (scene_.course) {
    case Course::Bring: supper_.bring(now, Dish(1 + rng_.below(3))); break;
    case Course::Serve: supper_.serve(now, supper_.nextUnserved(party_.mySeat())); break;
    case Course::Thanks: supper_.thank(now, ThankYou(1 + rng_.below(3))); break;
    default: break;
  }
}

// Now and then it waves or glows.
void PartyFriend::greet() {
  PartyLive& live = party_.live();
  const uint32_t mood = rng_.below(4);
  if (mood == 0) live.setWave(uint8_t(live.wave() + 1));
  if (mood == 1) live.setGlow(uint8_t(live.glow() + 1));
}

}  // namespace pet
