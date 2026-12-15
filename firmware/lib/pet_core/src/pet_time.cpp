#include "pet.h"
#include "pcg32.h"
#include "time_math.h"

namespace pet {

namespace {

int32_t lastSunday(int y, unsigned m, unsigned lastDay) {
  int32_t d = daysFromCivil(y, m, lastDay);
  int32_t wd = (d + 4) % 7;  // 1970-01-01 was a Thursday; 0 = Sunday
  if (wd < 0) wd += 7;
  return d - wd;
}

}  // namespace

uint32_t Pet::advanceTo(uint32_t now) {
  if (s.lastSimEpoch == 0) {  // a new pet that was never anchored to wall time: start here, simulate nothing
    s.lastSimEpoch = now;
    return 0;
  }
  if (now <= s.lastSimEpoch) return 0;  // negative or zero gap never runs (4.7)
  uint32_t elapsed = now - s.lastSimEpoch;
  if (s.settings.paused) {  // Pause: time passes, nothing is simulated
    s.lastSimEpoch = now - elapsed % 60;
    return 0;
  }
  if (elapsed > rules::kCatchUpCapSec) {
    s.lastSimEpoch = now - rules::kCatchUpCapSec;
    elapsed = rules::kCatchUpCapSec;
  }
  uint32_t n = elapsed / 60;
  for (uint32_t i = 0; i < n; ++i) {
    s.lastSimEpoch += 60;
    tick();
  }
  return n;
}

bool Pet::inQuietHours(uint32_t epoch) const {
  if (s.settings.clock == ClockState::None) return false;
  int64_t local = int64_t(epoch) + s.settings.tzOffsetSec;
  uint32_t m = uint32_t(((local % 86400) + 86400) % 86400) / 60;
  uint16_t a = s.settings.quietStartMin, b = s.settings.quietEndMin;
  if (a == b) return false;
  return a < b ? (m >= a && m < b) : (m >= a || m < b);
}

bool Pet::euSummerTime(uint32_t epoch) {
  int32_t days = int32_t(epoch / 86400);
  int y = 1970 + days / 366;  // estimate, then correct
  while (daysFromCivil(y + 1, 1, 1) <= days) ++y;
  while (daysFromCivil(y, 1, 1) > days) --y;
  int64_t start = int64_t(lastSunday(y, 3, 31)) * 86400 + 3600;
  int64_t end = int64_t(lastSunday(y, 10, 31)) * 86400 + 3600;
  return int64_t(epoch) >= start && int64_t(epoch) < end;
}

void Pet::updateTz(uint32_t epoch) {
  s.settings.tzOffsetSec = s.settings.zoneHours * 3600 + (s.settings.euSummer && euSummerTime(epoch) ? 3600 : 0);
}

Season Pet::season() const {
  if (seasonOverride_ >= 0 && seasonOverride_ <= 3) return Season(seasonOverride_);
  if (s.settings.clock == ClockState::None) return Season::Spring;
  int64_t local = int64_t(s.lastSimEpoch) + s.settings.tzOffsetSec;
  int64_t days = local >= 0 ? (local / 86400) : ((local - 86399) / 86400);
  int y = 0;
  unsigned m = 1, d = 1;
  civilFromDays(days, y, m, d);
  if (m >= 3 && m <= 5) return Season::Spring;
  if (m >= 6 && m <= 8) return Season::Summer;
  if (m >= 9 && m <= 11) return Season::Autumn;
  return Season::Winter;
}

uint32_t Pet::weatherBlock() const {
  if (s.settings.clock == ClockState::None) return 0;
  int64_t local = int64_t(s.lastSimEpoch) + s.settings.tzOffsetSec;
  int64_t days = local >= 0 ? (local / 86400) : ((local - 86399) / 86400);
  int64_t rem = local - days * 86400;
  uint32_t hour = uint32_t(rem / 3600);
  return uint32_t(days) * 6u + (hour / 4u);
}

Weather Pet::weather() const {
  if (weatherOverride_ >= 0 && weatherOverride_ <= 4) return Weather(weatherOverride_);
  if (s.settings.clock == ClockState::None) return Weather::Clear;
  uint32_t blk = weatherBlock();
  // Pure throwaway RNG: deterministic per pet & 4h block, never touches s.rngState.
  Pcg32 w(uint64_t(blk) ^ (uint64_t(s.motifSeed) << 32), 0x57454154484552ULL | 1ULL);
  uint32_t roll = w.below(100);
  // Cumulative weights for Clear, Mist, Rain, Storm, Snow (sum = 100)
  static const uint8_t kWeights[4][4] = {
      {45, 60, 90, 100},  // Spring: 45 Clear, 15 Mist, 30 Rain, 10 Storm,  0 Snow
      {60, 70, 85, 100},  // Summer: 60 Clear, 10 Mist, 15 Rain, 15 Storm,  0 Snow
      {40, 65, 90, 100},  // Autumn: 40 Clear, 25 Mist, 25 Rain, 10 Storm,  0 Snow
      {45, 60, 70, 70},   // Winter: 45 Clear, 15 Mist, 10 Rain,  0 Storm, 30 Snow
  };
  const uint8_t* cut = kWeights[int(season())];
  if (roll < cut[0]) return Weather::Clear;
  if (roll < cut[1]) return Weather::Mist;
  if (roll < cut[2]) return Weather::Rain;
  if (roll < cut[3]) return Weather::Storm;
  return Weather::Snow;
}

void Pet::setSeasonOverride(int8_t v) { seasonOverride_ = (v >= 0 && v <= 3) ? v : -1; }
void Pet::setWeatherOverride(int8_t v) {
  weatherOverride_ = (v >= 0 && v <= 4) ? v : -1;
  lastSnowBlock_ = 0xFFFFFFFFu;
}

const char* seasonName(Season s) {
  static const char* k[] = {"Spring", "Summer", "Autumn", "Winter"};
  return k[int(s) & 3];
}

const char* weatherName(Weather w) {
  static const char* k[] = {"Clear", "Mist", "Rain", "Storm", "Snow"};
  int i = int(w);
  return (i >= 0 && i < 5) ? k[i] : "Clear";
}

}  // namespace pet
