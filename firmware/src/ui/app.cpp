#include "ui_internal.h"

#include <Arduino.h>

#include <cstdio>

#include "gestures.h"
#include "hal/buttons.h"
#include "hal/display.h"
#include "hal/imu.h"
#include "hal/mood_light.h"
#include "hal/net.h"
#include "hal/save.h"

namespace app {

namespace {

using pet::Stage;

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
  // Pressing or releasing a button jolts the board: no motion gestures for a moment. Raw levels, so even a
  // release the gesture layer swallows (no event) counts.
  static bool lastL = false, lastM = false, lastR = false;
  if (lHeld != lastL || mHeld != lastM || rHeld != lastR) g_ctx.motion.buttonEdge(now);
  lastL = lHeld;
  lastM = mHeld;
  lastR = rHeld;
  pet::InputEvent ie;
  while (gestures.next(ie)) {
    Btn b = Btn(uint8_t(ie.button));
    switch (ie.press) {
      case pet::Press::Down:
        g_ctx.lastInputMs = now;  // any press keeps the screen on (counted from the last activity)
        if (b == Btn::M) { g_ctx.midDown = true; g_ctx.midLongFired = false; g_ctx.midDownMs = now; }
        if (b == Btn::R) { g_ctx.rightDown = true; g_ctx.rightDownMs = now; }
        if (b == Btn::L) swallowNextLeftShort = false;  // meant for the press before: a long hold sends no Short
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
      case pet::Press::NuzzleStart:
        // a nuzzle (or the wake question) on Home; elsewhere, and in deep sleep, a slow press
        swallowNextLeftShort = g_ctx.scene == Scene::Home && !g_ctx.pet->s.dormant;
        pushEvent(b, Kind::HoldStart);
        break;
      case pet::Press::NuzzleEnd:
        g_ctx.nuzzling = false;  // also when another scene has opened meanwhile
        pushEvent(b, Kind::HoldEnd);
        break;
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
  if (g_ctx.anim == Anim::Farewell) return;  // its end brings the new Dewstone: nothing may replace it
  bool inGame = sceneTraits(g_ctx.scene).isGame;
  if (e.k == Kind::Down && !inGame) return;
  if (e.k != Kind::Down) {
    if (g_ctx.pet->s.sleep == pet::Sleep::Nap) markDirty();  // input ends a nap
    g_ctx.pet->input();
  }
  switch (g_ctx.scene) {
    case Scene::Home:
    case Scene::WakeAsk:
    case Scene::SendOff:
    case Scene::Carousel:
    case Scene::Pantry:
    case Scene::Brush:
      handleCareScene(g_ctx, e, now);
      break;
    case Scene::Shop:
      handleShop(g_ctx, e, now);
      break;
    case Scene::Bed:
      handleBed(g_ctx, e, now);
      break;
    case Scene::PlayPick:
    case Scene::Leaves:
    case Scene::Echo:
    case Scene::Lift:
    case Scene::Dance:
    case Scene::Drip:
    case Scene::Skip:
    case Scene::Lamb:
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
    case Scene::MotionSetup:
      handleSetupScene(g_ctx, e, now);
      break;
    case Scene::PhonePortal:
      handlePhonePortal(g_ctx, e, now);
      break;
  }
}

// ---------------------------------------------------------------- save policy
bool storePet(uint32_t now) {
  const bool ok = save::store(g_ctx.pet->s);
  if (ok) g_ctx.saveTimer.saved(now);
  else g_ctx.saveTimer.failed(now);
  return ok;
}

void maybeSave(uint32_t now) {
  if (!g_ctx.saveTimer.due(now, sceneTraits(g_ctx.scene).isGame)) return;
  storePet(now);
}

void syncScreenOn(AppContext& c, bool on) {
  if (!c.pet) return;
  uint8_t wm = c.pet->s.weatherSeenMask, sm = c.pet->s.seasonSeenMask;
  c.pet->setScreenOn(on);
  if (c.pet->s.weatherSeenMask != wm || c.pet->s.seasonSeenMask != sm) markDirty();
}

void wakeScreenNow(AppContext& c, uint32_t now, bool doGreet) {
  c.screenOn = true;
  motionWake(c, now);
  display::sleep(false);
  imu::setSleep(false);
  c.lastInputMs = now;
  syncScreenOn(c, true);
  if (doGreet) greet(c, now);
}

void drainEvents(uint32_t now) {
  Ev e;
  while (popEvent(e)) {
    g_ctx.lastInputMs = now;
    if (!g_ctx.screenOn) {  // a press while the screen is off only wakes it
      wakeScreenNow(g_ctx, now, true);
      swallowHeldButtons(g_ctx);  // still held: it must not act as well
      continue;
    }
    handle(e, now);
  }
}

// Asks on Home whether an Elder may graduate. That is final, so a press meant for Home must not answer:
// buttons held when the question appears, or pressed before it can be read, do not count.
void askSendOff(uint32_t now) {
  constexpr uint32_t kReadMs = 600;
  AppContext& c = g_ctx;
  if (c.scene == Scene::SendOff && now - c.sendOffAskedMs < kReadMs) swallowHeldButtons(c);
  const bool offered = c.pet->sendOffOffered() && !c.pet->asleep();
  if (c.scene == Scene::SendOff && !offered) setScene(c, Scene::Home, now, true);  // fell asleep: ask when it is awake
  if (c.scene != Scene::Home || !c.screenOn || c.anim != Anim::None || !offered) return;
  c.sendOffAskedMs = now;
  c.nuzzling = false;
  setScene(c, Scene::SendOff, now, true);
}

// Returns whether the screen must stay on without input. Changes the scene, too: a warming Dewstone hatches only
// on its own screen, so Settings (also its clock and motion pages) goes back there after 30 s without input.
bool stepKeepAwake(const SceneTraits& tr, uint32_t now) {
  AppContext& c = g_ctx;
  const bool warming = c.pet->s.stage == Stage::Dewstone && c.hatchPhase >= 1;
  if (!warming || c.scene == Scene::PhonePortal) return tr.alwaysKeepAwake;
  if (c.scene == Scene::Hatch) return true;
  if (now - c.lastInputMs <= kScreenOffMs) return false;
  setScene(c, Scene::Hatch, now, true);
  markDirty();  // a quiet hour or zone being edited applies already
  return true;
}

void stepSimulation(uint32_t now) {
  // the sim follows the wall clock (catch-up included); paused or no change -> nothing runs
  bool wasSick = g_ctx.pet->s.sick, wasDormant = g_ctx.pet->s.dormant;
  Stage wasStage = g_ctx.pet->s.stage;
  uint8_t wasWMask = g_ctx.pet->s.weatherSeenMask, wasSMask = g_ctx.pet->s.seasonSeenMask;
  uint8_t wasForms = g_ctx.pet->formsRaisedCount();
  const auto wasUnanswered = g_ctx.pet->s.ledger.unanswered;
  const bool wasWandered = g_ctx.pet->s.wanderedOff;
  if (g_ctx.pet->advanceTo(nowEpoch())) {
    if (g_ctx.pet->s.sick != wasSick || g_ctx.pet->s.dormant != wasDormant || g_ctx.pet->s.stage != wasStage ||
        g_ctx.pet->s.wanderedOff != wasWandered) markDirty(true);
    else if (g_ctx.pet->s.ledger.unanswered != wasUnanswered) markDirty();
    else g_ctx.saveTimer.mark(pet::SaveNeed::Routine, millis());  // an ordinary minute (fresh: `now` may predate a save)
  }
  if (g_ctx.pet->s.weatherSeenMask != wasWMask || g_ctx.pet->s.seasonSeenMask != wasSMask) markDirty();
  if (g_ctx.pet->s.stage != wasStage && wasStage != Stage::Dewstone) {  // grew up
    char t[28];
    if (wasForms < pet::rules::kAdultFormCount && g_ctx.pet->formsRaisedCount() == pet::rules::kAdultFormCount)
      snprintf(t, sizeof(t), "%s! 6/6 +%u dew", pet::stageName(g_ctx.pet->s.stage), unsigned(pet::rules::kAllFormsDew));
    else
      snprintf(t, sizeof(t), "grew into %s!", pet::stageName(g_ctx.pet->s.stage));
    startAnim(g_ctx, Anim::Evolve);
    showToast(g_ctx, t, now, 4000);
    if (!g_ctx.screenOn) wakeScreenNow(g_ctx, now, false);  // a big moment: wake the screen for it
  } else if (g_ctx.pet->newSouvenir >= 0 && g_ctx.scene == Scene::Home &&
             !activeDeadline(now, g_ctx.toastUntilMs)) {
    // a find waits on Home until the toast on screen (say "grew into X!") has been read
    int sv = g_ctx.pet->takeSouvenir();
    char t[36];
    snprintf(t, sizeof(t), "found: %s!", pet::souvenirName(sv));
    showFindToast(g_ctx, sv, t, now, 3500);
  }
}

void drawCurrentScene(uint32_t now) {
  switch (g_ctx.scene) {
    case Scene::Home:
    case Scene::WakeAsk:
    case Scene::SendOff:
    case Scene::Carousel:
    case Scene::Pantry:
    case Scene::Brush:
      drawCareScene(g_ctx, now);
      break;
    case Scene::Shop:
      drawShop(g_ctx, now);
      break;
    case Scene::Bed:
      drawBed(g_ctx, now);
      break;
    case Scene::PlayPick:
    case Scene::Leaves:
    case Scene::Echo:
    case Scene::Lift:
    case Scene::Dance:
    case Scene::Drip:
    case Scene::Skip:
    case Scene::Lamb:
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
    case Scene::MotionSetup:
      drawSetupScene(g_ctx, now);
      break;
    case Scene::PhonePortal:
      drawPhonePortal(g_ctx, now);
      break;
  }
}

// One step of the scene's own clock: reactions, frame-counted effects and scene logic.
void tickFrame(uint32_t now) {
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
  momentStep(g_ctx, now);
  stepBed(g_ctx, now);
  stepGameScene(g_ctx, now);
}

void renderFrame(uint32_t now, bool tick, uint32_t lateMs) {
  const uint32_t t0 = micros();
  if (tick) tickFrame(now);
  rollStep(g_ctx, now);  // time-based physics: steps on every redraw
  drawCurrentScene(now);
  if (g_ctx.scene != Scene::Hatch && !gameSuppressesSeam(g_ctx)) animateSeam(g_ctx, now);
  const uint32_t drawUs = micros() - t0;
  frameStatsFrame(lateMs, drawUs, display::push());
}

// Adds the time app::update() takes, on every return path, to the `perf` busy share.
struct BusyTimer {
  uint32_t t0 = micros();
  BusyTimer() = default;
  BusyTimer(const BusyTimer&) = delete;
  BusyTimer& operator=(const BusyTimer&) = delete;
  ~BusyTimer() { frameStatsBusy(micros() - t0); }
};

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
  imu::setSleep(true);
  if (c.pet) c.pet->setScreenOn(false);
  forceSave();
}

// ---------------------------------------------------------------- public
pet::Pet& thePet() { return *g_ctx.pet; }

void markDirty(bool urgent) {
  g_ctx.saveTimer.mark(urgent ? pet::SaveNeed::Now : pet::SaveNeed::Soon, millis());
}

bool forceSave() {
  markDirty(true);  // stays pending if this write fails
  return storePet(millis());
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

void update(uint32_t now) {
  BusyTimer busyTimer;
  pollGestures(now);
  motionStep(g_ctx, now);
  netStep(g_ctx, now);
  drainEvents(now);
  // A Dewstone hatches only in its own scene, never on Home (after a reboot, or Settings left to time out).
  if (g_ctx.scene == Scene::Home && g_ctx.pet->s.stage == Stage::Dewstone) setScene(g_ctx, Scene::Hatch, now, true);
  // A pet without a name asks for one whenever it would be Home (after a reboot, a restore, a console jump).
  // At once, also during the greeting: Home would offer the menu and the send-off. A farewell runs to its end.
  if (g_ctx.scene == Scene::Home && g_ctx.anim != Anim::Farewell && g_ctx.pet->needsName())
    setScene(g_ctx, Scene::Name, now, true);

  const SceneTraits tr = sceneTraits(g_ctx.scene);
  if (tr.isGame) g_ctx.pet->input();
  if (g_ctx.anim != Anim::Farewell) stepSimulation(now);  // it must not fall asleep while it leaves
  askSendOff(now);

  // screen power: off after 30 s without input (never during the hatch or a game)
  const bool busy = stepKeepAwake(tr, now);
  if (busy) g_ctx.lastInputMs = now;
  if (g_ctx.scene == Scene::PhonePortal && !g_ctx.screenOn) wakeScreenNow(g_ctx, now, false);  // QR must show
  if (g_ctx.screenOn && !busy && now - g_ctx.lastInputMs > kScreenOffMs) {
    // the hatch and the name picker (with the letters so far) are still there after waking
    if (g_ctx.scene != Scene::Hatch && g_ctx.scene != Scene::Name) g_ctx.scene = Scene::Home;
    sleepScreenNow(g_ctx);
  }
  syncScreenOn(g_ctx, g_ctx.screenOn);
  updateLed(g_ctx);
  hal::moodLight().update(now);
  maybeSave(now);

  // held still by a reaction, it needs no fast redraws even off-centre
  bool rolling = !rollHeld(g_ctx) && (g_ctx.rollX != 0 || g_ctx.rollVel > 1.0f || g_ctx.rollVel < -1.0f);
  const uint32_t redrawMs = (tr.isGame || rolling) ? kGameFrameMs : tr.frameMs;
  const bool tick = pet::timeReached(now, g_ctx.nextTickMs);
  if (!tick && !pet::timeReached(now, g_ctx.nextFrameMs)) return;
  const uint32_t dueMs = pet::timeReached(g_ctx.nextFrameMs, g_ctx.nextTickMs) ? g_ctx.nextTickMs : g_ctx.nextFrameMs;
  if (tick) {
    const uint32_t next = g_ctx.nextTickMs + tr.frameMs;  // a steady grid, not drifting by the redraw that saw it
    g_ctx.nextTickMs = pet::timeReached(now, next) ? now + tr.frameMs : next;
    ++g_ctx.frame;
  }
  // A redraw due just before the tick would still be pushing when the tick comes and delay it
  // (uneven 108/142 ms steps); land that redraw on the tick instead.
  g_ctx.nextFrameMs = now + redrawMs;
  if (pet::timeReached(g_ctx.nextFrameMs + redrawMs / 2, g_ctx.nextTickMs)) g_ctx.nextFrameMs = g_ctx.nextTickMs;
  if (!g_ctx.screenOn) return;
  renderFrame(now, tick, millis() - dueMs);  // fresh clock: a stall earlier in this update counts as late
}

}  // namespace app
