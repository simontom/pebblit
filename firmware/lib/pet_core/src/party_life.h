// Small rules of the party screen that no friend sees (Feature 7): when a press counts, when the board goes home by
// itself, and which news the player is reading. Pure C++17.
#pragma once
#include <cstddef>
#include <cstdint>

#include "party.h"
#include "party_page.h"
#include "party_text.h"
#include "pet_interfaces.h"

namespace pet {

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

// A press counts only when what the keys mean has stood still for a moment, so that what another board does never
// changes what a finger is about to do.
class KeyGuard {
 public:
  bool follow(uint32_t now, const PartyPage& page);  // each loop; true: the keys mean something else, let go of them
  bool open(uint32_t now) const;
  void chose(const LeafKey& leaf) { leaf_ = leaf; }  // the player went on to that leaf: no reason to wait
  // Does this event of a button count? `down`: the press begins; one that began too early never counts.
  bool takes(uint32_t now, Button button, bool down);

 private:
  bool following_ = false;
  PartyText keys_[3] = {};
  LeafKey leaf_;
  uint32_t about_ = 0;
  uint32_t changedAt_ = 0;
  bool open_ = false;  // for good, until the next change
  uint8_t early_ = 0;  // buttons that went down before that, one bit each
};

class PartyPatience {
 public:
  explicit PartyPatience(uint32_t now = 0) : pressedAt_(now), companyAt_(now) {}
  void pressed(uint32_t now) { pressedAt_ = now; }
  // Each loop of a visit. During a game call pressed() first: playing counts as being there.
  // kNoText: stay. Else go home with these words.
  PartyText step(uint32_t now, RadioState radio, const Party& party);

 private:
  uint32_t pressedAt_, companyAt_;  // the last press; the last time that I was not listening in vain
  bool hosting_ = false;
};

// What my own pet has for its player, one at a time: it grew up, or it found something. Growing up comes first. It
// waits until the friends are gone and their goodbye has been read, and while the pet is in its deep sleep.
enum class HomeNews : uint8_t { None, Growth, Find };
struct HomeView {
  bool reading;   // a toast is on the screen
  bool visiting;  // Friends is open
  bool dormant;
  bool onHome;
};
HomeNews nextHomeNews(const HomeView& view, bool grew, bool found);

// The news of the leaf, one at a time. How a knock ended stands in the box, over the first line of the page. So it goes
// away as soon as that line would name another leaf, and when a key acts: no key means something that cannot be read.
class NewsLine {
 public:
  // News of my own pet wait in a row, before those of the friends. When it is full, the last one gives way.
  void say(PartyText own, uint8_t number = 0);
  void sayAbout(PartyText own, const char* name);
  void say(const SupperGain& gain);  // the joy, or the dew when Joy was full. Nothing when it gave nothing
  void step(uint32_t now, Party& party, const PartyPage& page);  // each loop, with the page of this loop
  void keyActs();
  bool showing() const { return what_ != kNoText; }
  bool aboutMyKnock() const { return knock_; }  // it came to nothing: the words stand in the box, else in the strip
  PartyText text(char* out, size_t cap) const;  // which one it is, and its letters

 private:
  struct Own {
    PartyText what = kNoText;
    uint8_t number = 0;
    char name[kCardNameLen + 1] = "";
  };

  void wait(const Own& news);
  void takeNext(uint32_t now, Party& party);

  Own own_[4];
  PartyText what_ = kNoText;
  uint8_t number_ = 0;
  char name_[kCardNameLen + 1] = "";
  bool knock_ = false;
  LeafKey leaf_;  // of that knock
  uint32_t since_ = 0;
};

}  // namespace pet
