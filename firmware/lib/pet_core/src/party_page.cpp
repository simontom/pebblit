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
}

PartyPage leafPage(const Leaf& leaf, uint8_t index) {
  if (leaf.otherVersion) return message(T::OtherTime, T::NeedsVersion, kNoText, T::KeyNext);
  PartyPage page = leaf.full ? message(T::SetByFriend, T::LeafFull, kNoText, T::KeyNext)
                             : message(T::SetByFriend, T::HereOf, T::KeyJoin, T::KeyNext);
  describe(page, leaf, index);
  return page;
}

// Another leaf than mine that has room; nullptr: there is none.
const Leaf* leafWithRoom(const Party& party, uint8_t& index) {
  for (index = 0; const Leaf* leaf = party.leaves().at(index); ++index)
    if (!leaf->full && !leaf->otherVersion && leaf->table != party.table().head.table) return leaf;
  return nullptr;
}

PartyPage lonelyHostPage(const Party& party) {
  PartyPage page;
  uint8_t index = 0;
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

PartyPage joiningPage(const Party& party) {
  PartyPage page = message(T::Reaching, kNoText, kNoText);
  friendName(party.hostCard(), page.name);
  return page;
}

PartyPage tablePage(uint32_t now, const Party& party) {
  if (party.hosting() && party.alone()) return lonelyHostPage(party);
  PartyPage page;
  page.strip = T::AtTheLeaf;
  page.n = party.hereCount();
  const bool free = page.n > 1 && party.table().phase == PartyPhase::Gather;  // no supper and no game is on
  if (party.hosting()) {
    setKeys(page, T::KeyWave, free ? T::KeySupper : kNoText, free ? T::KeyPlay : T::KeyGlow);
  } else {
    setKeys(page, T::KeyWave, free ? T::KeyGlow : kNoText, free ? T::KeyPlay : T::KeyGlow);
    if (now % (kHereMs + kHoldHomeMs) >= kHereMs) page.strip = T::HoldHome;
  }
  return page;
}

}  // namespace

uint8_t PartyLobby::chosen(const LeafList& leaves) {
  if (leaves.size() == 0) own_ = false;
  if (own_) return leaves.size();
  for (uint8_t i = 0; const Leaf* leaf = leaves.at(i); ++i)
    if (leaf->table == table_ && leaf->host == host_) return i;
  choose(leaves, 0);
  return 0;
}

void PartyLobby::choose(const LeafList& leaves, uint8_t index) {
  const Leaf* leaf = leaves.at(index);
  own_ = leaf == nullptr && leaves.size() > 0;
  table_ = leaf ? leaf->table : 0;
  host_ = leaf ? leaf->host : 0;
}

void PartyLobby::next(const LeafList& leaves) {
  const uint8_t index = chosen(leaves);
  choose(leaves, index < leaves.size() ? uint8_t(index + 1) : uint8_t(0));
}

PartyPage PartyLobby::nobodyPage(uint32_t now, const Party& party) const {
  if (party.leafNear(now)) return message(T::LeafNear, T::OneMoment, T::KeySetLeaf);
  if (elapsed(now, since_) < kListenMs) return message(T::Listening, kNoText, T::KeySetLeaf);
  return message(T::NoLeafYet, T::SetOne, T::KeySetLeaf);
}

PartyPage PartyLobby::lookingPage(uint32_t now, const Party& party) {
  const LeafList& leaves = party.leaves();
  if (leaves.size() == 0) return nobodyPage(now, party);
  const uint8_t index = chosen(leaves);
  const Leaf* leaf = leaves.at(index);
  return leaf ? leafPage(*leaf, index) : message(T::OrOwnLeaf, kNoText, T::KeySetLeaf, T::KeyNext);
}

PartyPage PartyLobby::page(uint32_t now, RadioState radio, const Party& party) {
  if (radio != RadioState::Ready) return radioPage(radio);
  switch (party.state()) {
    case PartyState::Off:
    case PartyState::Looking: return lookingPage(now, party);
    case PartyState::Joining: return joiningPage(party);
    default: return tablePage(now, party);
  }
}

}  // namespace pet
