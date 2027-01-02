#include "party_life.h"

#include <algorithm>
#include <cstdio>
#include <cstring>
#include <iterator>

namespace pet {
namespace {

constexpr uint32_t kAskMs = 250, kAskForMs = 25000;          // for the radio
constexpr uint32_t kSettleMs = 400;                         // new labels
constexpr uint32_t kNobodyMs = 60000, kNoGuestMs = 180000;  // nothing heard; nobody came to my leaf
constexpr uint32_t kDriftMs = 300000;                       // no press
constexpr uint32_t kNewsMs = 2500, kKnockNewsMs = 2000;

PartyText wordsFor(PartyEventKind kind) {
  switch (kind) {
    case PartyEventKind::Joined: return PartyText::Joins;
    case PartyEventKind::Left: return PartyText::WavesGoodbye;
    case PartyEventKind::Mist: return PartyText::MistHides;
    case PartyEventKind::Back: return PartyText::IsBack;
    case PartyEventKind::Grew: return PartyText::GrewUp;
    case PartyEventKind::NewHost: return PartyText::KeepsLeaf;
    case PartyEventKind::YouHost: return PartyText::YouKeepLeaf;
    case PartyEventKind::LeafFull: return PartyText::LeafFull;
    case PartyEventKind::NoAnswer: return PartyText::NoAnswer;
    default: return PartyText::LostSight;
  }
}

void nameOf(const PartyEvent& event, char out[kCardNameLen + 1]) {
  PartyCard card;
  std::memcpy(card.name, event.name, sizeof(card.name));
  card.stage = event.stage;
  friendName(card, out);
}

}  // namespace

bool RadioRequest::ask(uint32_t now) {
  if (elapsed(now, since_) >= kAskForMs) gaveUp_ = true;
  if (got_ || gaveUp_ || !timeReached(now, askAt_)) return false;
  askAt_ = now + kAskMs;
  asked_ = true;
  return true;
}

RadioState RadioRequest::state() const {
  if (got_ || !asked_) return RadioState::Starting;
  return gaveUp_ ? RadioState::StillBusy : RadioState::Busy;
}

bool KeyGuard::follow(uint32_t now, const PartyPage& page) {
  open_ = open(now);
  const bool same = page.key == leaf_ && page.about == about_ && std::memcmp(page.keys, keys_, sizeof(keys_)) == 0;
  if (following_ && same) return false;
  following_ = true;
  leaf_ = page.key;
  about_ = page.about;
  std::memcpy(keys_, page.keys, sizeof(keys_));
  changedAt_ = now;
  open_ = false;
  early_ = 0;
  return true;
}

bool KeyGuard::open(uint32_t now) const {
  return following_ && (open_ || elapsed(now, changedAt_) >= kSettleMs);
}

bool KeyGuard::takes(uint32_t now, Button button, bool down) {
  const uint8_t bit = uint8_t(1u << unsigned(button));
  const bool early = !down && (early_ & bit) != 0;
  early_ = uint8_t(early_ & ~bit);
  if (open(now)) return !early;
  if (down) early_ = uint8_t(early_ | bit);
  return false;
}

PartyText PartyPatience::step(uint32_t now, RadioState radio, const Party& party) {
  const bool deaf = radio != RadioState::Ready;
  const bool looking = party.state() <= PartyState::Looking;
  const bool company = looking ? party.leaves().size() > 0 || party.leafNear(now) : !party.hosting() || !party.alone();
  if (company || deaf || party.hosting() != hosting_) companyAt_ = now;
  hosting_ = party.hosting();
  if (elapsed(now, pressedAt_) >= kDriftMs) return PartyText::DriftsOn;
  if (deaf && elapsed(now, pressedAt_) >= kNobodyMs) {
    return radio == RadioState::Failed ? PartyText::RadioFailed : PartyText::WifiStillBusy;
  }
  const uint32_t aloneMs = elapsed(now, companyAt_);
  if (looking) return aloneMs >= kNobodyMs && elapsed(now, pressedAt_) >= kNobodyMs ? PartyText::CalmRiver : kNoText;
  return aloneMs >= kNoGuestMs ? PartyText::CalmRiver : kNoText;
}

HomeNews nextHomeNews(const HomeView& view, bool grew, bool found) {
  if (view.reading) return HomeNews::None;
  if (grew && !view.visiting && !view.dormant) return HomeNews::Growth;
  return found && view.onHome ? HomeNews::Find : HomeNews::None;
}

void NewsLine::wait(const Own& news) {
  Own* const last = std::end(own_) - 1;
  *std::find_if(own_, last, [&news](const Own& o) { return o.what == kNoText || o.what == news.what; }) = news;
}

void NewsLine::say(PartyText own, uint8_t number) { wait({own, number, ""}); }

void NewsLine::sayAbout(PartyText own, const char* name) {
  Own news = {own, 0, ""};
  std::snprintf(news.name, sizeof(news.name), "%s", name);
  wait(news);
}

void NewsLine::say(const SupperGain& gain) {
  if (gain.joy != 0) say(PartyText::SupperJoy, gain.joy);
  else if (gain.dew != 0) say(PartyText::SupperDew, gain.dew);
}

void NewsLine::step(uint32_t now, Party& party, const PartyPage& page) {
  if (!showing() || elapsed(now, since_) >= (knock_ ? kKnockNewsMs : kNewsMs)) takeNext(now, party);
  const bool aboutLeaf = page.leaf != kNoLeaf || page.key != LeafKey{};
  const bool saidThere = page.line2 == what_;  // "the leaf is full"
  if (knock_ && ((aboutLeaf && page.key != leaf_) || saidThere)) what_ = kNoText;
}

void NewsLine::keyActs() {
  if (knock_) what_ = kNoText;
}

void NewsLine::takeNext(uint32_t now, Party& party) {
  since_ = now;
  what_ = own_[0].what;
  number_ = own_[0].number;
  std::copy(std::begin(own_[0].name), std::end(own_[0].name), name_);
  *std::move(own_ + 1, std::end(own_), own_) = {};
  knock_ = false;
  PartyEvent event;
  if (showing() || !party.pollEvent(event)) return;
  what_ = wordsFor(event.kind);
  nameOf(event, name_);
  knock_ = event.kind >= PartyEventKind::LeafFull;
  leaf_ = event.leaf;
}

PartyText NewsLine::text(char* out, size_t cap) const {
  partyText(what_, {name_, "", number_, 0}, out, cap);
  return what_;
}

}  // namespace pet
