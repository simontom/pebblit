#include "ui_internal.h"

#include <Arduino.h>

#include <cstdio>
#include <cstdlib>
#include <cstring>

#include "gestures.h"
#include "hal/buttons.h"
#include "hal/display.h"
#include "hal/imu.h"
#include "hal/led.h"
#include "hal/net.h"
#include "hal/save.h"

namespace app {

namespace {

using pet::Season;
using pet::Stage;
using pet::Weather;

AppContext g_ctx;

// ---------------------------------------------------------------- input (gesture layer)
pet::InputGestures gestures;  // tested in test/test_gestures
Ev queue[8];
uint8_t qHead = 0, qLen = 0;
bool swallowNextLeftShort = false;

void pollGestures(uint32_t now) {
  buttons::poll(now);
  bool flip = isFlipped(g_ctx);
  bool lHeld = buttons::held(flip ? buttons::RIGHT : buttons::LEFT);
  bool mHeld = buttons::held(buttons::MID);
  bool rHeld = buttons::held(flip ? buttons::LEFT : buttons::RIGHT);
  gestures.update(now, lHeld, mHeld, rHeld);
  pet::InputEvent ie;
  while (gestures.next(ie)) {
    g_ctx.motion.buttonEdge(now);
    Btn b = Btn(uint8_t(ie.button));
    switch (ie.press) {
      case pet::Press::Down:
        g_ctx.lastInputMs = now;  // any press keeps the screen on (counted from the last activity)
        if (b == Btn::M) { g_ctx.midDown = true; g_ctx.midLongFired = false; g_ctx.midDownMs = now; }
        if (b == Btn::R) { g_ctx.rightDown = true; g_ctx.rightDownMs = now; }
        if (g_ctx.screenOn) pushEvent(b, Kind::Down);
        break;
      case pet::Press::Up:
        if (b == Btn::M) g_ctx.midDown = false;
        if (b == Btn::R) g_ctx.rightDown = false;
        break;
      case pet::Press::Short:
        if (b == Btn::L && swallowNextLeftShort) { swallowNextLeftShort = false; break; }
        pushEvent(b, Kind::Short);
        break;
      case pet::Press::Long: g_ctx.midLongFired = true; pushEvent(b, Kind::Long); break;
      case pet::Press::Repeat: pushEvent(b, Kind::Repeat); break;
      case pet::Press::NuzzleStart: pushEvent(b, Kind::HoldStart); break;
      case pet::Press::NuzzleEnd: swallowNextLeftShort = true; pushEvent(b, Kind::HoldEnd); break;
      default: break;
    }
  }
}

bool popEvent(Ev& e) {
  if (!qLen) return false;
  e = queue[qHead];
  qHead = (qHead + 1) % 8;
  --qLen;
  return true;
}

// ---------------------------------------------------------------- scenes: input
void handle(const Ev& e, uint32_t now) {
  bool inGame = sceneTraits(g_ctx.scene).isGame;
  if (e.k == Kind::Down && !inGame) return;
  if (e.k != Kind::Down) g_ctx.pet->input();
  switch (g_ctx.scene) {
    case Scene::Home:
    case Scene::WakeAsk:
    case Scene::SendOff:
    case Scene::Carousel:
    case Scene::Pantry:
    case Scene::Brush:
    case Scene::Shop:
      handleCareScene(g_ctx, e, now);
      break;
    case Scene::PlayPick:
    case Scene::Leaves:
    case Scene::Echo:
    case Scene::Lift:
    case Scene::Dance:
    case Scene::Drip:
      handleGameScene(g_ctx, e, now);
      break;
    case Scene::Status:
      handleStatus(g_ctx, e, now);
      break;
    case Scene::Hatch:
    case Scene::Name:
    case Scene::ClockSet:
    case Scene::Settings:
    case Scene::ResetAsk:
    case Scene::WifiSetup:
    case Scene::MotionSetup:
      handleSetupScene(g_ctx, e, now);
      break;
  }
}

// ---------------------------------------------------------------- save policy
void maybeSave(uint32_t now) {
  bool due = g_ctx.dirty && (g_ctx.urgentSave || now - g_ctx.dirtySinceMs > 10000);
  if (!due && now - g_ctx.lastSaveMs > 300000 && g_ctx.dirty) due = true;
  if (!due) return;
  if (save::store(g_ctx.pet->s)) {
    g_ctx.dirty = g_ctx.urgentSave = false;
    g_ctx.lastSaveMs = now;
  }
}

// ---------------------------------------------------------------- console
void printStat() {
  const auto& s = g_ctx.pet->s;
  Serial.printf("%s '%s' full %u joy %u clean %u energy %u health %u bond %u | sleep %d sick %d dormant %d armed %d imm %u\n",
                pet::stageName(s.stage), s.name, s.full, s.joy, s.clean, s.energy, s.health, s.bond, int(s.sleep),
                s.sick, s.dormant, s.armed, s.immunityMin);
  Serial.printf("  need %s (+%u) | lived %lu min, stage %lu min | ledger answered %u unanswered %u | epoch %lu clock %d | %s%s %s%s\n",
                pet::needName(g_ctx.pet->topNeed()), g_ctx.pet->needCount(), (unsigned long)s.totalLivedMin,
                (unsigned long)s.stageLivedMin, s.ledger.answered, s.ledger.unanswered, (unsigned long)nowEpoch(),
                int(s.settings.clock), pet::seasonName(g_ctx.pet->season()), g_ctx.pet->seasonOverridden() ? "*" : "",
                pet::weatherName(g_ctx.pet->weather()), g_ctx.pet->weatherOverridden() ? "*" : "");
}

}  // namespace

// ---------------------------------------------------------------- internal core helpers
AppContext& ctx() { return g_ctx; }

void swallowHeldButtons(AppContext& c) {
  gestures.swallowHeld();
  c.rightDown = false;
  c.midDown = false;
}

void setScene(AppContext& c, Scene next, uint32_t nowMs, bool swallowHeld) {
  c.scene = next;
  (void)nowMs;
  if (swallowHeld) swallowHeldButtons(c);
}

void pushEvent(Btn b, Kind k) {
  if (qLen < 8) queue[(qHead + qLen++) % 8] = {b, k};
}

void sleepScreenNow(AppContext& c) {
  swallowHeldButtons(c);
  c.screenOn = false;
  c.nuzzling = false;
  c.peekUntilMs = 0;
  display::sleep(true);
  if (c.pet) c.pet->setScreenOn(false);
  forceSave();
}

// ---------------------------------------------------------------- public
pet::Pet& thePet() { return *g_ctx.pet; }

void markDirty(bool urgent) {
  if (!g_ctx.dirty) g_ctx.dirtySinceMs = millis();
  g_ctx.dirty = true;
  g_ctx.urgentSave |= urgent;
}

void forceSave() {
  markDirty(true);
  maybeSave(millis());
}

void showClockSet() { enterClockSet(g_ctx); }

void begin(pet::Pet& p, bool havePet) {
  g_ctx.pet = &p;
  g_ctx.gameRng.seed_((uint64_t(esp_random()) << 32) | esp_random(), (uint64_t(esp_random()) << 32) | esp_random());
  display::setFlipped(isFlipped(g_ctx));
  bool imuOk = imu::begin();
  pet::ImuCal cal;
  if (imuOk && imu::loadCal(cal)) g_ctx.motion.setCal(cal);
  Serial.printf("imu: %s, motion setup %s\n", imuOk ? "ok" : "not found", cal.valid ? "loaded" : "not done");
  net::begin();
  if (net::haveCreds()) net::startSync();  // the clock screen closes by itself when this succeeds
  g_ctx.lastInputMs = millis();
  // Ask for the time only when it is truly unknown (a brand-new board); otherwise carry on.
  bool unknown = g_ctx.pet->s.settings.clock == pet::ClockState::None;
  if (!havePet) {
    g_ctx.scene = Scene::Hatch;
    g_ctx.hatchPhase = 0;
  } else {
    g_ctx.scene = Scene::Home;
    greet(g_ctx, millis());
  }
  if (unknown) showClockSet();
}

void consoleLine(const char* line) {
  char cmd[16] = "";
  char arg[16] = "";
  long v = 0;
  int n = sscanf(line, "%15s %15s %ld", cmd, arg, &v);
  auto& s = g_ctx.pet->s;
  if (!strcmp(cmd, "stat")) {
    printStat();
  } else if (!strcmp(cmd, "set") && n == 3) {
    uint8_t val = uint8_t(v < 0 ? 0 : v > 255 ? 255 : v);
    if (!strcmp(arg, "full")) s.full = val;
    else if (!strcmp(arg, "joy")) s.joy = val;
    else if (!strcmp(arg, "clean")) s.clean = val;
    else if (!strcmp(arg, "energy")) s.energy = val;
    else if (!strcmp(arg, "health")) s.health = val;
    else if (!strcmp(arg, "bond")) s.bond = val;
    else if (!strcmp(arg, "sick")) s.sick = val;
    else if (!strcmp(arg, "dormant")) { s.health = 0; g_ctx.pet->tick(); }
    else if (!strcmp(arg, "wander")) { s.dormant = val != 0; s.wanderedOff = val != 0; }
    else if (!strcmp(arg, "stage")) { s.stage = Stage(val % 8); if (pet::isAdult(s.stage)) s.adultForm = s.stage; startAnim(g_ctx, Anim::Evolve); }
    else if (!strcmp(arg, "adultdays")) { s.stageLivedMin = uint32_t(val) * 1440; g_ctx.sendOffAsked = false; }
    else if (!strcmp(arg, "dew")) { s.dew = uint16_t(val); }
    else { Serial.println("set full|joy|clean|energy|health|bond|sick|dormant|stage <v>"); return; }
    markDirty(true);
    printStat();
  } else if ((!strcmp(cmd, "warp") || !strcmp(cmd, "ff")) && n >= 2) {
    long mins = atol(arg);
    for (long i = 0; i < mins; ++i) {
      g_ctx.pet->tick();
      if (i % 60 == 59 || i == mins - 1) {
        Serial.printf("  +%ld min: ", i + 1);
        printStat();
      }
    }
    markDirty(true);
  } else if (!strcmp(cmd, "btn")) {  // virtual button: btn l|m|r [long|hold|release]
    char which[4] = "", how[8] = "";
    sscanf(line, "%*s %3s %7s", which, how);
    Btn b = which[0] == 'l' ? Btn::L : which[0] == 'r' ? Btn::R : Btn::M;
    Kind k = !strcmp(how, "long") ? Kind::Long : !strcmp(how, "repeat") ? Kind::Repeat : !strcmp(how, "hold") ? Kind::HoldStart : !strcmp(how, "release") ? Kind::HoldEnd : Kind::Short;
    if (k == Kind::Short && (g_ctx.scene == Scene::Dance || (g_ctx.scene == Scene::Lift && b == Btn::M))) pushEvent(b, Kind::Down);
    else pushEvent(b, k);
    Serial.println("ok");
  } else if (!strcmp(cmd, "do")) {  // care actions for testing: do nuzzle|brush|tea|cracker|rain|bed
    char what[10] = "";
    sscanf(line, "%*s %9s", what);
    uint32_t now = millis();
    g_ctx.lastInputMs = now;
    g_ctx.scene = Scene::Home;
    if (!strcmp(what, "nuzzle")) react(g_ctx, g_ctx.pet->nuzzle(), Anim::Happy, now);
    else if (!strcmp(what, "brush")) react(g_ctx, g_ctx.pet->brushSweep(), Anim::Brush, now);
    else if (!strcmp(what, "tea")) react(g_ctx, g_ctx.pet->mend(), Anim::Tea, now);
    else if (!strcmp(what, "cracker")) react(g_ctx, g_ctx.pet->feedCracker(), Anim::Eat, now);
    else if (!strcmp(what, "rain")) react(g_ctx, g_ctx.pet->feedRaindrop(), Anim::Snack, now);
    else if (!strcmp(what, "bed")) react(g_ctx, g_ctx.pet->tuckIntoBed(), Anim::Tuck, now);
    else if (!strcmp(what, "read")) react(g_ctx, g_ctx.pet->readBook(), Anim::Read, now);
    Serial.println(g_ctx.toast);
  } else if (!strcmp(cmd, "go")) {  // jump to a scene for testing: go home|lift|dance|echo|leaves|status|settings
    char where[12] = "";
    sscanf(line, "%*s %11s", where);
    uint32_t now = millis();
    g_ctx.lastInputMs = now;
    if (!strcmp(where, "lift")) startGameScene(g_ctx, Scene::Lift, now);
    else if (!strcmp(where, "dance")) startGameScene(g_ctx, Scene::Dance, now);
    else if (!strcmp(where, "drip")) startGameScene(g_ctx, Scene::Drip, now);
    else if (!strcmp(where, "echo")) startGameScene(g_ctx, Scene::Echo, now);
    else if (!strcmp(where, "leaves")) startGameScene(g_ctx, Scene::Leaves, now);
    else if (!strcmp(where, "status")) enterStatus(g_ctx);
    else if (!strcmp(where, "settings")) enterSettings(g_ctx);
    else if (!strcmp(where, "shop")) { g_ctx.shopIdx = 0; g_ctx.scene = Scene::Shop; }
    else g_ctx.scene = Scene::Home;
    Serial.println("ok");
  } else if (!strcmp(cmd, "shot")) {  // framebuffer as hex: "SHOT", 256 LUT rgb, then 160x128 indices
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
        snprintf(hx, sizeof(hx), "%02x", display::fb[y * display::W + x]);
        Serial.write(hx, 2);
      }
      Serial.println();
    }
    Serial.println("END");
  } else if (!strcmp(cmd, "heap")) {
    Serial.printf("free %lu, largest %lu, min %lu\n", (unsigned long)ESP.getFreeHeap(),
                  (unsigned long)heap_caps_get_largest_free_block(MALLOC_CAP_8BIT), (unsigned long)ESP.getMinFreeHeap());
  } else if (!strcmp(cmd, "time") && n >= 2) {
    uint32_t e = uint32_t(strtoul(arg, nullptr, 10));
    uint32_t old = nowEpoch();
    setEpoch(e);
    g_ctx.pet->onClockStepped(old, e);
    s.settings.clock = pet::ClockState::Known;
    if (g_ctx.scene == Scene::ClockSet) g_ctx.scene = s.stage == Stage::Dewstone ? Scene::Hatch : Scene::Home;
    markDirty(true);
    Serial.printf("clock set to %lu (rebased)\n", (unsigned long)e);
  } else if (!strcmp(cmd, "led")) {
    led::set(!strcmp(arg, "on") ? led::Pattern::Test : !strcmp(arg, "need") ? led::Pattern::NeedPulse
             : !strcmp(arg, "sick") ? led::Pattern::SickPulse : led::Pattern::Off);
  } else if (!strcmp(cmd, "save")) {
    if (!strcmp(arg, "dump")) {
      static uint8_t buf[512];
      size_t len = save::encode(s, buf, sizeof(buf));
      Serial.printf("save (%u bytes): ", unsigned(len));
      for (size_t i = 0; i < len; ++i) Serial.printf("%02x", buf[i]);
      Serial.println();
    } else {
      forceSave();
      Serial.printf("saved seq %lu\n", (unsigned long)save::lastSeq());
    }
  } else if (!strcmp(cmd, "wifi")) {
    char ss[33] = "", pw[65] = "";
    if (sscanf(line, "%*s %32s %64s", ss, pw) >= 1) {
      net::storeCreds(ss, pw);
      Serial.printf("wifi saved for '%s'\n", ss);
    } else {
      Serial.printf("wifi: %s (MAC %s)\n", net::haveCreds() ? net::ssid() : "not set", net::macAddr());
    }
  } else if (!strcmp(cmd, "ntp")) {
    g_ctx.syncRequested = true;
    net::startSync();
    Serial.println("ntp: syncing...");
  } else if (!strcmp(cmd, "imu")) {
    const auto& c = g_ctx.motion.cal();
    Serial.printf("acc mg: %d %d %d, lean %d, face-down %d, cal valid %d tilt axis %d sign %d up axis %d sign %d\n",
                  g_ctx.lastAcc[0], g_ctx.lastAcc[1], g_ctx.lastAcc[2], g_ctx.motion.lean(), g_ctx.motion.faceDown(),
                  int(c.valid), int(c.tiltAxis), int(c.tiltSign), int(c.upAxis), int(c.upSign));
  } else if (!strcmp(cmd, "hatch")) {
    g_ctx.pet->hatch();
    if (g_ctx.scene == Scene::Hatch) g_ctx.scene = Scene::Home;
    markDirty(true);
  } else if (!strcmp(cmd, "weather")) {
    if (n >= 2) {
      int8_t ov = -2;
      if (!strcmp(arg, "auto")) ov = -1;
      else if (!strcmp(arg, "clear")) ov = int8_t(Weather::Clear);
      else if (!strcmp(arg, "mist")) ov = int8_t(Weather::Mist);
      else if (!strcmp(arg, "rain")) ov = int8_t(Weather::Rain);
      else if (!strcmp(arg, "storm")) ov = int8_t(Weather::Storm);
      else if (!strcmp(arg, "snow")) ov = int8_t(Weather::Snow);
      if (ov >= -1) {
        g_ctx.pet->setWeatherOverride(ov);
        resetWeatherFx(g_ctx, g_ctx.pet->weather());
        uint32_t now = millis();
        g_ctx.lastInputMs = now;
        if (g_ctx.screenOn && g_ctx.scene == Scene::Home) showToast(g_ctx, weatherToast(g_ctx.pet->weather()), now);
        Serial.printf("weather: %s (%s)\n", pet::weatherName(g_ctx.pet->weather()),
                      g_ctx.pet->weatherOverridden() ? "manual" : "auto");
      } else {
        Serial.println("usage: weather clear|mist|rain|storm|snow|auto");
      }
    } else {
      Serial.printf("weather: %s (%s) | season: %s (%s)\n", pet::weatherName(g_ctx.pet->weather()),
                    g_ctx.pet->weatherOverridden() ? "manual" : "auto", pet::seasonName(g_ctx.pet->season()),
                    g_ctx.pet->seasonOverridden() ? "manual" : "auto");
    }
  } else if (!strcmp(cmd, "season")) {
    if (n >= 2) {
      int8_t ov = -2;
      if (!strcmp(arg, "auto")) ov = -1;
      else if (!strcmp(arg, "spring")) ov = int8_t(Season::Spring);
      else if (!strcmp(arg, "summer")) ov = int8_t(Season::Summer);
      else if (!strcmp(arg, "autumn")) ov = int8_t(Season::Autumn);
      else if (!strcmp(arg, "winter")) ov = int8_t(Season::Winter);
      if (ov >= -1) {
        g_ctx.pet->setSeasonOverride(ov);
        g_ctx.lastInputMs = millis();
        Serial.printf("season: %s (%s) | weather: %s (%s)\n", pet::seasonName(g_ctx.pet->season()),
                      g_ctx.pet->seasonOverridden() ? "manual" : "auto", pet::weatherName(g_ctx.pet->weather()),
                      g_ctx.pet->weatherOverridden() ? "manual" : "auto");
      } else {
        Serial.println("usage: season spring|summer|autumn|winter|auto");
      }
    } else {
      Serial.printf("season: %s (%s)\n", pet::seasonName(g_ctx.pet->season()),
                    g_ctx.pet->seasonOverridden() ? "manual" : "auto");
    }
  } else if (!strcmp(cmd, "reset")) {
    save::erase();
    ESP.restart();
  } else {
    Serial.println("commands: stat | set <stat> <v> | warp <min> | heap | time <epoch> | led on|need|sick|off |"
                   " save [dump] | hatch | reset | imu | wifi <ssid> <pass> | ntp |"
                   " weather [clear|mist|rain|storm|snow|auto] | season [spring|summer|autumn|winter|auto]");
  }
}

void update(uint32_t now) {
  pollGestures(now);
  motionStep(g_ctx, now);
  netStep(g_ctx, now);
  Ev e;
  while (popEvent(e)) {
    g_ctx.lastInputMs = now;
    if (!g_ctx.screenOn) {  // a press while the screen is off only wakes it
      g_ctx.screenOn = true;
      g_ctx.motion.resetTiltAnchor();
      display::sleep(false);
      g_ctx.pet->setScreenOn(true);
      greet(g_ctx, now);
      continue;
    }
    handle(e, now);
  }

  const SceneTraits tr = sceneTraits(g_ctx.scene);
  if (tr.isGame) g_ctx.pet->input();

  // the sim follows the wall clock (catch-up included); paused or no change -> nothing runs
  bool wasSick = g_ctx.pet->s.sick, wasDormant = g_ctx.pet->s.dormant;
  Stage wasStage = g_ctx.pet->s.stage;
  if (g_ctx.pet->advanceTo(nowEpoch())) {
    if (g_ctx.pet->s.sick != wasSick || g_ctx.pet->s.dormant != wasDormant || g_ctx.pet->s.stage != wasStage) markDirty(true);
    else markDirty();
  }
  if (g_ctx.pet->s.stage != wasStage && wasStage != Stage::Dewstone) {  // grew up
    char t[28];
    snprintf(t, sizeof(t), "grew into %s!", pet::stageName(g_ctx.pet->s.stage));
    startAnim(g_ctx, Anim::Evolve);
    showToast(g_ctx, t, now, 4000);
    if (!g_ctx.screenOn) {  // a big moment: wake the screen for it
      g_ctx.screenOn = true;
      g_ctx.motion.resetTiltAnchor();
      display::sleep(false);
      g_ctx.lastInputMs = now;
    }
  } else if (int sv = g_ctx.pet->takeSouvenir(); sv >= 0 && g_ctx.scene == Scene::Home) {
    char t[36];
    snprintf(t, sizeof(t), "found: %s!", pet::souvenirName(sv));
    showToast(g_ctx, t, now, 3500);
  }

  // screen power: off after 30 s without input (never during the hatch or a game)
  bool busy = tr.alwaysKeepAwake || (g_ctx.scene == Scene::Hatch && g_ctx.hatchPhase >= 1);
  if (busy) g_ctx.lastInputMs = now;
  if (g_ctx.screenOn && !busy && now - g_ctx.lastInputMs > kScreenOffMs) {
    g_ctx.scene = g_ctx.scene == Scene::Hatch ? Scene::Hatch : Scene::Home;
    sleepScreenNow(g_ctx);
  }
  g_ctx.pet->setScreenOn(g_ctx.screenOn);
  updateLed(g_ctx);
  led::update(now);
  maybeSave(now);

  bool rolling = g_ctx.rollX != 0 || g_ctx.rollVel > 1.0f || g_ctx.rollVel < -1.0f;
  uint32_t frameMs = (tr.isGame || rolling) ? kGameFrameMs : tr.frameMs;
  if ((int32_t)(now - g_ctx.nextFrameMs) < 0) return;
  g_ctx.nextFrameMs = now + frameMs;
  ++g_ctx.frame;
  if (!g_ctx.screenOn) return;

  if (g_ctx.anim != Anim::None) {
    g_ctx.lastInputMs = now;  // a reaction playing is activity too
    if (++g_ctx.animFrame >= animLen(g_ctx.anim)) {
      if (g_ctx.anim == Anim::Farewell) finishSendOff(g_ctx, now);
      g_ctx.anim = Anim::None;
    }
  }
  if (g_ctx.pet->s.groggy && g_ctx.anim == Anim::None && (g_ctx.frame % 64) == 0) g_ctx.pet->s.groggy = false;
  if (g_ctx.scene == Scene::Hatch) hatchStep(g_ctx, now);
  weatherStep(g_ctx, now);
  rollStep(g_ctx, now);
  stepGameScene(g_ctx, now);

  switch (g_ctx.scene) {
    case Scene::Home:
    case Scene::WakeAsk:
    case Scene::SendOff:
    case Scene::Carousel:
    case Scene::Pantry:
    case Scene::Brush:
    case Scene::Shop:
      drawCareScene(g_ctx, now);
      break;
    case Scene::PlayPick:
    case Scene::Leaves:
    case Scene::Echo:
    case Scene::Lift:
    case Scene::Dance:
    case Scene::Drip:
      drawGameScene(g_ctx, now);
      break;
    case Scene::Status:
      drawStatus(g_ctx, now);
      break;
    case Scene::Hatch:
    case Scene::Name:
    case Scene::ClockSet:
    case Scene::Settings:
    case Scene::ResetAsk:
    case Scene::WifiSetup:
    case Scene::MotionSetup:
      drawSetupScene(g_ctx, now);
      break;
  }
  if (g_ctx.scene != Scene::Hatch && !gameSuppressesSeam(g_ctx)) animateSeam(g_ctx, now);
  display::push();
}

}  // namespace app
