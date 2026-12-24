#include "party_life.h"

#include <cstring>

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

bool KeyGuard::follow(uint32_t now, const PartyText (&keys)[3]) {
  if (elapsed(now, changedAt_) >= kSettleMs) open_ = true;
  if (std::memcmp(keys, keys_, sizeof(keys_)) == 0) return false;
  std::memcpy(keys_, keys, sizeof(keys_));
  changedAt_ = now;
  open_ = false;
  return true;
}

bool KeyGuard::open(uint32_t now) const { return open_ || elapsed(now, changedAt_) >= kSettleMs; }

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

void NewsLine::step(uint32_t now, Party& party) {
  if (showing() && elapsed(now, since_) < (knock_ ? kKnockNewsMs : kNewsMs)) return;
  since_ = now;
  what_ = own_;
  own_ = kNoText;
  knock_ = false;
  PartyEvent event;
  if (showing() || !party.pollEvent(event)) return;
  what_ = wordsFor(event.kind);
  nameOf(event, name_);
  knock_ = event.kind >= PartyEventKind::LeafFull;
}

void NewsLine::text(char* out, size_t cap) const { partyText(what_, {name_, "", 0, 0}, out, cap); }

}  // namespace pet
