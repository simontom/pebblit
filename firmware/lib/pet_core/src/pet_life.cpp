#include "name_rules.h"
#include "pet_internal.h"
#include "pcg32.h"

namespace pet {

using detail::clampAdd;

const char* souvenirName(int i) {
  // Index = bit in PetState::souvenirs and art sv_* order; append only (saves keep their bits).
  static const char* k[rules::kSouvenirCount] = {"river glass", "snail shell", "heron feather", "acorn cap",
                                                 "smooth twig", "shiny pebble", "seed pod", "dragonfly wing",
                                                 "fossil track", "wool tuft"};
  return i >= 0 && i < rules::kSouvenirCount ? k[i] : "?";
}

const char* stageName(Stage st) {
  switch (st) {
    case Stage::Dewstone: return "Dewstone";
    case Stage::Pebbling: return "Pebbling";
    case Stage::Child: return "Pebblit";
    case Stage::Brightstone: return "Brightstone";
    case Stage::Cobble: return "Cobble";
    case Stage::Elder: return "Elder";
    case Stage::Skimmer: return "Skimmer";
    case Stage::Driftle: return "Driftle";
    case Stage::Teen: return "Shingle";
    case Stage::Glint: return "Glint";
    case Stage::Puddingstone: return "Puddingstone";
  }
  return "?";
}

int Pet::takeSouvenir() {
  int v = newSouvenir;
  newSouvenir = -1;
  return v;
}

uint8_t Pet::souvenirCount() const {
  uint8_t n = 0;
  for (int i = 0; i < rules::kSouvenirCount; ++i) n += (s.souvenirs >> i) & 1;
  return n;
}

bool Pet::allFindablesOwned() const {
  return (s.souvenirs & ((1u << rules::kFindableSouvenirs) - 1u)) == (1u << rules::kFindableSouvenirs) - 1u;
}

int Pet::greetVisitor(Visitor v) {
  if (v == Visitor::None) return -1;
  s.joy = clampAdd(s.joy, 2);
  nudge(Trait::Curious, 1);
  int gift = v == Visitor::Sheep ? rules::kSouvenirWool : rules::kSouvenirFossil;
  if ((s.souvenirs >> gift) & 1) return -1;
  s.souvenirs |= uint16_t(1u << gift);
  return gift;
}

int Pet::awardSouvenir() {
  uint8_t avail[rules::kFindableSouvenirs];
  int n = 0;
  for (int i = 0; i < rules::kFindableSouvenirs; ++i)
    if (!((s.souvenirs >> i) & 1)) avail[n++] = uint8_t(i);
  if (!n) return -1;
  int pick = avail[rand(uint32_t(n))];
  s.souvenirs |= uint16_t(1u << pick);
  newSouvenir = int8_t(pick);
  return pick;
}

bool Pet::attentive() const {
  const Ledger& l = s.ledger;
  uint32_t calls = l.answered + l.unanswered;
  bool ratioOk = calls == 0 || l.answered * 4 >= calls * 3;  // >= 0.75
  // meters fine on average, and rarely low or sick (at most 1 sampled hour in 10)
  bool statsOk = l.samples == 0 || (l.sampleSum / l.samples >= rules::kAttentiveAvg && l.lowSamples * 10u <= l.samples);
  return ratioOk && statsOk;
}

Stage Pet::leaningAdult() const {
  if (!attentive()) return Stage::Cobble;
  // The trait the care has made stand out picks the form: play-heavy -> Skimmer, calm/routine-heavy -> Driftle,
  // curious (reading, Echo, Drip, visitors) -> Glint, treats and unneeded meals -> Puddingstone; else Brightstone.
  struct Lean {
    Trait t;
    Stage form;
  };
  static constexpr Lean kLeans[] = {{Trait::Playful, Stage::Skimmer},
                                    {Trait::Calm, Stage::Driftle},
                                    {Trait::Curious, Stage::Glint},
                                    {Trait::HungryHearted, Stage::Puddingstone}};
  int best = 0, second = -1;
  for (int i = 1; i < 4; ++i) {
    if (s.traits[int(kLeans[i].t)] > s.traits[int(kLeans[best].t)]) {
      second = best;
      best = i;
    } else if (second < 0 || s.traits[int(kLeans[i].t)] > s.traits[int(kLeans[second].t)]) {
      second = i;
    }
  }
  const int lead = s.traits[int(kLeans[best].t)], next = s.traits[int(kLeans[second].t)];
  if (lead >= rules::kFormLead && lead >= next + rules::kFormMargin) return kLeans[best].form;
  return Stage::Brightstone;
}

Stage Pet::perkForm() const {
  if (s.stage == Stage::Elder) return isAdult(s.adultForm) ? s.adultForm : Stage::Dewstone;
  return isAdult(s.stage) ? s.stage : Stage::Dewstone;
}

void Pet::updateStage() {
  if (s.stage == Stage::Pebbling && s.stageLivedMin >= rules::kPebblingMin) {
    s.stage = Stage::Child;
    s.stageLivedMin = 0;
  } else if (s.stage == Stage::Child && s.stageLivedMin >= rules::kChildMin) {
    s.stage = Stage::Teen;
    s.stageLivedMin = 0;
  } else if (s.stage == Stage::Teen && s.stageLivedMin >= rules::kTeenMin) {
    s.stage = leaningAdult();
    s.adultForm = s.stage;
    raiseForm(s.stage);
    s.stageLivedMin = 0;
    awardSouvenir();
  } else if (isAdult(s.stage) && s.stageLivedMin >= rules::kElderAfterMin) {
    s.adultForm = s.stage;
    s.stage = Stage::Elder;
    s.stageLivedMin = 0;
    s.sendOffAskAtMin = 0;
    awardSouvenir();
  }
}

void Pet::hatch() {
  if (s.stage != Stage::Dewstone) return;
  s.stage = Stage::Pebbling;
  s.stageLivedMin = 0;
  s.hatchEpoch = s.lastSimEpoch;
  s.full = 70;
  s.joy = 80;
  s.clean = 100;
  s.energy = 90;
  s.health = 80;
  s.ledger.reset();
  for (uint8_t& t : s.traits) t = uint8_t(40 + rand(21));  // 40-60
  // every pet hatches with a leaning; a graduate's Dewstone inherits its parent's strongest trait
  s.traits[s.inheritedTrait < 5 ? s.inheritedTrait : rand(5)] = 65;
}

bool Pet::needsName() const {
  if (s.stage == Stage::Dewstone) return false;
  for (char ch : s.name) {
    if (ch == '\0') break;
    if (ch != ' ') return false;  // a repaired save may hold only spaces: that is no name
  }
  return true;
}

bool Pet::giveName(const char* typed) { return typed && needsName() && cleanName(typed, s.name); }

uint32_t Pet::rand(uint32_t bound) {
  Pcg32 r;
  r.restore(s.rngState, s.rngInc);
  uint32_t v = r.below(bound);
  s.rngState = r.state();
  return v;
}

void Pet::seed(uint64_t seed, uint64_t seq) {
  Pcg32 r(seed, seq);
  s.rngState = r.state();
  s.rngInc = r.inc();
  s.motifSeed = r.next();
  s.rngState = r.state();
}

void Pet::nudge(Trait t, int d) {
  if (t == Trait::None) return;
  uint8_t& v = s.traits[int(t)];
  v = clampAdd(v, d);
}

Trait Pet::dominant() const {
  int best = 0;
  for (int i = 1; i < 5; ++i)
    if (s.traits[i] > s.traits[best]) best = i;
  return s.traits[best] >= 60 ? Trait(best) : Trait::None;
}

Food Pet::favouriteFood() const {
  switch (dominant()) {
    case Trait::Curious:
    case Trait::Playful:
    case Trait::Shy: return Food::Raindrop;
    default: return Food::Cracker;  // Hungry-hearted, Calm, easygoing
  }
}

Game Pet::favouriteGame() const {
  if (perkForm() == Stage::Skimmer) return Game::Skip;  // Skimmer perk: born to skip across the water
  switch (dominant()) {
    case Trait::Curious:
    case Trait::Calm: return Game::Echo;
    default: return Game::Leaves;
  }
}

bool Pet::earlyBird() const {
  uint32_t sum = 0, w = 0;
  for (int h = 0; h < 24; ++h) {
    sum += uint32_t(s.routine[h]) * h;
    w += s.routine[h];
  }
  return w == 0 || sum / w < 13;  // average check-in hour before 13:00
}

bool Pet::sendOffOffered() const {
  if (s.stage != Stage::Elder || s.dormant) return false;
  uint32_t at = s.sendOffAskAtMin ? s.sendOffAskAtMin : rules::kSendOffAfterMin;
  return s.stageLivedMin >= at;
}

void Pet::sendOffLater() { s.sendOffAskAtMin = s.stageLivedMin + rules::kSendOffRetryMin; }

Reaction Pet::canVisit() const { return s.stage == Stage::Dewstone ? Reaction::Refused : detail::blocked(s); }

uint32_t Pet::dayKey() const {
  const uint32_t key = day() ^ s.motifSeed;
  return key ? key : 0xFFFFFFFFu;  // no day next to it can have that key
}

uint16_t Pet::minutesToNextDay() const { return uint16_t(1440 - s.tick % 1440); }

SupperGain Pet::supper() {
  if (s.dormant || s.stage == Stage::Dewstone) return {};
  const uint8_t joyBefore = s.joy;
  const uint16_t dewBefore = s.dew;
  s.joy = clampAdd(s.joy, rules::kSupperJoy);
  addBond(rules::kSupperBond);
  addDew(rules::kSupperDew);
  nudge(Trait::Shy, -1);
  return {uint8_t(s.joy - joyBefore), uint8_t(s.dew - dewBefore)};
}

bool Pet::friendTea() {
  if (s.dormant || !s.sick || s.teaGiven) return false;  // on a dormant pet mend() is a gentle action
  mend();
  return true;
}

void Pet::noteCheckIn(uint32_t epoch) {
  if (s.settings.clock == ClockState::None) return;
  int64_t local = int64_t(epoch) + s.settings.tzOffsetSec;
  int h = int(((local % 86400) + 86400) % 86400) / 3600;
  uint32_t total = 0;
  for (uint8_t r : s.routine) total += r;
  if (total >= 4 && usualHourScore(epoch) >= 180) {
    nudge(Trait::Calm, 1);
    addDew(2);
  }
  if (s.routine[h] == 255)  // keep the shape, forget slowly
    for (uint8_t& r : s.routine) r /= 2;
  ++s.routine[h];
}

uint8_t Pet::usualHourScore(uint32_t epoch) const {
  int64_t local = int64_t(epoch) + s.settings.tzOffsetSec;
  int h = int(((local % 86400) + 86400) % 86400) / 3600;
  uint8_t peak = 0;
  for (uint8_t r : s.routine) peak = r > peak ? r : peak;
  return peak ? uint8_t(uint32_t(s.routine[h]) * 255 / peak) : 0;
}

uint16_t Pet::packMotifHead() const {
  MotifStep a = motif(0), b = motif(1);
  return uint16_t(0x100 | a.colour | ((a.len - 2) << 2) | (b.colour << 4) | ((b.len - 2) << 6));
}

Pet::MotifStep Pet::motif(int i) const {
  if ((s.inheritedMotif & 0x100) && i < 2) {  // a Dewstone keeps its parent's first two steps
    uint8_t v = uint8_t(s.inheritedMotif >> (i * 4));
    return {uint8_t(v & 3), uint8_t(2 + ((v >> 2) & 3))};
  }
  uint32_t x = s.motifSeed ^ (0x9E3779B9u * uint32_t(i + 1));
  x ^= x >> 15;
  x *= 0x2C1B3C6Du;
  x ^= x >> 12;
  return {uint8_t(x & 3), uint8_t(2 + ((x >> 8) % 4))};
}

}  // namespace pet
