// Pure C++17 wrap-safe monotonic millisecond helpers and Howard Hinnant civil-calendar math.
#pragma once
#include <cstdint>

namespace pet {

// True when `now` has reached or passed `deadline` modulo 2^32 (valid for deltas < 24.8 days).
constexpr bool timeReached(uint32_t now, uint32_t deadline) {
  return static_cast<int32_t>(now - deadline) >= 0;
}

// For a deadline set `lengthMs` ahead that is not checked all the time (screen off, no samples): also true
// weeks later, when timeReached() would take the old deadline for a future one.
constexpr bool deadlineOver(uint32_t now, uint32_t deadline, uint32_t lengthMs) {
  return deadline - now - 1u > lengthMs;
}

// True when `now` lies in the half-open interval `[start, end)` modulo 2^32.
constexpr bool inTimeWindow(uint32_t now, uint32_t start, uint32_t end) {
  return static_cast<int32_t>(now - start) >= 0 && static_cast<int32_t>(now - end) < 0;
}

// Milliseconds since `since`, and 0 when that lies after `now`: a frame is stamped by the radio's own clock
// reading, which can be newer than the loop's. Like timeReached() only for less than 24.8 days: an older stamp
// counts as one after `now` and gives 0 too.
constexpr uint32_t elapsed(uint32_t now, uint32_t since) {
  return timeReached(now, since) ? now - since : 0u;
}

// The time to keep of something that happens now, where 0 means "never": once in 49.7 days it is 0 for a millisecond.
constexpr uint32_t stamp(uint32_t now) { return now != 0 ? now : 1u; }

// The later of two stamps.
constexpr uint32_t laterOf(uint32_t a, uint32_t b) { return timeReached(a, b) ? a : b; }

// The stamp `since` after `gapMs` that shall not count: moved up, but never past `now`.
constexpr uint32_t movedUp(uint32_t now, uint32_t since, uint32_t gapMs) {
  return elapsed(now, since) > gapMs ? since + gapMs : now;
}

// Days since 1970-01-01 for civil date (year, month 1..12, day 1..31) — Howard Hinnant's algorithm.
constexpr int32_t daysFromCivil(int y, unsigned m, unsigned d) {
  y -= m <= 2;
  const int era = (y >= 0 ? y : y - 399) / 400;
  const unsigned yoe = unsigned(y - era * 400);
  const unsigned doy = (153 * (m > 2 ? m - 3u : m + 9u) + 2) / 5 + d - 1;
  const unsigned doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
  return era * 146097 + int32_t(doe) - 719468;
}

// Civil (year, month 1..12, day 1..31) from days since 1970-01-01 — Howard Hinnant's algorithm.
constexpr void civilFromDays(int64_t z, int& y, unsigned& m, unsigned& d) {
  z += 719468;
  const int64_t era = (z >= 0 ? z : z - 146096) / 146097;
  const unsigned doe = unsigned(z - era * 146097);
  const unsigned yoe = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365;
  y = int(yoe) + int(era) * 400;
  const unsigned doy = doe - (365 * yoe + yoe / 4 - yoe / 100);
  const unsigned mp = (5 * doy + 2) / 153;
  d = doy - (153 * mp + 2) / 5 + 1;
  m = mp < 10 ? mp + 3 : mp - 9;
  y += (m <= 2);
}

}  // namespace pet
