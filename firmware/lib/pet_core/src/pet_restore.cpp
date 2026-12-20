// State sanitizing and phone-portal restore (Feature 4). Pure C++17: no Arduino, no hardware.
// A backup that passes the CRC can still carry values this firmware never writes (another build,
// a hand-edited file): every field that indexes an array, feeds a bar or reaches HTML is clamped.
#include <cstddef>

#include "pet.h"

namespace pet {

namespace {

template <class T>
void clampMax(T& v, T hi) {
  if (v > hi) v = hi;
}

bool nameCharOk(char ch) {
  return (ch >= 'A' && ch <= 'Z') || (ch >= 'a' && ch <= 'z') || ch == ' ';  // device entry is A-Z
}

// Letters and spaces up to the first NUL; zero-fill after it (keeps the padding).
void sanitizeName(PetState& s) {
  constexpr size_t kLen = sizeof(s.name);
  s.name[kLen - 1] = '\0';
  bool ended = false;
  for (size_t i = 0; i < kLen; ++i) {
    if (ended || s.name[i] == '\0') {
      ended = true;
      s.name[i] = '\0';
    } else if (!nameCharOk(s.name[i])) {
      s.name[i] = ' ';
    }
  }
}

void sanitizeLife(PetState& s) {
  if (uint8_t(s.stage) >= kStageCount) s.stage = Stage::Dewstone;
  if (uint8_t(s.adultForm) >= kStageCount) s.adultForm = Stage::Dewstone;
  if (s.stage == Stage::Elder && !isAdult(s.adultForm)) s.adultForm = Stage::Brightstone;
  if (uint8_t(s.sleep) > uint8_t(Sleep::Bedtime)) s.sleep = Sleep::Awake;
  clampMax<uint8_t>(s.full, 100);
  clampMax<uint16_t>(s.ledger.lowSamples, s.ledger.samples);
  clampMax<uint8_t>(s.joy, 100);
  clampMax<uint8_t>(s.clean, 100);
  clampMax<uint8_t>(s.energy, 100);
  clampMax<uint8_t>(s.health, 100);
  for (uint8_t& t : s.traits) clampMax<uint8_t>(t, 100);
  clampMax<uint8_t>(s.inheritedTrait, uint8_t(Trait::None));
  s.rngInc |= 1u;  // PCG increment must be odd (full period)
}

void sanitizeShop(PetState& s) {
  constexpr uint16_t kSouvenirMask = uint16_t((1u << rules::kSouvenirCount) - 1u);
  constexpr uint8_t kThemeMask = uint8_t((1u << rules::kThemeCount) - 1u);
  constexpr uint8_t kBedMask = uint8_t((1u << rules::kBedCount) - 1u);
  clampMax<uint16_t>(s.dew, rules::kDewMax);
  clampMax<uint8_t>(s.riverBerry, rules::kBerryMax);
  s.souvenirs &= kSouvenirMask;
  s.ownedThemes = uint8_t((s.ownedThemes & kThemeMask) | 1u);
  if (s.roomTheme >= rules::kThemeCount || !((s.ownedThemes >> s.roomTheme) & 1u)) s.roomTheme = 0;
  s.ownedBeds = uint8_t((s.ownedBeds & kBedMask) | 1u);
  if (s.bedStyle >= rules::kBedCount || !((s.ownedBeds >> s.bedStyle) & 1u)) s.bedStyle = 0;
  s.seasonSeenMask &= 0x0Fu;
  s.weatherSeenMask &= 0x1Fu;
  // the Forms collection always holds the current adult (also seeds saves from before schema 14)
  s.formsRaised &= uint8_t(rules::kFormsMask | rules::kFormsGiftPaid);
  int cur = adultFormIndex(s.stage == Stage::Elder ? s.adultForm : s.stage);
  if (cur >= 0) s.formsRaised |= uint8_t(1u << cur);
}

void sanitizeSettings(Settings& st) {
  if (uint8_t(st.clock) > uint8_t(ClockState::Known)) st.clock = ClockState::None;
  clampMax<uint8_t>(st.rotateMode, 2);
  if (st.quietStartMin >= 1440) st.quietStartMin = 19 * 60;
  if (st.quietEndMin >= 1440) st.quietEndMin = 7 * 60;
  if (st.zoneHours < -12 || st.zoneHours > 14) st.zoneHours = 1;
  st.momentMask &= uint8_t((1u << kMomentCount) - 1u);
}

}  // namespace

void sanitize(PetState& s) {
  sanitizeName(s);
  sanitizeLife(s);
  sanitizeShop(s);
  sanitizeSettings(s.settings);
}

bool Pet::restoreState(const PetState& loaded, uint32_t wallNow) {
  if (wallNow == 0 || uint8_t(loaded.stage) >= kStageCount) return false;
  PetState next = loaded;
  sanitize(next);
  next.settings = s.settings;  // this board's clock, zone, quiet hours, pause and mounting win
  next.formsRaised |= s.formsRaised;  // the Forms collection belongs to the board: a restore only adds
  next.lastSimEpoch = wallNow;  // the backup's age is never simulated
  s = next;
  updateTz(wallNow);
  stayUp_ = false;
  for (bool& shown : shownThisOccasion_) shown = false;
  newSouvenir = -1;
  lastSnowBlock_ = 0xFFFFFFFFu;
  lastRockDay_ = 0xFFFFFFFFu;
  lastBedCalmDay_ = 0xFFFFFFFFu;
  tossToday_ = 0;
  return true;
}

}  // namespace pet
