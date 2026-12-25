// Forms collection (schema 14): the adult forms raised on this board across lives, the game names, and
// what a graduated pet passes on to the next Dewstone.
#include <cstring>

#include "pet.h"

namespace pet {

int adultFormIndex(Stage st) {
  for (int i = 0; i < rules::kAdultFormCount; ++i)
    if (kAdultForms[i] == st) return i;
  return -1;
}

const char* formHint(int i) {
  static const char* const kHints[rules::kAdultFormCount] = {"balanced care", "lots of play",       "bedtimes",
                                                             "reading & visits", "treats",        "uneven care"};
  return i >= 0 && i < rules::kAdultFormCount ? kHints[i] : "";
}

// Journal lines read "<name> <form> <days>d"; a name may hold spaces (or be a form word), so the form
// is the second-last word. Lines that name a non-adult stage add nothing.
uint8_t formsInJournal(const char* past) {
  uint8_t mask = 0;
  if (!past) return 0;
  const char* line = past;
  while (*line) {
    const char* end = line;
    while (*end && *end != '\n') ++end;
    const char* w[3] = {nullptr, nullptr, nullptr};  // starts of the last three words seen
    size_t len[3] = {0, 0, 0};
    auto blank = [](char ch) { return ch == ' ' || ch == '\r' || ch == '\t'; };
    for (const char* p = line; p < end;) {
      while (p < end && blank(*p)) ++p;
      if (p >= end) break;
      const char* q = p;
      while (q < end && !blank(*q)) ++q;
      w[0] = w[1]; len[0] = len[1];
      w[1] = w[2]; len[1] = len[2];
      w[2] = p; len[2] = size_t(q - p);
      p = q;
    }
    if (w[0] && w[1]) {  // a name before the form word
      for (int i = 0; i < rules::kAdultFormCount; ++i) {
        const char* nm = stageName(kAdultForms[i]);
        if (std::strlen(nm) == len[1] && std::strncmp(nm, w[1], len[1]) == 0) mask |= uint8_t(1u << i);
      }
    }
    line = *end ? end + 1 : end;
  }
  return mask;
}

const char* gameName(Game g) {
  static const char* const kNames[] = {"Three Leaves", "Echo Glow",  "Pebble Lift",  "River Dance",
                                       "Drip Catch",   "Stone Skip", "Lamb Crossing"};
  static_assert(sizeof(kNames) / sizeof(kNames[0]) == kGameCount, "a name per game");
  return uint8_t(g) < kGameCount ? kNames[uint8_t(g)] : "?";
}

uint8_t gamesFor(Stage st) {
  constexpr uint8_t kAll = (1u << kGameCount) - 1u;
  return st == Stage::Pebbling ? uint8_t(kAll & ~(1u << uint8_t(Game::Echo))) : kAll;
}

bool gameByKey(const char* key, Game& game) {
  static const char* const kKeys[] = {"leaves", "echo", "lift", "dance", "drip", "skip", "lamb"};
  static_assert(sizeof(kKeys) / sizeof(kKeys[0]) == kGameCount, "a key per game");
  for (uint8_t i = 0; i < kGameCount; ++i) {
    if (std::strcmp(key, kKeys[i]) != 0) continue;
    game = Game(i);
    return true;
  }
  return false;
}

bool Pet::raiseForm(Stage form) {
  int i = adultFormIndex(form);
  if (i < 0 || ((s.formsRaised >> i) & 1u)) return false;
  s.formsRaised = uint8_t(s.formsRaised | (1u << i));
  giveAllFormsGift();
  return true;
}

bool Pet::giveAllFormsGift() {
  if (formsRaisedCount() < rules::kAdultFormCount || (s.formsRaised & rules::kFormsGiftPaid)) return false;
  s.formsRaised = uint8_t(s.formsRaised | rules::kFormsGiftPaid);  // once ever, even if bits come and go
  uint32_t next = uint32_t(s.dew) + rules::kAllFormsDew;               // outside the daily cap
  s.dew = uint16_t(next > rules::kDewMax ? rules::kDewMax : next);
  return true;
}

uint8_t Pet::formsRaisedCount() const {
  uint8_t n = 0;
  for (int i = 0; i < rules::kAdultFormCount; ++i) n = uint8_t(n + ((s.formsRaised >> i) & 1u));
  return n;
}

PetState graduatedState(const PetState& old, uint16_t motifHead, Trait heir) {
  PetState s;
  s.settings = old.settings;
  s.dew = old.dew;
  s.souvenirs = old.souvenirs;
  s.riverBerry = old.riverBerry;
  s.roomTheme = old.roomTheme;
  s.ownedThemes = old.ownedThemes;
  s.bedStyle = old.bedStyle;
  s.ownedBeds = old.ownedBeds;
  s.weatherSeenMask = old.weatherSeenMask;
  s.seasonSeenMask = old.seasonSeenMask;
  s.formsRaised = old.formsRaised;
  s.inheritedMotif = motifHead;
  s.inheritedTrait = uint8_t(heir);
  return s;
}

}  // namespace pet
