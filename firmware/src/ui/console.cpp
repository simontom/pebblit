#include "ui_internal.h"

#include <Arduino.h>

#include <cstdio>
#include <cstdlib>
#include <cstring>

#include "hal/display.h"
#include "hal/mood_light.h"
#include "hal/net.h"
#include "hal/save.h"

namespace app {

namespace {

using pet::Season;
using pet::Stage;
using pet::Weather;

void cmdSet(AppContext& c, const char* arg, long v) {
  auto& s = c.pet->s;
  uint8_t val = uint8_t(v < 0 ? 0 : v > 255 ? 255 : v);
  if (!std::strcmp(arg, "full")) s.full = val;
  else if (!std::strcmp(arg, "joy")) s.joy = val;
  else if (!std::strcmp(arg, "clean")) s.clean = val;
  else if (!std::strcmp(arg, "energy")) s.energy = val;
  else if (!std::strcmp(arg, "health")) s.health = val;
  else if (!std::strcmp(arg, "bond")) s.bond = val;
  else if (!std::strcmp(arg, "sick")) s.sick = val;
  else if (!std::strcmp(arg, "dormant")) { s.health = 0; c.pet->tick(); }
  else if (!std::strcmp(arg, "wander")) { s.dormant = val != 0; s.wanderedOff = val != 0; }
  else if (!std::strcmp(arg, "stage")) {
    s.stage = Stage(val % pet::kStageCount);
    if (pet::isAdult(s.stage)) {
      s.adultForm = s.stage;
      c.pet->raiseForm(s.stage);
    }
    startAnim(c, Anim::Evolve);
  } else if (!std::strcmp(arg, "adultdays")) {
    s.stageLivedMin = uint32_t(val) * 1440;
    c.sendOffAsked = false;
  } else if (!std::strcmp(arg, "dew")) {
    s.dew = uint16_t(val);
  } else if (!std::strcmp(arg, "beds")) {  // owned-beds bitmask (the Moss Bed stays owned); resets to it
    s.ownedBeds = uint8_t((val & ((1u << pet::rules::kBedCount) - 1u)) | 1u);
    s.bedStyle = 0;
  } else if (!std::strcmp(arg, "souvenirs")) {  // bitmask, e.g. 1023 = all ten (for testing the shelf)
    s.souvenirs = uint16_t(uint32_t(v) & ((1u << pet::rules::kSouvenirCount) - 1u));
  } else if (!std::strcmp(arg, "forms")) {  // Forms bitmask, 63 = all six; clears the paid +30 so it can be tested again
    s.formsRaised = uint8_t(val & pet::rules::kFormsMask);
  } else if (!std::strcmp(arg, "bed")) {
    uint8_t id = uint8_t(val % pet::rules::kBedCount);
    s.bedStyle = id;
    s.ownedBeds |= uint8_t(1u << id);
  } else {
    Serial.println("set full|joy|clean|energy|health|bond|sick|dormant|stage|dew|bed|beds|souvenirs|forms <v>");
    return;
  }
  markDirty(true);
  printStat(c);
}

void cmdDo(AppContext& c, const char* line) {
  char what[10] = "";
  std::sscanf(line, "%*s %9s", what);
  uint32_t now = millis();
  c.lastInputMs = now;
  c.scene = Scene::Home;
  if (!std::strcmp(what, "nuzzle")) react(c, c.pet->nuzzle(), Anim::Happy, now);
  else if (!std::strcmp(what, "pat")) patPat(c, now);  // as if the case were double-tapped
  else if (!std::strcmp(what, "brush")) react(c, c.pet->brushSweep(), Anim::Brush, now);
  else if (!std::strcmp(what, "tea")) react(c, c.pet->mend(), Anim::Tea, now);
  else if (!std::strcmp(what, "cracker")) react(c, c.pet->feedCracker(), Anim::Eat, now);
  else if (!std::strcmp(what, "rain")) react(c, c.pet->feedRaindrop(), Anim::Snack, now);
  else if (!std::strcmp(what, "bed")) react(c, c.pet->tuckIntoBed(), Anim::Tuck, now);
  else if (!std::strcmp(what, "read")) react(c, c.pet->readBook(), Anim::Read, now);
  Serial.println(c.toast);
}

void cmdGo(AppContext& c, const char* line) {
  char where[12] = "";
  std::sscanf(line, "%*s %11s", where);
  uint32_t now = millis();
  c.lastInputMs = now;
  if (!std::strcmp(where, "lift")) startGameScene(c, Scene::Lift, now);
  else if (!std::strcmp(where, "dance")) startGameScene(c, Scene::Dance, now);
  else if (!std::strcmp(where, "drip")) startGameScene(c, Scene::Drip, now);
  else if (!std::strcmp(where, "skip")) startGameScene(c, Scene::Skip, now);
  else if (!std::strcmp(where, "lamb")) startGameScene(c, Scene::Lamb, now);
  else if (!std::strcmp(where, "echo")) startGameScene(c, Scene::Echo, now);
  else if (!std::strcmp(where, "leaves")) startGameScene(c, Scene::Leaves, now);
  else if (!std::strcmp(where, "status")) enterStatus(c);
  else if (!std::strcmp(where, "forms")) { enterStatus(c); c.statusPage = kStatusFormsPage; }
  else if (!std::strcmp(where, "settings")) enterSettings(c);
  else if (!std::strcmp(where, "shop")) enterShop(c);
  else if (!std::strcmp(where, "bed")) enterBed(c);
  else c.scene = Scene::Home;
  Serial.println("ok");
}

void cmdShot() {  // framebuffer as hex: "SHOT", 256 LUT rgb, then 160x128 indices
  Serial.println("SHOT");
  char hx[3];
  for (int i = 0; i < 256; ++i) {
    uint8_t r, g, b;
    display::lutRgb(uint8_t(i), r, g, b);
    Serial.printf("%02x%02x%02x", r, g, b);
  }
  Serial.println();
  for (int y = 0; y < display::H; ++y) {
    for (int x = 0; x < display::W; ++x) {
      std::snprintf(hx, sizeof(hx), "%02x", display::fb[y * display::W + x]);
      Serial.write(hx, 2);
    }
    Serial.println();
  }
  Serial.println("END");
}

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

void cmdWarp(AppContext& c, const char* arg) {
  long mins = std::atol(arg);
  for (long i = 0; i < mins; ++i) {
    c.pet->tick();
    if (i % 60 == 59 || i == mins - 1) {
      Serial.printf("  +%ld min: ", i + 1);
      printStat(c);
    }
  }
  markDirty(true);
}

void cmdBtn(AppContext& c, const char* line) {  // virtual button: btn l|m|r [long|hold|release]
  char which[4] = "", how[8] = "";
  std::sscanf(line, "%*s %3s %7s", which, how);
  Btn b = which[0] == 'l' ? Btn::L : which[0] == 'r' ? Btn::R : Btn::M;
  Kind k = !std::strcmp(how, "long") ? Kind::Long : !std::strcmp(how, "repeat") ? Kind::Repeat
         : !std::strcmp(how, "hold") ? Kind::HoldStart : !std::strcmp(how, "release") ? Kind::HoldEnd : Kind::Short;
  if (k == Kind::Short && (c.scene == Scene::Dance || c.scene == Scene::Lamb ||
                          ((c.scene == Scene::Lift || c.scene == Scene::Skip) && b == Btn::M))) {
    pushEvent(b, Kind::Down);
  } else {
    pushEvent(b, k);
  }
  Serial.println("ok");
}

void cmdTime(AppContext& c, const char* arg) {
  auto& s = c.pet->s;
  uint32_t e = uint32_t(std::strtoul(arg, nullptr, 10));
  uint32_t old = nowEpoch();
  setEpoch(e);
  c.pet->onClockStepped(old, e);
  s.settings.clock = pet::ClockState::Known;
  if (c.scene == Scene::ClockSet) c.scene = s.stage == Stage::Dewstone ? Scene::Hatch : Scene::Home;
  markDirty(true);
  Serial.printf("clock set to %lu (rebased)\n", (unsigned long)e);
}

void cmdSave(const AppContext& c, const char* arg) {
  if (!std::strcmp(arg, "dump")) {
    static uint8_t buf[512];
    size_t len = save::encode(c.pet->s, buf, sizeof(buf));
    Serial.printf("save (%u bytes): ", unsigned(len));
    for (size_t i = 0; i < len; ++i) Serial.printf("%02x", buf[i]);
    Serial.println();
  } else {
    if (forceSave()) Serial.printf("saved seq %lu\n", (unsigned long)save::lastSeq());
    else Serial.println("save FAILED (will retry in 30 s)");
  }
}

// wifi                  list saved networks (never passwords)
// wifi <ssid> [pass]    add / update one       wifi forget <ssid|all>
void cmdWifi(const char* line) {
  char a[33] = "", b[65] = "";
  int n = std::sscanf(line, "%*s %32s %64s", a, b);
  if (n >= 1 && !std::strcmp(a, "forget")) {
    if (!std::strcmp(b, "all")) net::forgetAllCreds();
    Serial.printf("wifi: %s\n", !std::strcmp(b, "all") || net::forgetCred(b) ? "forgotten" : "not saved");
  } else if (n >= 1) {
    Serial.printf("wifi: %s '%s'\n", net::addCred(a, b) ? "saved" : "NOT saved (invalid or 5 saved)", a);
  } else {
    Serial.printf("wifi: %u saved (MAC %s)\n", net::credCount(), net::macAddr());
    for (uint8_t i = 0; i < net::credCount(); ++i) Serial.printf("  %u: %s\n", i, net::credSsid(i));
  }
  std::memset(b, 0, sizeof(b));
}

}  // namespace

void printStat(const AppContext& c) {
  const auto& s = c.pet->s;
  Serial.printf("%s '%s' full %u joy %u clean %u energy %u health %u bond %u | sleep %d sick %d dormant %d armed %d imm %u\n",
                pet::stageName(s.stage), s.name, s.full, s.joy, s.clean, s.energy, s.health, s.bond, int(s.sleep),
                s.sick, s.dormant, s.armed, s.immunityMin);
  Serial.printf("  need %s (+%u) | lived %lu min, stage %lu min | ledger answered %u unanswered %u | epoch %lu clock %d | %s%s %s%s\n",
                pet::needName(c.pet->topNeed()), c.pet->needCount(), (unsigned long)s.totalLivedMin,
                (unsigned long)s.stageLivedMin, s.ledger.answered, s.ledger.unanswered, (unsigned long)nowEpoch(),
                int(s.settings.clock), pet::seasonName(c.pet->season()), c.pet->seasonOverridden() ? "*" : "",
                pet::weatherName(c.pet->weather()), c.pet->weatherOverridden() ? "*" : "");
  Serial.printf("  dew %u | souvenirs %u (mask) | beds %u (mask) | forms %u/6 (mask %u) | moment %s\n", s.dew, s.souvenirs,
                s.ownedBeds, c.pet->formsRaisedCount(), s.formsRaised, pet::momentName(c.pet->moment()));
}

// portal [open]: opens WiFi & phone, or prints the page URL with the pairing key. USB serial means
// physical access, like the screen that shows the same key.
void cmdPortal(AppContext& c, const char* arg) {
  if (!std::strcmp(arg, "open") && !portalActive()) openPhonePortal(c, millis());
  if (!portalActive()) return (void)Serial.println("portal: closed");
  const char* ip = net::link() == net::Link::Direct ? "192.168.4.1" : net::localIp();
  Serial.printf("portal: http://%s/#%s rejected %u\n", ip, portalKeyText(), unsigned(portalRejected()));
}

void consoleLine(const char* line) {
  AppContext& c = ctx();
  char cmd[16] = "";
  char arg[24] = "";
  long v = 0;
  int n = std::sscanf(line, "%15s %23s %ld", cmd, arg, &v);
  if (!std::strcmp(cmd, "stat")) {
    printStat(c);
  } else if (!std::strcmp(cmd, "set") && n == 3) {
    cmdSet(c, arg, v);
  } else if ((!std::strcmp(cmd, "warp") || !std::strcmp(cmd, "ff")) && n >= 2) {
    cmdWarp(c, arg);
  } else if (!std::strcmp(cmd, "btn")) {
    cmdBtn(c, line);
  } else if (!std::strcmp(cmd, "do")) {  // care actions for testing: do nuzzle|pat|brush|tea|cracker|rain|bed
    cmdDo(c, line);
  } else if (!std::strcmp(cmd, "visit")) {  // visit sheep|dino|none|auto (auto = by the clock)
    char who[8] = "";
    std::sscanf(line, "%*s %7s", who);
    c.visitOverride = !std::strcmp(who, "sheep") ? 1 : !std::strcmp(who, "dino") ? 2 : !std::strcmp(who, "none") ? 0 : -1;
    c.greetedVisitSlot = 0;
    Serial.println(pet::visitorName(currentVisit(c).who));
  } else if (!std::strcmp(cmd, "taplog")) {  // taplog on|off: print each pat-pat decision (tuning)
    char onOff[4] = "";
    std::sscanf(line, "%*s %3s", onOff);
    c.tapLog = !std::strcmp(onOff, "on");
    c.tapLogSeq = c.motion.tapTrace().seq;
    Serial.println(c.tapLog ? "taplog on" : "taplog off");
  } else if (!std::strcmp(cmd, "go")) {  // jump to a scene for testing: go home|lift|dance|echo|leaves|skip|lamb|status|settings|shop|bed
    cmdGo(c, line);
  } else if (!std::strcmp(cmd, "shot")) {
    cmdShot();
  } else if (!std::strcmp(cmd, "perf")) {  // frame timing since the last `perf` (CPU clock headroom)
    printFrameStats(millis());
  } else if (!std::strcmp(cmd, "heap")) {
    Serial.printf("free %lu, largest %lu, min %lu\n", (unsigned long)ESP.getFreeHeap(),
                  (unsigned long)heap_caps_get_largest_free_block(MALLOC_CAP_8BIT), (unsigned long)ESP.getMinFreeHeap());
  } else if (!std::strcmp(cmd, "time") && n >= 2) {
    cmdTime(c, arg);
  } else if (!std::strcmp(cmd, "led")) {
    hal::moodLight().set(!std::strcmp(arg, "on") ? hal::MoodPattern::Test : !std::strcmp(arg, "need") ? hal::MoodPattern::NeedPulse
                         : !std::strcmp(arg, "sick") ? hal::MoodPattern::SickPulse : hal::MoodPattern::Off);
  } else if (!std::strcmp(cmd, "save")) {
    cmdSave(c, arg);
  } else if (!std::strcmp(cmd, "wifi")) {
    cmdWifi(line);
  } else if (!std::strcmp(cmd, "portal")) {
    cmdPortal(c, arg);
  } else if (!std::strcmp(cmd, "ntp")) {
    if (net::busy()) {
      Serial.println("ntp: busy (portal open)");
    } else {
      c.syncRequested = true;
      net::startSync();
      Serial.println("ntp: syncing...");
    }
  } else if (!std::strcmp(cmd, "imu")) {
    const auto& cal = c.motion.cal();
    Serial.printf("acc mg: %d %d %d, lean %d, face-down %d, cal valid %d tilt axis %d sign %d up axis %d sign %d\n",
                  c.lastAcc[0], c.lastAcc[1], c.lastAcc[2], c.motion.lean(), c.motion.faceDown(),
                  int(cal.valid), int(cal.tiltAxis), int(cal.tiltSign), int(cal.upAxis), int(cal.upSign));
  } else if (!std::strcmp(cmd, "hatch")) {
    c.pet->hatch();
    if (c.scene == Scene::Hatch) c.scene = Scene::Home;
    markDirty(true);
  } else if (!std::strcmp(cmd, "weather")) {
    cmdWeather(c, arg, n);
  } else if (!std::strcmp(cmd, "season")) {
    cmdSeason(c, arg, n);
  } else if (!std::strcmp(cmd, "moment")) {
    cmdMoment(c, arg, n);
  } else if (!std::strcmp(cmd, "rng") && n >= 2) {
    uint64_t seed = std::strtoull(arg, nullptr, 0);
    c.gameRng.seed_(seed, 0xda3e39cb94b95bdbULL);
    Serial.printf("game rng seeded: %llu\n", (unsigned long long)seed);
  } else if (!std::strcmp(cmd, "reset")) {
    save::erase();
    ESP.restart();
  } else {
    Serial.println("commands: stat | set <stat> <v> | warp <min> | heap | perf | time <epoch> | led on|need|sick|off |"
                   " save [dump] | hatch | reset | visit sheep|dino|none|auto | imu | taplog on|off | wifi [<ssid> <pass>|forget <ssid|all>] | ntp | portal [open] |"
                   " weather [clear|mist|rain|storm|snow|auto] | season [spring|summer|autumn|winter|auto] | moment [<name>|none|auto|reset] | rng <seed>");
  }
}

}  // namespace app
