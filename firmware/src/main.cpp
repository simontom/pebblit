// Pebblit - an original virtual pet for the LilyGO TTGO TS v1.4.
// Boot: pins -> display -> load save -> clock-set screen (pre-filled) -> Home (or the Dewstone hatch).
#include <Arduino.h>
#include <Preferences.h>
#include <esp_system.h>
#include <sys/time.h>

#include "board_pins.h"
#include "hal/buttons.h"
#include "hal/display.h"
#include "hal/mood_light.h"
#include "hal/save.h"
#include "pet.h"
#include "ui/app.h"
#include "ui/gfx.h"

namespace {

pet::Pet thePet;
constexpr uint32_t kDefaultEpoch = 1797062400;  // 2026-12-12 08:00 UTC, used only for a brand-new pet

const char* resetReasonName(esp_reset_reason_t r) {
  switch (r) {
    case ESP_RST_POWERON: return "power-on";
    case ESP_RST_EXT: return "external";
    case ESP_RST_SW: return "software";
    case ESP_RST_PANIC: return "panic";
    case ESP_RST_INT_WDT: return "int-wdt";
    case ESP_RST_TASK_WDT: return "task-wdt";
    case ESP_RST_WDT: return "other-wdt";
    case ESP_RST_DEEPSLEEP: return "deep-sleep";
    case ESP_RST_BROWNOUT: return "brownout";
    default: return "other";
  }
}

// The wall clock survives resets and flashing in RTC memory (kept while the board has power);
// only a real power loss loses it. Then we continue from the last saved time, marked approximate.
RTC_NOINIT_ATTR uint32_t rtcMagic, rtcEpoch, rtcClock;
constexpr uint32_t kRtcMagic = 0x50424C54;  // 'PBLT'
bool rtcValid() { return rtcMagic == (kRtcMagic ^ rtcEpoch) && rtcEpoch > 1700000000u && rtcClock <= 2; }
void keepClock() {
  static uint32_t lastMs = 0;
  uint32_t ms = millis();
  if (ms - lastMs < 1000) return;
  lastMs = ms;
  rtcEpoch = uint32_t(time(nullptr));
  rtcClock = uint32_t(thePet.s.settings.clock);
  rtcMagic = kRtcMagic ^ rtcEpoch;
  static uint32_t lastNvsMs = 0;  // and every 10 minutes in flash, for resets that clear RTC memory too
  if (!lastNvsMs || ms - lastNvsMs >= 600000) {  // every 10 min (user: spares the flash)
    lastNvsMs = ms;
    Preferences p;
    p.begin("clk", false);
    p.putUInt("e", rtcEpoch);
    p.end();
  }
}

uint32_t flashClock() {
  Preferences p;
  p.begin("clk", true);
  uint32_t e = p.getUInt("e", 0);
  p.end();
  return e;
}

void setEpoch(uint32_t e) {
  timeval tv{time_t(e), 0};
  settimeofday(&tv, nullptr);
}

char lineBuf[64];
size_t lineLen = 0;

void pollConsole() {
  while (Serial.available()) {
    char c = char(Serial.read());
    if (c == '\r') continue;
    if (c == '\n') {
      lineBuf[lineLen] = 0;
      if (lineLen) app::consoleLine(lineBuf);
      lineLen = 0;
    } else if (lineLen < sizeof(lineBuf) - 1) {
      lineBuf[lineLen++] = c;
    }
  }
}

}  // namespace

void setup() {
  pinMode(pins::SPEAKER, INPUT_PULLDOWN);  // speaker removed; keep the pin quiet
  buttons::begin();
  Serial.begin(115200);
  delay(50);
  Serial.printf("\n\nPebblit (built %s %s)\n", __DATE__, __TIME__);
  Serial.printf("reset reason: %s, cpu %lu MHz\n", resetReasonName(esp_reset_reason()),
                (unsigned long)getCpuFrequencyMhz());

  hal::moodLight().begin();
  bool ok = display::begin();
  gfx::loadPalette();
  Serial.printf("display: %s\n", ok ? "ok" : "FAIL");

  save::begin();
  save::LoadResult lr = save::load(thePet.s);
  bool havePet = lr == save::LoadResult::Ok;
  if (havePet) {
    pet::sanitize(thePet.s);  // CRC-valid is not the same as in range
    save::mergeJournalForms(thePet.s);  // the Forms collection includes every past life in the Journal
    thePet.giveAllFormsGift();          // a collection completed by that pays its +30 once
  }
  Serial.printf("save: %s (seq %lu)\n",
                lr == save::LoadResult::Ok ? "loaded" : lr == save::LoadResult::Empty ? "empty" : "CORRUPT, kept in 'corrupt'",
                (unsigned long)save::lastSeq());
  if (!havePet) {
    thePet.s = pet::PetState();
    thePet.seed((uint64_t(esp_random()) << 32) | esp_random(), (uint64_t(esp_random()) << 32) | esp_random());
    thePet.s.lastSimEpoch = kDefaultEpoch;
    if (lr == save::LoadResult::Corrupt) save::forgetKnown();  // its souvenirs are gone: friends may bring some again
  }
  if (havePet && thePet.s.stage != pet::Stage::Dewstone) {  // a pet from before personalities: give it a leaning
    bool neutral = true;
    for (uint8_t t : thePet.s.traits) neutral &= t == 50;
    if (neutral) thePet.s.traits[thePet.rand(5)] = 65;
  }
  // Clock at boot (user 2026-12-13: never ask after a reset). A reset or flash keeps power, so the RTC
  // copy is a few seconds behind: keep its state. After a power loss we continue from the last save,
  // marked approximate ("~"); WiFi sync or Settings -> Clock corrects it, and the gap is never simulated.
  if (rtcValid() && rtcEpoch + 5 >= thePet.s.lastSimEpoch) {
    setEpoch(rtcEpoch + 3);  // roughly the reset time
    auto rc = pet::ClockState(rtcClock);
    if (uint8_t(rc) > uint8_t(thePet.s.settings.clock)) thePet.s.settings.clock = rc;
    Serial.printf("clock: kept across reset (%lu)\n", (unsigned long)rtcEpoch);
  } else {
    uint32_t fe = flashClock(), e = thePet.s.lastSimEpoch;
    if (fe > e && havePet) {
      e = fe + 300;  // last 10-minute mark + about half of it
      thePet.onClockStepped(thePet.s.lastSimEpoch, e);  // the pet resumes from its save: a guessed gap is not lived
    }
    setEpoch(e);
    if (havePet && thePet.s.settings.clock == pet::ClockState::Known) thePet.s.settings.clock = pet::ClockState::Approx;
    Serial.printf("clock: from flash (%lu), approximate\n", (unsigned long)e);
  }

  app::begin(thePet, havePet);
  Serial.printf("heap: free %lu, largest %lu\n", (unsigned long)ESP.getFreeHeap(),
                (unsigned long)heap_caps_get_largest_free_block(MALLOC_CAP_8BIT));
  Serial.println("console: type 'help'");
}

void loop() {
  pollConsole();
  app::update(millis());
  keepClock();
  delay(2);
}
