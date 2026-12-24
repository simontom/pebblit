// Small rules of the party screen that no friend sees (Feature 7): when a press counts, when the board goes home by
// itself, and which news the player is reading. Pure C++17.
#pragma once
#include <cstddef>
#include <cstdint>

#include "party.h"
#include "party_text.h"

namespace pet {

constexpr PartyText kNoText = PartyText::Count;

enum class RadioState : uint8_t { Busy, StillBusy, Starting, Failed, Ready };

// Asks for the radio until it is free: a sync may need a moment to give it up.
class RadioRequest {
 public:
  explicit RadioRequest(uint32_t now = 0) : since_(now), askAt_(now) {}
  bool ask(uint32_t now);  // true: ask now
  void got() { got_ = true; }
  RadioState state() const;  // Starting once it is mine

 private:
  uint32_t since_, askAt_;
  bool asked_ = false, got_ = false, gaveUp_ = false;
};

// A press counts only when the labels have stood still for a moment, so that what another board does never changes
// what a finger is about to do.
class KeyGuard {
 public:
  bool follow(uint32_t now, const PartyText (&keys)[3]);  // each loop; true: a label changed, let go of held buttons
  bool open(uint32_t now) const;

 private:
  PartyText keys_[3] = {kNoText, kNoText, kNoText};
  uint32_t changedAt_ = 0;
  bool open_ = false;
};

class PartyPatience {
 public:
  explicit PartyPatience(uint32_t now = 0) : pressedAt_(now), companyAt_(now) {}
  void pressed(uint32_t now) { pressedAt_ = now; }
  // Each loop, outside a game. kNoText: stay. Else go home with these words.
  PartyText step(uint32_t now, const Party& party);

 private:
  uint32_t pressedAt_, companyAt_;  // the last press; the last time that somebody else was around
};

// The news of the leaf, one at a time.
class NewsLine {
 public:
  void say(PartyText own) { own_ = own; }  // news of my own pet, next in turn
  void step(uint32_t now, Party& party);
  bool showing() const { return what_ != kNoText; }
  bool aboutMyKnock() const { return knock_; }  // it came to nothing: the words stand in the box, else in the strip
  void text(char* out, size_t cap) const;

 private:
  PartyText what_ = kNoText, own_ = kNoText;
  char name_[kCardNameLen + 1] = "";
  bool knock_ = false;
  uint32_t since_ = 0;
};

}  // namespace pet
