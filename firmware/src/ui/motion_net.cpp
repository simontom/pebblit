#include "ui_internal.h"

#include <Arduino.h>

#include <cstdio>

#include "hal/buttons.h"
#include "hal/display.h"
#include "hal/imu.h"
#include "hal/net.h"
#include "wifi_list.h"

namespace app {

bool isFlipped(const AppContext& c) {
  if (!c.pet) return false;
  if (c.pet->s.settings.rotateMode == 1) return true;
  if (c.pet->s.settings.rotateMode == 2) return c.autoFlipped;
  return false;
}

namespace {
// Home, awake and Motion setup done: the only time it can roll at all.
bool rollFree(const AppContext& c) {
  return c.scene == Scene::Home && !c.pet->s.dormant && c.pet->s.sleep == pet::Sleep::Awake &&
         c.motion.cal().valid && imu::ok();
}
}  // namespace

bool rollHeld(const AppContext& c) { return rollFree(c) && c.anim != Anim::None && c.anim != Anim::Tuck; }

// Tilt rolling: a little physics. The tilt (mg along the calibrated axis)
// accelerates it, water friction slows it, it bumps softly off the banks and drifts home when level.
// During a reaction it holds still where it is (a slide under the hop reads as a rushed animation),
// except tucking into bed, which happens at the bed in the middle.
void rollStep(AppContext& c, uint32_t now) {
  constexpr uint32_t kSplashCoolMs = 250;
  const bool splashReady = c.bankSplashCoolMs == 0 || pet::deadlineOver(now, c.bankSplashCoolMs, kSplashCoolMs);
  float dt = c.lastRollMs ? (now - c.lastRollMs) / 1000.0f : 0;
  c.lastRollMs = now;
  if (dt > 0.2f) dt = 0.2f;
  const auto& cal = c.motion.cal();
  if (rollHeld(c)) {
    c.rollVel = 0;
    if (c.bankSplashFrames > 0) --c.bankSplashFrames;
    return;
  }
  bool canRoll = rollFree(c) && c.anim == Anim::None;
  float tilt = 0;
  if (canRoll) {
    tilt = c.lastAcc[cal.tiltAxis] * cal.tiltSign / 1000.0f;  // about sin(angle)
    if (isFlipped(c)) tilt = -tilt;
    const float kDead = 0.12f;  // ~7 deg dead zone: steady in hand / on desk
    if (tilt > -kDead && tilt < kDead) tilt = 0;
    else tilt = tilt > 0 ? tilt - kDead : tilt + kDead;  // smooth start past dead zone
  }
  float acc = tilt * 130.0f;  // gentle water acceleration (logical px/s^2)
  if (tilt == 0) acc = -c.rollPos * 5.0f;  // drift back to its spot when level
  c.rollVel += acc * dt;
  c.rollVel *= tilt == 0 ? 0.86f : 0.90f;  // water friction
  c.rollPos += c.rollVel * dt;
  const float kEdge = 14.0f;  // stays in open water between the moss banks
  if (c.bankSplashFrames > 0) --c.bankSplashFrames;
  if (c.rollPos > kEdge) {
    if (c.rollVel > 10.0f && splashReady) {
      c.bankSplashFrames = 4;
      c.bankSplashSide = 1;
      uint32_t u = now + kSplashCoolMs;
      c.bankSplashCoolMs = u ? u : 1u;
    }
    c.rollPos = kEdge;
    c.rollVel = -c.rollVel * 0.25f;  // soft bump off the bank
  }
  if (c.rollPos < -kEdge) {
    if (c.rollVel < -10.0f && splashReady) {
      c.bankSplashFrames = 4;
      c.bankSplashSide = -1;
      uint32_t u = now + kSplashCoolMs;
      c.bankSplashCoolMs = u ? u : 1u;
    }
    c.rollPos = -kEdge;
    c.rollVel = -c.rollVel * 0.25f;
  }
  if (!canRoll && c.rollPos > -0.5f && c.rollPos < 0.5f) c.rollPos = c.rollVel = 0;
  c.rollX = int(c.rollPos + (c.rollPos >= 0 ? 0.5f : -0.5f));
  if (canRoll && (c.rollVel > 6.0f || c.rollVel < -6.0f)) {
    if (c.weather.snowDust > 0) triggerSnowPuff(c, now);
    if (now - c.lastMotionDewMs > 10000) {
      c.lastMotionDewMs = now;
      if (c.pet->motionDew()) markDirty();  // past the daily cap nothing changed: no flash write
    }
  }
}

// "pat pat" (double-tap anywhere on the case, no Motion setup needed): a nuzzle with its own hop. Also
// counts as a gentle action for deep sleep. Nothing while it naps, during another animation, or as a Dewstone.
void patPat(AppContext& c, uint32_t now) {
  const auto& s = c.pet->s;
  const bool awake = !s.dormant && s.sleep == pet::Sleep::Awake;
  if (!(awake || s.dormant) || s.stage == pet::Stage::Dewstone || c.anim != Anim::None) return;
  pet::Reaction r = c.pet->nuzzle();
  uint32_t glowEnd = now + 1500;
  c.nuzzleGlowUntil = glowEnd ? glowEnd : 1u;
  c.lastInputMs = now;
  if (r == pet::Reaction::Revived) {
    react(c, r, Anim::None, now);
  } else if (c.pet->s.dormant && c.pet->s.reviveActions) {
    char t[24];
    snprintf(t, sizeof(t), "stirring... %d/3", c.pet->s.reviveActions);
    showToast(c, t, now);
    markDirty();
  } else if (r == pet::Reaction::Ok) {
    startAnim(c, Anim::Happy);
    showToast(c, c.pet->weather() == pet::Weather::Storm ? "pat pat - safe with you" : "pat pat!", now);
    markDirty();
  }
}

namespace {
void handleHomeMotion(AppContext& c, pet::Motion m, uint32_t now) {
  const auto& s = c.pet->s;
  const bool awake = !s.dormant && s.sleep == pet::Sleep::Awake && s.stage != pet::Stage::Dewstone;
  if (c.motion.tiltMoved() && c.motion.cal().valid && awake) c.lastInputMs = now;  // active tilting keeps the screen on
  if (m == pet::Motion::DoubleTap) patPat(c, now);
  if (m == pet::Motion::TossCatch && awake && c.anim == Anim::None) {
    c.pet->tossCatch();
    startAnim(c, Anim::Splash);
    showToast(c, "wheee! splash!", now);
    c.lastInputMs = now;
    if (c.weather.snowDust > 0) triggerSnowPuff(c, now);
    markDirty();
  }
  if (m == pet::Motion::Shake && awake) {
    if (c.pet->weather() == pet::Weather::Snow && c.weather.snowDust > 0) {
      triggerSnowPuff(c, now);
      startAnim(c, Anim::Happy);
    } else {
      c.pet->shaken();
      startAnim(c, Anim::Dizzy);
      showToast(c, "whoa... dizzy", now);
    }
    markDirty();
  }
  if (m == pet::Motion::FaceDown && c.motion.cal().valid && awake) {  // face-down = bedtime
    c.pet->tuckIntoBed();
    sleepScreenNow(c);
  }
}
}  // namespace

namespace {
// One line per pat-pat decision, while `taplog on` (for tuning the limits on the board).
void logTap(AppContext& c, uint32_t now) {
  const pet::TapTrace& t = c.motion.tapTrace();
  if (t.seq == c.tapLogSeq) return;
  c.tapLogSeq = t.seq;
  static const char* const kName[] = {"-",        "soft",   "knock", "too long", "no second",
                                      "too soon", "second", "weak",  "third",    "PAT",       "paused", "busy"};
  const unsigned i = unsigned(t.note);
  const char why[] = {t.why ? ' ' : '\0', t.why, '\0'};
  Serial.printf("tap %lu: %s jolt %d ms %u%s\n", (unsigned long)now, i < sizeof(kName) / sizeof(kName[0]) ? kName[i] : "?",
                t.jolt, unsigned(t.ms), why);
}

// After a gap in the samples: lie level, and forget half-seen gestures and turned-over time.
void forgetMotion(AppContext& c) {
  if (c.motion.cal().valid) c.lastAcc[c.motion.cal().tiltAxis] = 0;
  c.motion.resetAfterGap();
  c.autoFlipSince = 0;  // auto-rotate wants its 400 ms in one piece
}
}  // namespace

void motionWake(AppContext& c, uint32_t now) {
  forgetMotion(c);
  c.rollVel = 0;  // no leftover speed from before the sleep, applied over one long frame
  c.lastRollMs = 0;
  c.bankSplashFrames = 0;
  c.nextImuMs = now;  // a deadline from weeks ago would look like the future again
}

void motionStep(AppContext& c, uint32_t now) {
  imu::powerStep();  // also with the screen off, when a sleep command may still be owed
  if (!imu::ok() || !c.screenOn || !pet::timeReached(now, c.nextImuMs)) return;
  c.nextImuMs = now + 20;  // 50 Hz
  int16_t x, y, z;
  if (!imu::read(x, y, z)) {
    if (!imu::readable()) forgetMotion(c);  // a real gap, not one lost sample
    return;
  }
  c.lastAcc[0] = x;
  c.lastAcc[1] = y;
  c.lastAcc[2] = z;
  if (c.scene == Scene::MotionSetup) {
    motionSetupStep(c, now);
    return;
  }
  pet::Motion m = c.motion.update(now, x, y, z);
  if (c.tapLog) logTap(c, now);
  if (c.pet->s.settings.rotateMode == 2 && c.motion.cal().valid) {  // Auto 180 rotation from the 3rd IMU axis
    const auto& cal = c.motion.cal();
    int vertAxis = 3 - cal.upAxis - cal.tiltAxis;
    int8_t cyc = ((cal.upAxis + 1) % 3 == cal.tiltAxis) ? 1 : -1;
    int downMg = int(c.lastAcc[vertAxis]) * cyc * cal.upSign * cal.tiltSign;
    bool want = c.autoFlipped;
    if (downMg > 450) want = true;
    else if (downMg < -450) want = false;
    const bool held = buttons::held(buttons::LEFT) || buttons::held(buttons::MID) || buttons::held(buttons::RIGHT);
    if (want != c.autoFlipped && !held) {  // a flip would turn a held LEFT into a new RIGHT press
      if (!c.autoFlipSince) c.autoFlipSince = now;
      else if (now - c.autoFlipSince >= 400) {
        c.autoFlipped = want;
        c.autoFlipSince = 0;
        display::setFlipped(c.autoFlipped);
      }
    } else {
      c.autoFlipSince = 0;
    }
  }
  if (c.scene == Scene::Bed) {
    if (c.motion.cal().valid && c.rock.update(now, x, y, z, c.motion.cal(), isFlipped(c))) {
      finishRockSleep(c, now);
    }
    return;
  }
  if (c.scene != Scene::Home || c.anim == Anim::Farewell) return;  // a farewell runs to its end
  handleHomeMotion(c, m, now);
}

void netStep(AppContext& c, uint32_t now) {
  if (now - c.lastTzMs > 60000 || !c.lastTzMs) {  // summer time can switch at any hour
    c.lastTzMs = now;
    c.pet->updateTz(nowEpoch());
  }
  // An access point belongs to its scene: leaving it any other way (console go/do, a big moment)
  // must not keep the AP up and wedge the net state machine.
  if (c.scene != Scene::PhonePortal && portalActive()) {
    bool added = portalTakeWifiChanged();
    portalStop();
    if (added) net::startSync();
  }
  partyStep(now);  // before a sync is looked at: a waiting party takes the radio before the daily one does
  if (c.scene == Scene::PhonePortal) {
    phonePortalStep(c, now);
    return;
  }
  net::State st = net::state();
  if (st == net::State::Done) {
    uint32_t old = nowEpoch(), e = net::syncedEpochNow();
    setEpoch(e);
    c.pet->onClockStepped(old, e);  // the correction itself is never simulated
    c.pet->s.settings.clock = pet::ClockState::Known;
    c.pet->updateTz(e);
    markDirty(true);
    net::ack();
    Serial.printf("ntp: %lu (was %lu)\n", (unsigned long)e, (unsigned long)old);
    if (c.scene == Scene::ClockSet) c.scene = c.pet->s.stage == pet::Stage::Dewstone ? Scene::Hatch : Scene::Home;
    if (c.syncRequested || c.scene == Scene::Hatch) showToast(c, "time synced", now);
    c.syncRequested = false;
  } else if (st == net::State::Failed) {
    net::ack();
    Serial.println("ntp: failed");
    if (c.syncRequested) showToast(c, "WiFi sync failed", now, 2500);
    c.syncRequested = false;
  } else if (st == net::State::Idle && !partyOpen() && net::haveCreds() &&
             (net::syncOwed() || pet::resyncDue(now, net::lastSyncMs(), net::lastTryMs()))) {
    net::startSync();  // daily resync keeps the RTC drift small; failures back off to hourly; a party made it wait
  }
}

}  // namespace app
