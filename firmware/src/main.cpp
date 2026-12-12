// Pebblit - an original virtual pet for the LilyGO TTGO TS v1.4.
// Boot: pins -> display -> load save -> clock-set screen (pre-filled) -> Home (or the Dewstone hatch).
#include <Arduino.h>
#include <esp_system.h>
#include <sys/time.h>

#include "board_pins.h"
#include "hal/buttons.h"
#include "hal/display.h"
#include "hal/led.h"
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

  led::begin();
  bool ok = display::begin();
  gfx::loadPalette();
  Serial.printf("display: %s\n", ok ? "ok" : "FAIL");

  save::begin();
  save::LoadResult lr = save::load(thePet.s);
  bool havePet = lr == save::LoadResult::Ok;
  Serial.printf("save: %s (seq %lu)\n",
                lr == save::LoadResult::Ok ? "loaded" : lr == save::LoadResult::Empty ? "empty" : "CORRUPT, kept in 'corrupt'",
                (unsigned long)save::lastSeq());
  if (!havePet) {
    thePet.s = pet::PetState();
    thePet.seed((uint64_t(esp_random()) << 32) | esp_random(), (uint64_t(esp_random()) << 32) | esp_random());
    thePet.s.lastSimEpoch = kDefaultEpoch;
  }
  if (havePet && thePet.s.stage != pet::Stage::Dewstone) {  // a pet from before personalities: give it a leaning
    bool neutral = true;
    for (uint8_t t : thePet.s.traits) neutral &= t == 50;
    if (neutral) thePet.s.traits[thePet.rand(5)] = 65;
  }
  // No RTC across power loss: the clock restarts at the last saved time; the clock-set screen
  // then rebases it, so the gap is never simulated (4.7).
  setEpoch(thePet.s.lastSimEpoch);
  if (havePet && thePet.s.settings.clock == pet::ClockState::Known) thePet.s.settings.clock = pet::ClockState::Approx;

  app::begin(thePet, havePet);
  Serial.printf("heap: free %lu, largest %lu\n", (unsigned long)ESP.getFreeHeap(),
                (unsigned long)heap_caps_get_largest_free_block(MALLOC_CAP_8BIT));
  Serial.println("console: type 'help'");
}

void loop() {
  pollConsole();
  app::update(millis());
  delay(2);
}
