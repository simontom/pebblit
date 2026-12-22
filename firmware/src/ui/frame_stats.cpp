// Frame timing for the `perf` console command: is the CPU clock fast enough for smooth frames?
// draw = scene logic + drawing into the framebuffer, push = framebuffer to the panel (SPI, wire-bound),
// late = how long after its due time a frame started (includes update() work before the render, e.g. a save),
// busy = share of wall time spent in app::update(),
// longest update = the worst single app::update() call (a stall: Wi-Fi start, a flash write).
// Nothing is counted until the first `perf` (else boot itself would show as one very late frame).
#include "ui_internal.h"

#include <Arduino.h>

namespace app {

namespace {

constexpr uint32_t kLateMs = 5;  // the loop sleeps 2 ms between updates: later than this is a stalled frame

struct FrameStats {
  bool started = false;
  uint32_t sinceMs = 0, frames = 0, late = 0, lateMaxMs = 0;
  uint32_t drawMaxUs = 0, pushMaxUs = 0, updateMaxUs = 0;
  uint64_t drawSumUs = 0, pushSumUs = 0, busyUs = 0;
};

FrameStats g_stats;

void printWindow(const FrameStats& s, uint32_t nowMs) {
  const uint32_t spanMs = nowMs - s.sinceMs;  // a window over 49.7 days wraps
  const uint32_t n = s.frames ? s.frames : 1;
  const uint32_t busyPermille = spanMs ? uint32_t(s.busyUs / spanMs) : 0;  // us per ms = permille
  const uint64_t fps10 = spanMs ? uint64_t(s.frames) * 10000u / spanMs : 0;  // fps in tenths
  Serial.printf("perf: cpu %lu MHz | %lu frames in %lu ms (%lu.%lu fps) | draw avg %lu max %lu us | "
                "push avg %lu max %lu us | late>%lums %lu, max %lu ms | busy %lu.%lu%%, longest update %lu us\n",
                (unsigned long)getCpuFrequencyMhz(), (unsigned long)s.frames, (unsigned long)spanMs,
                (unsigned long)(fps10 / 10u), (unsigned long)(fps10 % 10u), (unsigned long)(s.drawSumUs / n),
                (unsigned long)s.drawMaxUs, (unsigned long)(s.pushSumUs / n), (unsigned long)s.pushMaxUs,
                (unsigned long)kLateMs, (unsigned long)s.late, (unsigned long)s.lateMaxMs,
                (unsigned long)(busyPermille / 10u), (unsigned long)(busyPermille % 10u),
                (unsigned long)s.updateMaxUs);
}

}  // namespace

void frameStatsBusy(uint32_t us) {
  if (!g_stats.started) return;
  g_stats.busyUs += us;
  if (us > g_stats.updateMaxUs) g_stats.updateMaxUs = us;
}

void frameStatsFrame(uint32_t lateMs, uint32_t drawUs, uint32_t pushUs) {
  if (!g_stats.started) return;
  ++g_stats.frames;
  if (lateMs > kLateMs) ++g_stats.late;
  if (lateMs > g_stats.lateMaxMs) g_stats.lateMaxMs = lateMs;
  g_stats.drawSumUs += drawUs;
  g_stats.pushSumUs += pushUs;
  if (drawUs > g_stats.drawMaxUs) g_stats.drawMaxUs = drawUs;
  if (pushUs > g_stats.pushMaxUs) g_stats.pushMaxUs = pushUs;
}

// Prints the window since the last call, then starts a new one (the first call only starts one).
void printFrameStats(uint32_t nowMs) {
  if (!g_stats.started) {
    Serial.println("perf: window started, type perf again for the numbers");
  } else {
    printWindow(g_stats, nowMs);
  }
  g_stats = {};
  g_stats.started = true;
  g_stats.sinceMs = nowMs;
}

}  // namespace app
