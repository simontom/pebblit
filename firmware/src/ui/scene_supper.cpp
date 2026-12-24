// The supper in the Friends scene (Feature 7): what it gives the pet, what the picture shows of it, and its keys. The
// rules are in supper.h, and what is shown when in supper_show.h.
#include "hal/save.h"
#include "party_ui.h"
#include "ui_internal.h"

namespace app {
namespace {

using T = pet::PartyText;

constexpr uint32_t kHungryLineMs = 3000;  // the card first says what the supper has brought

T textOf(pet::CardLine line) {
  switch (line) {
    case pet::CardLine::HappyAgain: return T::HappyAgain;
    case pet::CardLine::NextIsYours: return T::NextIsYours;
    case pet::CardLine::NotYet: return pet::kNoText;
    default: return T::LovelyEvening;
  }
}

bool keepNoStamp(const pet::Pals&) { return false; }  // and without the stamp there is no reward

void writeCard(const AppContext& c, uint32_t now) {
  PartyUi& ui = partyUi();
  const pet::CardLine line = ui.supper.cardLine(ui.pay.fedBefore, ui.pay.gain);
  const bool hungry = c.pet->s.full < pet::rules::kCallBelow && pet::elapsed(now, ui.show.courseAt()) >= kHungryLineMs;
  if (!hungry && line == pet::CardLine::Gain) {
    return pet::gainLine(ui.pay.gain, ui.view.cardLine, sizeof(ui.view.cardLine));
  }
  const T words = hungry ? T::StillHungry : textOf(line);
  if (words != pet::kNoText) say(ui.view.cardLine, words);
}

}  // namespace

pet::SupperGain stepSupper(AppContext& c, uint32_t now) {
  PartyUi& ui = partyUi();
  const bool fed = pet::fedToday(*c.pet, ui.pals);
  if (!ui.show.on()) ui.pay = {false, fed, {}};
  ui.supper.setFedToday(fed);
  ui.supper.step(now);
  if (ui.supper.takeTea() && c.pet->friendTea()) markDirty();
  pet::SupperGain gain;
  if (ui.supper.takeSettlement()) {
    ui.pay = pet::paySupper(*c.pet, ui.pals, ui.pays ? save::storePals : keepNoStamp);
    gain = ui.pay.gain;
    if (ui.pay.paid) forceSave();  // the stamp is stored already: a power cut from here on costs at most the reward
  }
  ui.show.step(now, ui.party, ui.supper);
  const bool card = ui.show.on() && ui.show.course() == pet::Course::Card;
  if (ui.open && !card && gain.joy != 0) ui.news.say(T::SupperJoy, gain.joy);  // else the card or the goodbye says it
  return gain;
}

uint32_t glowStart(uint8_t seat) {
  const uint32_t greeted = partyUi().moves.of(seat).glowAt;
  const uint32_t thanked = seat == pet::kNoSeat ? 0 : partyUi().show.of(seat).glowAt;
  if (greeted == 0 || thanked == 0) return greeted | thanked;
  return pet::timeReached(greeted, thanked) ? greeted : thanked;
}

void addPlate(PartyMember& member, uint32_t now) {
  PartyUi& ui = partyUi();
  const pet::SupperActs& acts = ui.show.of(member.seat);
  member.brought = ui.supper.broughtBy(member.seat);
  member.plate = ui.supper.plateOf(member.seat, member.tea);
  member.watching = !ui.supper.eats(member.seat);
  member.highlighted = member.seat == ui.show.picked();
  member.acts.hop = msSince(now, acts.hopAt);
  member.acts.splash = msSince(now, acts.splashAt);
  member.acts.chew = msSince(now, acts.chewAt);
  member.acts.sparkle = msSince(now, acts.sparkleAt);
}

void addSupper(const AppContext& c, uint32_t now) {
  PartyUi& ui = partyUi();
  ui.view.screen = PartyScreen::Supper;
  ui.view.course = ui.show.course();
  ui.view.timeLeft = ui.show.timeLeft(now, ui.party);
  if (ui.view.course == pet::Course::Finale) ui.view.finaleMs = msSince(now, ui.show.courseAt());
  if (ui.view.course == pet::Course::Card) writeCard(c, now);
}

bool pressSupper(T key, uint32_t now) {
  PartyUi& ui = partyUi();
  switch (key) {
    case T::KeySupper: ui.supper.start(now); return true;
    case T::KeyCracker: ui.supper.bring(now, pet::Dish::Cracker); return true;
    case T::KeyDrop: ui.supper.bring(now, pet::Dish::Raindrop); return true;
    case T::KeyBerry: ui.supper.bring(now, pet::Dish::Berry); return true;
    case T::KeyLeft: ui.show.pick(ui.party, ui.supper, -1); return true;
    case T::KeyRight: ui.show.pick(ui.party, ui.supper, 1); return true;
    case T::KeyServe: ui.supper.serve(now, ui.show.picked()); return true;
    case T::KeySplash: ui.supper.thank(now, pet::ThankYou::Splash); return true;
    case T::KeyHop: ui.supper.thank(now, pet::ThankYou::Hop); return true;
    case T::KeyOk: ui.show.closeCard(); return true;
    case T::KeyGlow: return ui.show.course() == pet::Course::Thanks && ui.show.on() &&
                            ui.supper.thank(now, pet::ThankYou::Glow);
    default: return false;
  }
}

}  // namespace app
