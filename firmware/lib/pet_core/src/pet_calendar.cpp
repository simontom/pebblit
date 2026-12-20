// Calendar moments: six fixed local dates through the year, each with a small once-a-year gift.
// Only an exact (Known) clock counts: an approximate clock may be days behind after a power cut.
#include "pet.h"
#include "pet_internal.h"
#include "time_math.h"

namespace pet {
using detail::clampAdd;

namespace {
constexpr int32_t kMomentDayStartSec = 6 * 3600;  // moment days run 06:00..05:59, so nights stay whole

struct MomentInfo {
  uint8_t month, day;
  const char* name;
  const char* toast;
};
// Index = int(Moment) - 1. Solstice and equinox dates are the usual Central European ones (+-1 day is fine).
constexpr MomentInfo kMoments[kMomentCount] = {
    {12, 21, "Longest Night", "longest night - stars!"},
    {12, 24, "Winter Feast", "winter feast!"},
    {12, 31, "Year's End", "year's end - sparkle!"},
    {3, 20, "First Blossom", "first blossom day!"},
    {6, 21, "Midsummer", "midsummer - fireflies!"},
    {9, 23, "Harvest Moon", "harvest moon tonight"},
};
}  // namespace

Moment momentOn(unsigned month, unsigned day) {
  for (int i = 0; i < kMomentCount; ++i)
    if (kMoments[i].month == month && kMoments[i].day == day) return Moment(i + 1);
  return Moment::None;
}

void momentDate(uint32_t epoch, int32_t tzOffsetSec, int& y, unsigned& m, unsigned& d) {
  int64_t local = int64_t(epoch) + tzOffsetSec - kMomentDayStartSec;
  int64_t days = local >= 0 ? (local / 86400) : ((local - 86399) / 86400);
  civilFromDays(days, y, m, d);
}

const char* momentName(Moment m) {
  int i = int(m) - 1;
  return i >= 0 && i < kMomentCount ? kMoments[i].name : "";
}

const char* momentToast(Moment m) {
  int i = int(m) - 1;
  return i >= 0 && i < kMomentCount ? kMoments[i].toast : "";
}

void Pet::setMomentOverride(int8_t v) { momentOverride_ = (v < -1 || v > kMomentCount) ? int8_t(-1) : v; }

void Pet::onClockStepped(uint32_t oldNow, uint32_t newNow) {
  s.lastSimEpoch += (newNow - oldNow);  // the step itself is never simulated
  int y = 0;
  unsigned m = 1, d = 1;
  momentDate(s.lastSimEpoch, s.settings.tzOffsetSec, y, m, d);
  if (y < s.settings.momentYear) {  // a clock set a year ahead by mistake, now corrected: this year counts again
    s.settings.momentYear = 0;
    s.settings.momentMask = 0;
  }
}

Moment Pet::moment() const {
  if (momentOverride_ >= 0) return Moment(momentOverride_);
  if (s.settings.clock != ClockState::Known) return Moment::None;
  int y = 0;
  unsigned m = 1, d = 1;
  momentDate(s.lastSimEpoch, s.settings.tzOffsetSec, y, m, d);
  return momentOn(m, d);
}

Moment Pet::celebrateMoment() {
  if (s.settings.clock != ClockState::Known || s.settings.paused || s.dormant || s.stage == Stage::Dewstone)
    return Moment::None;
  int y = 0;
  unsigned m = 1, d = 1;
  momentDate(s.lastSimEpoch, s.settings.tzOffsetSec, y, m, d);
  Moment mo = momentOn(m, d);  // the natural date: a console override never pays out
  if (mo == Moment::None || y < 1 || y > 0xFFFF) return Moment::None;
  if (y < s.settings.momentYear) return Moment::None;  // the clock went back: nothing twice
  if (y > s.settings.momentYear) {
    s.settings.momentYear = uint16_t(y);
    s.settings.momentMask = 0;
  }
  const uint8_t bit = uint8_t(1u << (int(mo) - 1));
  if (s.settings.momentMask & bit) return Moment::None;
  s.settings.momentMask = uint8_t(s.settings.momentMask | bit);
  switch (mo) {
    case Moment::WinterSolstice:
    case Moment::YearsEnd:
      s.joy = clampAdd(s.joy, 5);
      addBond(2);
      addDew(3);
      break;
    case Moment::WinterFeast:  // a River Berry for the feast (Dew if the jar is full)
      s.joy = clampAdd(s.joy, 5);
      if (s.riverBerry < rules::kBerryMax) ++s.riverBerry;
      else addDew(3);
      break;
    case Moment::Midsummer:
      s.joy = clampAdd(s.joy, 5);
      addDew(3);
      break;
    default:  // the equinoxes
      s.joy = clampAdd(s.joy, 3);
      addDew(3);
      break;
  }
  return mo;
}

}  // namespace pet
