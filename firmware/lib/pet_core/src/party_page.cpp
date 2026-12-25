#include "party_page.h"

namespace pet {
namespace {

using T = PartyText;

void setKeys(PartyPage& page, PartyText left, PartyText middle, PartyText right = kNoText) {
  page.keys[0] = left;
  page.keys[1] = middle;
  page.keys[2] = right;
}

PartyPage message(PartyText line1, PartyText line2, PartyText middle, PartyText right = kNoText) {
  PartyPage page;
  page.line1 = line1;
  page.line2 = line2;
  setKeys(page, T::KeyBack, middle, right);
  return page;
}

PartyPage radioPage(RadioState radio) {
  switch (radio) {
    case RadioState::Busy: return message(T::WifiBusy, kNoText, kNoText);
    case RadioState::StillBusy: return message(T::WifiStillBusy, T::TryAgain, T::KeyRetry);
    case RadioState::Failed: return message(T::RadioFailed, T::TryAgain, T::KeyRetry);
    default: return message(T::Listening, kNoText, kNoText);
  }
}

void describe(PartyPage& page, const Leaf& leaf, uint8_t index) {
  friendName(leaf.card, page.name);
  page.n = leaf.here;
  page.m = leaf.seats;
  page.leaf = index;
  page.key = leaf.key();
}

PartyPage leafPage(const Leaf& leaf, uint8_t index) {
  PartyPage page;
  if (leaf.otherVersion) page = message(T::OtherTime, T::NeedsVersion, kNoText, T::KeyNext);
  else if (leaf.full) page = message(T::SetByFriend, T::LeafFull, kNoText, T::KeyNext);
  else page = message(T::SetByFriend, T::HereOf, T::KeyJoin, T::KeyNext);
  describe(page, leaf, index);
  return page;
}

PartyPage joiningPage(const Party& party) {
  PartyPage page = message(T::Reaching, kNoText, kNoText);
  friendName(party.hostCard(), page.name);
  page.key = party.hostKey();
  return page;
}

PartyPage tablePage(uint32_t now, const Party& party) {
  PartyPage page;
  page.strip = T::AtTheLeaf;
  page.n = uint8_t(party.hereCount() + (party.mySeat() == kNoSeat ? 1 : 0));  // my pet stays while it knocks again
  // With a friend, a seat, and no supper or game under way.
  const bool free = party.hereCount() > 1 && party.mySeat() != kNoSeat && party.table().phase == PartyPhase::Gather;
  if (party.hosting()) {
    setKeys(page, T::KeyWave, free ? T::KeySupper : kNoText, free ? T::KeyPlay : T::KeyGlow);
  } else {
    setKeys(page, T::KeyWave, free ? T::KeyGlow : kNoText, free ? T::KeyPlay : T::KeyGlow);
    if (now % (kHereMs + kHoldHomeMs) >= kHereMs) page.strip = T::HoldHome;
  }
  return page;
}

}  // namespace

bool atLeaf(const Party& party) {
  return party.state() > PartyState::Joining && party.state() < PartyState::Parting;
}

bool LeaveBox::ask(const Party& party) {
  open_ = atLeaf(party);
  return open_;
}

void LeaveBox::cover(PartyPage& page, const Party& party) {
  if (!atLeaf(party)) open_ = false;
  if (!open_) return;
  page.line1 = T::LeaveAsk;
  page.line2 = kNoText;
  setKeys(page, T::KeyStay, T::KeyHome, T::KeyStay);
  page.leaf = kNoLeaf;
  page.key = {};
  page.about = 0;
}

uint8_t PartyLobby::chosen(const LeafList& leaves) {
  if (choice_ == Choice::Own) return leaves.size();
  for (uint8_t i = 0; choice_ == Choice::Listed && i < leaves.size(); ++i)
    if (leaves.at(i)->key() == picked_) return i;
  choice_ = Choice::First;
  return 0;
}

LeafKey PartyLobby::next(const LeafList& leaves) {
  const uint8_t index = uint8_t((chosen(leaves) + 1) % (leaves.size() + 1));
  const Leaf* leaf = leaves.at(index);
  choice_ = leaf ? Choice::Listed : Choice::Own;
  picked_ = leaf ? leaf->key() : LeafKey{};
  return picked_;
}

const Leaf* PartyLobby::leafWithRoom(const Party& party, uint8_t& index) {
  const Leaf* best = nullptr;
  for (uint8_t i = 0; const Leaf* leaf = party.leaves().at(i); ++i) {
    if (leaf->full || leaf->otherVersion || leaf->table == party.table().head.table) continue;
    if (best != nullptr && leaf->key() != offered_) continue;
    best = leaf;
    index = i;
  }
  if (best != nullptr) offered_ = best->key();
  return best;
}

PartyPage PartyLobby::nobodyPage(uint32_t now, const Party& party) const {
  if (party.leafNear(now)) return message(T::LeafNear, T::OneMoment, T::KeySetLeaf);
  if (elapsed(now, since_) < kListenMs) return message(T::Listening, kNoText, T::KeySetLeaf);
  return message(T::NoLeafYet, T::SetOne, T::KeySetLeaf);
}

PartyPage PartyLobby::lookingPage(uint32_t now, const Party& party) {
  const LeafList& leaves = party.leaves();
  if (leaves.size() == 0) {
    choice_ = Choice::First;
    return nobodyPage(now, party);
  }
  const uint8_t index = chosen(leaves);
  const Leaf* leaf = leaves.at(index);
  return leaf ? leafPage(*leaf, index) : message(T::OrOwnLeaf, kNoText, T::KeySetLeaf, T::KeyNext);
}

PartyPage PartyLobby::lonelyHostPage(const Party& party) {
  PartyPage page;
  uint8_t index = kNoLeaf;
  const Leaf* other = leafWithRoom(party, index);
  if (other == nullptr) {
    page.strip = T::LeafIsSet;
    page.line1 = T::HowToJoin;
    setKeys(page, T::KeyWave, T::KeyHome);
  } else {
    page.strip = T::OtherLeaf;
    page.line1 = T::HereOf;
    setKeys(page, T::KeyWave, T::KeyJoin);
    describe(page, *other, index);
  }
  return page;
}

PartyPage PartyLobby::page(uint32_t now, RadioState radio, const Party& party) {
  if (radio != RadioState::Ready) return radioPage(radio);
  switch (party.state()) {
    case PartyState::Off:
    case PartyState::Parting: return radioPage(RadioState::Starting);  // the goodbye of the last visit goes out first
    case PartyState::Looking: return lookingPage(now, party);
    case PartyState::Joining: return joiningPage(party);
    default: return party.hosting() && party.alone() ? lonelyHostPage(party) : tablePage(now, party);
  }
}

}  // namespace pet
