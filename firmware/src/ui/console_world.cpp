// Console commands for the riverbank's calendar and sky: weather, season, moment.
#include "ui_internal.h"

#include <Arduino.h>

#include <cstring>

namespace app {

using pet::Season;
using pet::Weather;

void cmdWeather(AppContext& c, const char* arg, int n) {
  if (n >= 2) {
    int8_t ov = -2;
    if (!std::strcmp(arg, "auto")) ov = -1;
    else if (!std::strcmp(arg, "clear")) ov = int8_t(Weather::Clear);
    else if (!std::strcmp(arg, "mist")) ov = int8_t(Weather::Mist);
    else if (!std::strcmp(arg, "rain")) ov = int8_t(Weather::Rain);
    else if (!std::strcmp(arg, "storm")) ov = int8_t(Weather::Storm);
    else if (!std::strcmp(arg, "snow")) ov = int8_t(Weather::Snow);
    if (ov >= -1) {
      c.pet->setWeatherOverride(ov);
      resetWeatherFx(c, c.pet->weather());
      uint32_t now = millis();
      c.lastInputMs = now;
      if (c.screenOn && c.scene == Scene::Home) showToast(c, weatherToast(c.pet->weather()), now);
      Serial.printf("weather: %s (%s)\n", pet::weatherName(c.pet->weather()),
                    c.pet->weatherOverridden() ? "manual" : "auto");
    } else {
      Serial.println("usage: weather clear|mist|rain|storm|snow|auto");
    }
  } else {
    Serial.printf("weather: %s (%s) | season: %s (%s)\n", pet::weatherName(c.pet->weather()),
                  c.pet->weatherOverridden() ? "manual" : "auto", pet::seasonName(c.pet->season()),
                  c.pet->seasonOverridden() ? "manual" : "auto");
  }
}

void cmdSeason(AppContext& c, const char* arg, int n) {
  if (n >= 2) {
    int8_t ov = -2;
    if (!std::strcmp(arg, "auto")) ov = -1;
    else if (!std::strcmp(arg, "spring")) ov = int8_t(Season::Spring);
    else if (!std::strcmp(arg, "summer")) ov = int8_t(Season::Summer);
    else if (!std::strcmp(arg, "autumn")) ov = int8_t(Season::Autumn);
    else if (!std::strcmp(arg, "winter")) ov = int8_t(Season::Winter);
    if (ov >= -1) {
      c.pet->setSeasonOverride(ov);
      c.lastInputMs = millis();
      Serial.printf("season: %s (%s) | weather: %s (%s)\n", pet::seasonName(c.pet->season()),
                    c.pet->seasonOverridden() ? "manual" : "auto", pet::weatherName(c.pet->weather()),
                    c.pet->weatherOverridden() ? "manual" : "auto");
    } else {
      Serial.println("usage: season spring|summer|autumn|winter|auto");
    }
  } else {
    Serial.printf("season: %s (%s)\n", pet::seasonName(c.pet->season()),
                  c.pet->seasonOverridden() ? "manual" : "auto");
  }
}

// moment <name>|none|auto: shows a calendar moment's scene (no gift); moment reset: this year's gifts again
void cmdMoment(AppContext& c, const char* arg, int n) {
  static const char* const kNames[pet::kMomentCount + 1] = {"none",   "solstice",  "feast",
                                                            "yearsend", "spring", "midsummer", "autumn"};
  if (n >= 2 && !std::strcmp(arg, "reset")) {
    c.pet->s.settings.momentMask = 0;
    c.pet->s.settings.momentYear = 0;
    markDirty(true);
  } else if (n >= 2) {
    int8_t ov = -2;
    if (!std::strcmp(arg, "auto")) ov = -1;
    for (int i = 0; i <= pet::kMomentCount; ++i)
      if (!std::strcmp(arg, kNames[i])) ov = int8_t(i);
    if (ov < -1) {
      Serial.println("usage: moment solstice|feast|yearsend|spring|midsummer|autumn|none|auto|reset");
      return;
    }
    c.pet->setMomentOverride(ov);
    c.lastInputMs = millis();
    markDirty(true);
  }
  Serial.printf("moment: %s (%s) | year %u mask %u\n", pet::momentName(c.pet->moment()),
                c.pet->momentOverridden() ? "manual" : "auto", c.pet->s.settings.momentYear, c.pet->s.settings.momentMask);
}

}  // namespace app
