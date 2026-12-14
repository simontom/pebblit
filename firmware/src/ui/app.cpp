#include "app.h"

#include <Arduino.h>
#include <sys/time.h>

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>

#include "gen/art.h"
#include "gestures.h"
#include "hal/buttons.h"
#include "hal/display.h"
#include "hal/imu.h"
#include "motion.h"
#include "time_math.h"
#include "hal/led.h"
#include "hal/net.h"
#include "hal/save.h"
#include "ui/gfx.h"

namespace app {
namespace {

using pet::Need;
using pet::Reaction;
using pet::Season;
using pet::Sleep;
using pet::Stage;
using pet::Weather;

// ---------------------------------------------------------------- colours (fb indices)
constexpr uint8_t C_BLACK = 0, C_TEXT = 1, C_CELL = 2, C_CELL_HELD = 3, C_WARN = 4, C_WHITE = 5, C_DIM = 6,
                  C_STRIP = 7, C_BORDER = 8, C_ACCENT = 9;
constexpr uint8_t E_MOSS_DARK = 16 + 5, E_MOSS = 16 + 6, E_MOSS_LIGHT = 16 + 7, E_WATER_LIGHT = 16 + 10,
                  E_FOAM = 16 + 11, E_GLOW = 16 + 12;
constexpr uint8_t W_PETAL = 48, W_LEAF = 49;  // extra seasonal particle LUT slots
constexpr uint8_t C_SEAM = 32 + 10;      // animated: the glow-seam and the mood dot share it
constexpr uint8_t C_OUTLINE = 32 + 1;

constexpr uint32_t kIdleFrameMs = 125, kGameFrameMs = 40;
constexpr uint32_t kScreenOffMs = 30000;
constexpr int PET_LX = 20, PET_LY = 16;  // 40x26 canvas, bottom at logical row 42

// ---------------------------------------------------------------- state
pet::Pet* P = nullptr;
enum class Scene : uint8_t { Hatch, Name, ClockSet, Home, Carousel, Pantry, Brush, Status, Settings, Leaves, WakeAsk, SendOff, MotionSetup, PlayPick, Echo, WifiSetup, Lift, Dance, ResetAsk, Drip, Shop };
Scene scene = Scene::Home;
bool screenOn = true;
uint32_t lastInputMs = 0, frame = 0, nextFrameMs = 0;
bool dirty = false, urgentSave = false;
uint32_t dirtySinceMs = 0, lastSaveMs = 0;

// reaction animation on Home
enum class Anim : uint8_t { None, Eat, Snack, Happy, Refuse, Brush, Revive, Wake, Evolve, Farewell, Dizzy, Tea, Tuck, Hi, Read };

// Length of each reaction in render frames (125 ms each).
int animLen(Anim a) {
  switch (a) {
    case Anim::Eat: return 28;
    case Anim::Snack: return 22;
    case Anim::Brush: return 8;
    case Anim::Revive: return 20;
    case Anim::Wake: return 16;
    case Anim::Evolve: return 48;
    case Anim::Farewell: return 56;
    case Anim::Dizzy: return 28;
    case Anim::Tea: return 30;
    case Anim::Tuck: return 20;
    case Anim::Read: return 36;
    default: return 14;
  }
}
Anim anim = Anim::None;
int animFrame = 0;
uint32_t peekUntilMs = 0;
bool nuzzling = false;
uint32_t nextBlinkMs = 2000, blinkUntilMs = 0;
uint32_t toastUntilMs = 0;
uint32_t greetStartMs = 0, greetEndMs = 0, lastCheckInMs = 0;
bool sendOffAsked = false;
// motion
pet::MotionGestures motion;
uint32_t nextImuMs = 0;
#define STAGE_PY(ly) (gfx::STAGE_Y + (ly) * 2)
uint32_t sweatyUntil = 0, nuzzleGlowUntil = 0;  // sweat beads for a minute after a workout
int rollX = 0;  // logical px the pet has rolled from its spot (tilt)
int16_t lastAcc[3] = {0, 0, 1000};
bool autoFlipped = false;
uint32_t autoFlipSince = 0;
bool isFlipped() {
  if (!P) return false;
  if (P->s.settings.rotateMode == 1) return true;
  if (P->s.settings.rotateMode == 2) return autoFlipped;
  return false;
}
// weather visuals (transient UI state)
uint32_t nextLightningMs = 0, nextSnowDustMs = 0;
uint8_t lightningStage = 0;  // 2 = peak flash, 1 = tail, 0 = off
uint8_t snowDust = 0;        // 0..3 frost specks settled on Pebblit's back during Snow
uint8_t snowPuffFrames = 0;  // celebratory puff burst when shaking/brushing snow off
Weather lastShownWeather = Weather::Clear;
bool weatherInit = false;
// motion setup: flat, left, right, face-down averages
int playIdx = 0;
struct Echo {
  uint8_t seq[9] = {};
  int len = 3, shown = 0, input = 0, phase = 0;  // 0 show, 1 your turn, 2 result
  uint32_t stepMs = 0;
  int lit = -1;
  bool ok = true;
  int best = 0;
} ec;
// Pebble Lift: stop the swinging power marker in the green zone to lift 3 ever-heavier weights
struct LiftGame {
  int round = 0, lifted = 0, phase = 0;  // phase 0 aim, 1 result shown
  uint32_t t0 = 0, until = 0;
  bool ok = false;
  int meter = 0;
} lf;
// River Dance: press the button of each note as it reaches the ring
struct DanceGame {
  static constexpr int kNotes = 12;
  uint8_t lane[kNotes] = {};
  uint8_t state[kNotes] = {};  // 0 pending, 1 hit, 2 missed
  uint32_t start = 0, beat = 520;
  int hits = 0, combo = 0, bestCombo = 0;
  uint32_t flashUntil = 0;
  bool flashOk = false;
} dn;
// Drip Catch (M5b): 30 s round, tilt or L/R to catch rain drops and dodge grit
struct DripGame {
  static constexpr int kMax = 6;
  static constexpr uint32_t kDurationMs = 30000;
  struct Drop {
    int16_t x = 0, y = 0;
    int8_t vy = 0;
    bool grit = false, active = false;
  };
  Drop d[kMax] = {};
  float px = 40.0f;  // logical center X (12..68)
  float vx = 0.0f;   // logical px/s
  float tiltFilt = 0.0f;
  uint32_t start = 0, lastStepMs = 0, nextSpawn = 0, stunUntil = 0, catchUntil = 0;
  int caught = 0, gritHits = 0;
} dr;
const char* kWeights[3] = {"acorn", "pebble", "river stone"};
int msStep = 0;
uint32_t msCaptureAt = 0;
int32_t msSum[3] = {};
int msN = 0;
int16_t msAvg[4][3] = {};
char toast[40] = "";

// scene-local state
int carouselIdx = 0, pantryIdx = 0, statusPage = 0, settingsIdx = 0, shopIdx = 0;
int brushLast = -1, brushSweeps = 0;
// clock set
int csField = 0, csHour = 12, csMin = 0, csDay = 1, csMon = 1, csYear = 2026;
uint32_t csBaseEpoch = 0;
// name
char nameBuf[9] = "";
int nameLen = 0, nameChar = 0;
// hatch
uint32_t hatchStartMs = 0, hatchWobbleUntil = 0;
int hatchPhase = 0;  // 0 waiting for first touch, 1 brightening, 2 rising, 3 eyes open
uint32_t hatchPhaseMs = 0;

// ---------------------------------------------------------------- helpers
uint32_t nowEpoch() { return uint32_t(time(nullptr)); }

void setEpoch(uint32_t e) {
  timeval tv{time_t(e), 0};
  settimeofday(&tv, nullptr);
}

void showToast(const char* s, uint32_t now, uint32_t ms = 1800) {
  snprintf(toast, sizeof(toast), "%s", s);
  toastUntilMs = now + ms;
}

bool activeDeadline(uint32_t now, uint32_t& untilMs) {
  if (!untilMs) return false;
  if (pet::timeReached(now, untilMs)) {
    untilMs = 0;
    return false;
  }
  return true;
}

void startAnim(Anim a) {
  anim = a;
  animFrame = 0;
}

void formatDate(uint32_t epoch, char* out, size_t n, bool year = true) {  // dd.mm.yyyy or dd.mm., local time
  time_t t = time_t(int64_t(epoch) + P->s.settings.tzOffsetSec);
  struct tm tmv;
  gmtime_r(&t, &tmv);
  if (year) snprintf(out, n, "%02d.%02d.%04d", tmv.tm_mday % 100, (tmv.tm_mon + 1) % 100, (tmv.tm_year + 1900) % 10000);
  else snprintf(out, n, "%02d.%02d.", tmv.tm_mday % 100, (tmv.tm_mon + 1) % 100);
}

int localMinutes(uint32_t epoch) {
  int64_t l = int64_t(epoch) + P->s.settings.tzOffsetSec;
  return int(((l % 86400) + 86400) % 86400) / 60;
}

void greet(uint32_t now);
void netStep(uint32_t now);
void motionStep(uint32_t now);
void drawMotionSetup(uint32_t now);
void finishSendOff(uint32_t now);

// ---------------------------------------------------------------- input (gesture layer)
pet::InputGestures gestures;  // tested in test/test_gestures
Ev queue[8];
uint8_t qHead = 0, qLen = 0;
bool midDown = false, midLongFired = false, rightDown = false, swallowNextLeftShort = false;
uint32_t midDownMs = 0, rightDownMs = 0;

void push(Btn b, Kind k) {
  if (qLen < 8) queue[(qHead + qLen++) % 8] = {b, k};
}

void dancePress(int lane, uint32_t now);
void liftPress(uint32_t now);

void pollGestures(uint32_t now) {
  buttons::poll(now);
  bool flip = isFlipped();
  bool lHeld = buttons::held(flip ? buttons::RIGHT : buttons::LEFT);
  bool mHeld = buttons::held(buttons::MID);
  bool rHeld = buttons::held(flip ? buttons::LEFT : buttons::RIGHT);
  gestures.update(now, lHeld, mHeld, rHeld);
  pet::InputEvent ie;
  while (gestures.next(ie)) {
    motion.buttonEdge(now);
    Btn b = Btn(uint8_t(ie.button));
    switch (ie.press) {
      case pet::Press::Down:
        lastInputMs = now;  // any press keeps the screen on (counted from the last activity)
        if (b == Btn::M) { midDown = true; midLongFired = false; midDownMs = now; }
        if (b == Btn::R) { rightDown = true; rightDownMs = now; }
        // timing games react the moment a button goes down (a release adds a clumsy delay)
        if (screenOn && scene == Scene::Dance && int32_t(now - dn.start) >= 0) dancePress(int(b), now);
        if (screenOn && scene == Scene::Lift && b == Btn::M) liftPress(now);
        break;
      case pet::Press::Up:
        if (b == Btn::M) midDown = false;
        if (b == Btn::R) rightDown = false;
        break;
      case pet::Press::Short:
        if (b == Btn::L && swallowNextLeftShort) { swallowNextLeftShort = false; break; }
        push(b, Kind::Short);
        break;
      case pet::Press::Long: midLongFired = true; push(b, Kind::Long); break;
      case pet::Press::Repeat: push(b, Kind::Repeat); break;
      case pet::Press::NuzzleStart: push(b, Kind::HoldStart); break;
      case pet::Press::NuzzleEnd: swallowNextLeftShort = true; push(b, Kind::HoldEnd); break;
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

// ---------------------------------------------------------------- mood (seam + dot + LED)
struct Mood {
  uint8_t r, g, b;
  uint16_t periodMs;  // 0 = flicker
};

Mood currentMood() {
  const auto& s = P->s;
  if (s.stage == Stage::Dewstone) return {255, 184, 92, 4000};
  if (s.dormant) return {204, 164, 255, 4000};
  if (s.sick) return {255, 140, 132, 0};
  if (P->asleep()) return {204, 164, 255, 5000};
  switch (P->topNeed()) {
    case Need::Hungry: return {255, 140, 132, 1500};
    case Need::Tired: return {204, 164, 255, 2500};
    case Need::Mossy:
    case Need::Bored: return {150, 222, 255, 1500};
    default: return {255, 184, 92, 4000};
  }
}

void animateSeam(uint32_t now, uint16_t brightOverride = 0) {
  Mood m = currentMood();
  uint32_t k;
  if (greetEndMs != greetStartMs && pet::inTimeWindow(now, greetStartMs, greetEndMs)) {  // glow motif plays on seam
    static const Mood kMotifColour[4] = {{255, 184, 92, 0}, {150, 222, 255, 0}, {255, 140, 132, 0}, {204, 164, 255, 0}};
    uint32_t t = now - greetStartMs;
    for (int i = 0; i < 5; ++i) {
      auto st = P->motif(i);
      uint32_t d = st.len * 100u;
      if (t < d) {
        m = kMotifColour[st.colour];
        k = t < d - 60 ? 1000 : 300;  // a short dip between steps
        gfx::setColour(C_SEAM, m.r * k / 1000, m.g * k / 1000, m.b * k / 1000);
        return;
      }
      t -= d;
    }
  }
  if (brightOverride) {
    k = brightOverride;
  } else if (m.periodMs == 0) {
    k = 500 + esp_random() % 500;  // irregular flicker (sick); cosmetic randomness never touches the pet RNG
  } else {
    uint32_t t = now % m.periodMs, h = m.periodMs / 2;
    uint32_t tri = t < h ? t : m.periodMs - t;
    k = (P->s.dormant ? 300 : 650) + tri * 350 / h;
  }
  if (k > 1000) k = 1000;
  gfx::setColour(C_SEAM, m.r * k / 1000, m.g * k / 1000, m.b * k / 1000);
}

void updateLed() {
  if (screenOn) {
    led::Pattern cur = led::get();
    if (cur != led::Pattern::StormPulse && cur != led::Pattern::Blink && cur != led::Pattern::Test)
      led::set(led::Pattern::Off);
    return;
  }
  const auto& s = P->s;
  bool quiet = P->inQuietHours(nowEpoch());
  if (s.stage == Stage::Dewstone) led::set(led::Pattern::Off);
  else if (s.sick) led::set(led::Pattern::SickPulse);
  else if (s.dormant) led::set(led::Pattern::Breathe);
  else if (!quiet && !P->asleep() && P->topNeed() != Need::None && P->topNeed() != Need::Tired)
    led::set(led::Pattern::NeedPulse);
  else led::set(led::Pattern::Off);
}

// ---------------------------------------------------------------- chrome
void softKeys(const char* l, const char* m, const char* r) {
  static const int kX[3] = {0, 53, 107}, kW[3] = {53, 54, 53};
  const char* labels[3] = {l, m, r};
  gfx::fillRect(0, 108, display::W, 20, C_BLACK);
  for (int i = 0; i < 3; ++i) {
    if (!labels[i] || !*labels[i]) continue;
    buttons::Id phys = (isFlipped() && i != 1) ? buttons::Id(2 - i) : buttons::Id(i);
    bool held = buttons::held(phys);
    gfx::fillRect(kX[i] + 2, 110, kW[i] - 4, 16, held ? C_CELL_HELD : C_CELL);
    gfx::frameRect(kX[i] + 2, 110, kW[i] - 4, 16, C_BORDER);
    if (labels[i][0] == '^' && !labels[i][1]) {
      int cx = kX[i] + kW[i] / 2;
      for (int row = 0; row < 5; ++row) gfx::fillRect(cx - row, 115 + row, row * 2 + 1, 1, C_TEXT);
    } else if (labels[i][0] == 'v' && !labels[i][1]) {
      int cx = kX[i] + kW[i] / 2;
      for (int row = 0; row < 5; ++row) gfx::fillRect(cx - (4 - row), 115 + row, (4 - row) * 2 + 1, 1, C_TEXT);
    } else {
      display::text(kX[i] + kW[i] / 2, 114, labels[i], C_TEXT, 1);
    }
  }
  // long-press fill (Home: RIGHT = screen off; elsewhere: MIDDLE = back)
  uint32_t nowMs = millis();
  if (scene == Scene::Home && !P->s.dormant && rightDown) {
    uint32_t t = nowMs - rightDownMs;
    if (t > 120) gfx::fillRect(kX[2] + 2, 124, (int)((kW[2] - 4) * (t > 400 ? 400 : t) / 400), 2, C_ACCENT);
  } else if (scene != Scene::Home && midDown && !midLongFired) {
    uint32_t t = nowMs - midDownMs;
    if (t > 150) gfx::fillRect(55, 124, (int)(50 * (t > 600 ? 600 : t) / 600), 2, C_ACCENT);
  }
}

void statusStrip() {
  gfx::fillRect(0, 0, display::W, 12, C_STRIP);
  char clk[8];
  auto cs = P->s.settings.clock;
  if (cs == pet::ClockState::None) {
    snprintf(clk, sizeof(clk), "--:--");
  } else {
    int m = localMinutes(nowEpoch());
    snprintf(clk, sizeof(clk), "%s%02d:%02d", cs == pet::ClockState::Approx ? "~" : "", m / 60, m % 60);
  }
  int endX = 3 + display::text(3, 2, clk, C_DIM);
  if (cs != pet::ClockState::None) {  // today's date, short (dd.mm.), right after the time
    char d[24];
    formatDate(nowEpoch(), d, sizeof(d), false);
    endX = endX + 5 + display::text(endX + 5, 2, d, C_DIM);
  }
  if (P->s.settings.paused) display::text(endX + 4, 2, "II", C_DIM);
  display::text(122, 2, P->s.name[0] ? P->s.name : "Pebblit", C_TEXT, 1);
  // mood dot: same LUT entry as the glow-seam
  gfx::fillEllipse(display::W - 9, 5, 3, 3, C_SEAM);
}

void drawPips(int x, int y, const art::Sprite& glyph, uint8_t value, const char* label = nullptr) {
  if (label) {  // name first, then glyph + pips
    display::text(x, y - 1, label, C_DIM);
    x += 40;
  }
  gfx::blit(glyph, x, y, 1);
  int n = (value + 10) / 20;  // 0..5
  for (int i = 0; i < 5; ++i) gfx::fillRect(x + 10 + i * 8, y + 1, 6, 4, i < n ? C_TEXT : C_CELL);
}

void drawToast(uint32_t now) {
  if (!toast[0]) return;
  if (pet::timeReached(now, toastUntilMs)) {
    toast[0] = '\0';
    return;
  }
  int w = display::textWidth(toast) + 8;
  gfx::fillRect(80 - w / 2, 16, w, 12, C_CELL);
  gfx::frameRect(80 - w / 2, 16, w, 12, C_BORDER);
  display::text(80, 18, toast, C_TEXT, 1);
}

// ---------------------------------------------------------------- the pet on stage
const art::FormFrames& formFor(Stage st) {
  switch (st) {
    case Stage::Child: return art::kForms[1];
    case Stage::Brightstone: return art::kForms[2];
    case Stage::Cobble: return art::kForms[3];
    case Stage::Elder: return art::kForms[4];
    case Stage::Skimmer: return art::kForms[5];
    case Stage::Driftle: return art::kForms[6];
    default: return art::kForms[0];
  }
}

const art::FormFrames& form() { return formFor(P->s.stage); }

const art::Sprite& idleFrame(uint32_t now, bool& puff) {
  puff = (now % 3200) >= 1600;
  if (pet::timeReached(now, nextBlinkMs)) {
    uint32_t blinkEnd = now + 140;
    blinkUntilMs = blinkEnd ? blinkEnd : 1u;
    nextBlinkMs = now + 2500 + esp_random() % 4000;
  }
  bool blink = activeDeadline(now, blinkUntilMs);
  return puff ? (blink ? *form().puff_blink : *form().puff)
              : (blink ? *form().rest_blink : *form().rest);
}

void drawBurrs(int bx, int by, bool flip) {
  static const int8_t kPos[4][2] = {{9, 6}, {27, 4}, {16, 3}, {32, 10}};
  int n = P->burrs();
  for (int i = 0; i < n; ++i) {
    int lx = flip ? (40 - art::burr.w - kPos[i][0]) : kPos[i][0];
    gfx::blitStage(art::burr, bx + lx, by + kPos[i][1]);
  }
}

const char* weatherToast(Weather w) {
  switch (w) {
    case Weather::Mist: return "mist drifts in";
    case Weather::Rain: return "rain begins...";
    case Weather::Storm: return "a storm rolls in";
    case Weather::Snow: return "snowflakes drift";
    default: return "the sky clears";
  }
}

void triggerSnowPuff(uint32_t now) {
  snowDust = 0;
  snowPuffFrames = 8;
  nextSnowDustMs = now + 15000;
  if (P->shakeOffSnow()) {
    showToast("fluffy snow puff!", now);
    app::markDirty();
  }
}

int posMod(int v, int m) {
  int r = v % m;
  return r < 0 ? r + m : r;
}

void weatherStep(uint32_t now) {
  Weather w = P->weather();
  if (!weatherInit) {
    lastShownWeather = w;
    weatherInit = true;
  } else if (w != lastShownWeather) {
    lastShownWeather = w;
    snowDust = 0;
    nextSnowDustMs = 0;
    lightningStage = 0;
    nextLightningMs = 0;
    if (screenOn && scene == Scene::Home && P->s.stage != Stage::Dewstone) showToast(weatherToast(w), now);
  }
  bool onStage = (scene == Scene::Home || scene == Scene::Carousel || scene == Scene::Pantry ||
                  scene == Scene::Brush || scene == Scene::WakeAsk || scene == Scene::SendOff);
  if (w == Weather::Storm && onStage) {
    if (lightningStage > 0) {
      --lightningStage;
    } else if (nextLightningMs == 0) {
      nextLightningMs = now + 5000 + esp_random() % 7000;
    } else if (int32_t(now - nextLightningMs) >= 0) {
      lightningStage = 2;
      nextLightningMs = now + 10000 + esp_random() % 8000;
      if (screenOn && !P->inQuietHours(nowEpoch()) && led::get() == led::Pattern::Off)
        led::set(led::Pattern::StormPulse);
    }
  } else {
    lightningStage = 0;
    nextLightningMs = 0;
  }
  bool canSnow = (w == Weather::Snow && !P->s.dormant && P->s.sleep == Sleep::Awake && P->s.stage != Stage::Dewstone);
  if (!canSnow) {
    snowDust = 0;
    nextSnowDustMs = 0;
  } else if (scene == Scene::Home && anim == Anim::None && rollX == 0) {
    if (nextSnowDustMs == 0) nextSnowDustMs = now + 8000;
    else if (snowDust < 3 && int32_t(now - nextSnowDustMs) >= 0) {
      ++snowDust;
      nextSnowDustMs = now + 8000;
    }
  }
  if (snowPuffFrames > 0) --snowPuffFrames;
}

void drawRainStreak(int sx, int sy, int len, int slant, uint8_t col) {
  for (int k = 0; k < len; ++k) {
    int px = sx - (k * slant) / len;
    int py = sy + k;
    if (px >= 0 && px < display::W && py >= gfx::STAGE_Y && py < gfx::STAGE_Y + gfx::STAGE_LH * 2)
      display::fb[py * display::W + px] = col;
  }
}

void drawWeatherBack(uint32_t now, Season season, Weather weather, bool night) {
  constexpr int kStageH = gfx::STAGE_LH * 2;
  gfx::setClip(0, gfx::STAGE_Y, display::W, kStageH);
  switch (weather) {
    case Weather::Clear: {
      if (season == Season::Spring) {  // 5 drifting pink blossom petals
        for (int i = 0; i < 5; ++i) {
          int t = int(now / 160) + i * 19;
          int sx = posMod(i * 31 + t * 2 + ((t / 3) % 3) - 1, display::W);
          int sy = gfx::STAGE_Y + posMod(i * 23 + t, kStageH - 12);
          gfx::fillRect(sx, sy, 2, 2, W_PETAL);
        }
      } else if (season == Season::Summer && !night) {  // 5 warm sun-motes (night already has glow-specks)
        for (int i = 0; i < 5; ++i) {
          if (((now / 350 + i * 2) % 4) == 0) continue;
          int sx = posMod(i * 33 + int(now / 260) * (i % 2 ? 1 : -1), display::W);
          int sy = gfx::STAGE_Y + 14 + (i * 15) % 52 + int((now / 600 + i) % 3) * 2;
          gfx::fillRect(sx, sy, 2, 2, E_GLOW);
        }
      } else if (season == Season::Autumn) {  // 5 tumbling leaves
        static const uint8_t kLeafCol[3] = {W_LEAF, 11, 9};
        for (int i = 0; i < 5; ++i) {
          int t = int(now / 150) + i * 23;
          int sx = posMod(i * 37 + t * 2, display::W);
          int sy = gfx::STAGE_Y + posMod(i * 19 + t * 2, kStageH - 10);
          gfx::fillRect(sx, sy, 3, 2, kLeafCol[i % 3]);
        }
      } else if (season == Season::Winter) {  // 5 faint frosty horizon glints
        for (int i = 0; i < 5; ++i) {
          if (((now / 250 + i * 3) % 4) != 0) continue;
          int sx = 12 + posMod(i * 31 + int(now / 1000) * 5, display::W - 24);
          int sy = gfx::STAGE_Y + 8 + (i * 11) % 36;
          gfx::fillRect(sx, sy, 2, 2, E_FOAM);
        }
      }
      break;
    }
    case Weather::Mist: {  // 5 soft drifting horizontal river-mist ribbons
      for (int i = 0; i < 5; ++i) {
        int baseX = posMod(int(now / 180) * (i % 2 ? 1 : -1) + i * 37, display::W + 44) - 22;
        int sy = gfx::STAGE_Y + 34 + i * 5;
        uint8_t col = (i % 2) ? E_WATER_LIGHT : E_FOAM;
        for (int k = 0; k < 36; k += 4) gfx::fillRect(baseX + k, sy, 3, 1, col);
        for (int k = 2; k < 30; k += 6) gfx::fillRect(baseX + k, sy + 1, 2, 1, E_WATER_LIGHT);
      }
      break;
    }
    case Weather::Rain: {  // 12 slanted back-layer drops
      int t = int(now / 55);
      for (int i = 0; i < 12; ++i) {
        int sx = posMod(i * 17 - (t + i * 5), display::W);
        int sy = gfx::STAGE_Y + posMod(i * 19 + t * 4, kStageH);
        drawRainStreak(sx, sy, 4, 1, E_WATER_LIGHT);
      }
      break;
    }
    case Weather::Storm: {  // 18 steeper storm streaks
      int t = int(now / 45);
      for (int i = 0; i < 18; ++i) {
        int sx = posMod(i * 13 - (t * 2 + i * 7), display::W);
        int sy = gfx::STAGE_Y + posMod(i * 17 + t * 6, kStageH);
        drawRainStreak(sx, sy, 6, 2, E_WATER_LIGHT);
      }
      break;
    }
    case Weather::Snow: {  // 12 slow drifting snowflakes
      int t = int(now / 170);
      static const int8_t kSway[8] = {0, 1, 2, 1, 0, -1, -2, -1};
      for (int i = 0; i < 12; ++i) {
        int sx = posMod(i * 15 + 7 + kSway[(t + i) & 7] * 2, display::W);
        int sy = gfx::STAGE_Y + posMod(i * 13 + t * 2, kStageH);
        gfx::fillRect(sx, sy, 2, 2, E_FOAM);
      }
      break;
    }
  }
  gfx::resetClip();
}

void drawWeatherFront(uint32_t now, Weather weather, int bx, int by, bool petPresent) {
  constexpr int kStageH = gfx::STAGE_LH * 2;
  gfx::setClip(0, gfx::STAGE_Y, display::W, kStageH);
  if (weather == Weather::Rain || weather == Weather::Storm) {
    bool storm = (weather == Weather::Storm);
    int nDrops = storm ? 4 : 3;
    int t = int(now / (storm ? 45 : 55));
    for (int i = 0; i < nDrops; ++i) {
      // Constrain foreground streaks to side lanes so crack-eyes & burrs stay unobstructed
      int lane = (i % 2 == 0) ? (4 + ((i * 19 + 40 - (t % 40)) % 38)) : (118 + ((i * 17 + 40 - (t % 40)) % 38));
      int sy = gfx::STAGE_Y + ((i * 29 + t * (storm ? 6 : 4)) % kStageH);
      drawRainStreak(lane, sy, storm ? 6 : 4, storm ? 2 : 1, E_FOAM);
    }
    int nSplash = storm ? 5 : 3;
    int st = int(now / 125);
    static const uint8_t kSpX[5] = {10, 68, 22, 58, 40};
    static const uint8_t kSpY[5] = {34, 36, 44, 43, 45};
    for (int i = 0; i < nSplash; ++i) {
      int ph = (st + i * 3) % 6;
      int sx = kSpX[i] * 2, sy = STAGE_PY(kSpY[i]);
      if (ph == 0) gfx::fillRect(sx, sy - 1, 2, 2, E_FOAM);
      else if (ph == 1) gfx::fillRect(sx - 2, sy, 6, 1, E_WATER_LIGHT);
    }
  } else if (weather == Weather::Snow) {
    int t = int(now / 170);
    for (int i = 0; i < 3; ++i) {
      int lane = (i % 2 == 0) ? (6 + (i * 13) % 34) : (120 + (i * 11) % 34);
      int sy = gfx::STAGE_Y + ((i * 31 + t * 2) % kStageH);
      gfx::fillRect(lane, sy, 2, 2, i == 0 ? C_WHITE : E_FOAM);
    }
    // Subtle 1-logical-px frost specks perched on the foreground moss mounds
    static const uint8_t kMossSnow[6][2] = {{4, 41}, {8, 43}, {12, 42}, {69, 43}, {73, 42}, {76, 45}};
    for (auto& p : kMossSnow) gfx::fillRect(p[0] * 2, STAGE_PY(p[1]), 2, 2, E_FOAM);
    // Light 1-logical-px frost specks hugging Pebblit's back contour (never floating above head)
    if (petPresent && snowDust > 0 && anim == Anim::None) {
      int yOff = (P->s.stage == Stage::Skimmer) ? 4 : (P->s.stage == Stage::Elder) ? 2 : 0;
      static const int8_t kBackSnow[3][2] = {{11, 7}, {20, 6}, {28, 8}};
      for (int i = 0; i < snowDust && i < 3; ++i)
        gfx::fillRect((bx + kBackSnow[i][0]) * 2, STAGE_PY(by + kBackSnow[i][1] + yOff), 2, 2, C_WHITE);
    }
  }
  if (snowPuffFrames > 0) {
    int step = 8 - snowPuffFrames;
    static const int8_t kDx[8] = {-3, -2, -1, 0, 1, 2, 3, 0};
    static const int8_t kDy[8] = {-1, -2, -3, -3, -3, -2, -1, -2};
    for (int i = 0; i < 8; ++i) {
      int sx = (bx + 20) * 2 + kDx[i] * (3 + step * 2);
      int sy = STAGE_PY(by + 7) + kDy[i] * (2 + step);
      gfx::fillRect(sx, sy, 2, 2, (i % 2) ? C_WHITE : E_FOAM);
    }
  }
  gfx::resetClip();
}

void drawStage(uint32_t now) {
  const auto& s = P->s;
  bool night = P->inQuietHours(nowEpoch()) || s.sleep == Sleep::Bedtime;
  Season curSeason = P->season();
  Weather curWeather = P->weather();
  uint8_t flashAmt = lightningStage == 2 ? 180 : lightningStage == 1 ? 80 : 0;
  gfx::envPalette(night, s.roomTheme, curSeason, curWeather, flashAmt);
  gfx::sickTint(s.sick);
  gfx::blitStage(art::riverbank, 0, 0);
  if (night) {  // drifting glow-specks over the water
    for (int i = 0; i < 6; ++i) {
      int x = (i * 23 + int(now / 300) * (i % 2 ? 1 : -1) + 400) % 80;
      int y = 24 + (i * 7) % 14 + int((now / 700 + i) % 3);
      gfx::fillRect(x * 2, gfx::STAGE_Y + y * 2, 2, 2, E_GLOW);
    }
  }
  drawWeatherBack(now, curSeason, curWeather, night);

  int dx = 0, dy = 0;
  bool flip = false;
  const art::Sprite* body = nullptr;
  bool puff = false;

  static const int8_t kHop[] = {0, -2, -4, -5, -4, -2, 0, 1, 0, -2, -3, -2, 0, 0};
  const int f = animFrame;
  bool idleDream = false;
  if (anim == Anim::Tuck) {  // yawn, sink, settle into the moss bed
    body = f < 6 ? form().eat0 : f < 12 ? form().tired : form().sleep;
    dy = f < 6 ? -1 : f < 12 ? 1 : 1;
  } else if (s.dormant) {
    body = form().sleep;
    dy = ((now / 1000) % 2) ? 0 : 1;  // tiny breathing bob
  } else if (s.sleep != Sleep::Awake) {
    body = form().sleep;
    dy = ((now / 1600) % 2);
  } else if (scene == Scene::Lift) {
    bool up = lf.phase == 1 && lf.ok;
    body = up ? form().happy1 : lf.phase == 1 ? form().refuse : form().eat0;  // strain, then triumph or wobble
    dy = up ? -2 : 1;
    if (lf.phase == 0) dx = ((now / 90) % 2) ? 1 : 0;  // trembling with effort
  } else if (scene == Scene::Dance && int32_t(now - dn.start) > 0) {
    uint32_t t = now - dn.start, k = t / dn.beat;
    body = k % 2 ? form().happy0 : form().happy1;
    flip = k % 4 >= 2;
    dx = k % 4 == 1 ? 3 : k % 4 == 3 ? -3 : 0;
    dy = (t % dn.beat) < dn.beat / 3 ? -3 : 0;
  } else if (anim != Anim::None) {
    switch (anim) {
      case Anim::Eat:
        if (f < 6) { body = form().eat0; dy = -1; }                         // mouth open, leaning in
        else if (f == 6) { body = form().chew; }                           // chomp!
        else if (f < 20) { body = (f / 2) % 2 ? form().chew : form().eat1; dy = (f % 4 < 2) ? 0 : 1; }
        else { body = f % 2 ? form().happy1 : form().happy0; dy = kHop[(f - 20) % 14]; }
        break;
      case Anim::Snack:
        if (f < 6) { body = form().eat0; dy = -2; }                         // looking up, mouth open
        else if (f < 10) { body = f % 2 ? form().happy1 : form().happy0; dy = f % 2 ? -1 : 1; }
        else if (f < 16) { body = (f / 2) % 2 ? form().chew : form().eat1; }
        else { body = form().happy0; dy = kHop[(f - 16) % 14]; }
        break;
      case Anim::Happy:
      case Anim::Hi:
        body = f % 2 ? form().happy1 : form().happy0;
        dy = kHop[f % 14];
        break;
      case Anim::Revive:
        if (f < 6) body = form().tired;
        else { body = f % 2 ? form().happy1 : form().happy0; dy = kHop[(f - 6) % 14]; }
        break;
      case Anim::Wake:
        if (f < 6) { body = form().tired; dy = 1; }
        else if (f < 9) { body = form().eat0; dy = -1; }                    // a big yawn
        else { body = f % 2 ? form().happy1 : form().happy0; dy = kHop[(f - 9) % 14]; }
        break;
      case Anim::Refuse:
        body = form().refuse;
        dx = f < 8 ? ((f % 2) ? 1 : -1) : 0;
        break;
      case Anim::Read:
        if (f < 28) {
          body = (f % 10 == 4) ? form().rest_blink : form().rest;
          dx = ((f / 6) % 2) ? 1 : -1;
        } else {
          body = f % 2 ? form().happy1 : form().happy0;
          dy = kHop[(f - 28) % 14];
        }
        break;
      case Anim::Brush:
        body = form().happy0;
        dx = (f % 2) ? 1 : -1;  // a ticklish giggle
        break;
      case Anim::Tea:
        if (f < 5) body = form().happy0;
        else if (f < 18) { body = (f / 3) % 2 ? form().chew : form().eat0; dy = 0; }  // sip, sip
        else { body = form().happy0; dy = kHop[(f - 18) % 14] / 2; }
        break;
      case Anim::Evolve: body = form().happy0; dy = (f / 2) % 2 ? -1 : 0; break;
      case Anim::Dizzy: body = form().refuse; dx = (f % 4 < 2) ? 1 : -1; break;
      case Anim::Farewell:
        body = form().rest;
        dx = f * 2;  // rolls off the stage edge into the water
        flip = true;
        break;
      default: break;
    }
  } else if (nuzzling || int32_t(nuzzleGlowUntil - now) > 0) {
    body = form().happy0;
    dy = 2;  // presses toward the glass
  } else {
    Need n = P->topNeed();
    if (n == Need::Hungry || n == Need::Tired) {
      body = n == Need::Tired ? form().tired : form().sad;
      dy = 2;  // sunk low into the water
    } else if (n == Need::Bored) {
      body = form().sad;
      dx = ((now / 600) % 4 == 1) ? 1 : ((now / 600) % 4 == 3) ? -1 : 0;  // slow rocking
    } else if (s.sick) {
      body = &idleFrame(now, puff);
      dx = (frame % 4 == 0) ? 1 : (frame % 4 == 2 ? -1 : 0);  // shiver
    } else {
      body = &idleFrame(now, puff);
      dy = -1;  // perched high: content
      uint32_t ph = now % 8000;  // every 8 s, a little personality moment
      if (ph < 1600) {
        switch (P->dominant()) {
          case pet::Trait::Curious:  // looks around
            flip = ph < 800;
            dx = ph < 800 ? -2 : 2;
            break;
          case pet::Trait::Playful:  // two little bounces
            body = form().happy0;
            dy = (ph / 200) % 2 ? -3 : 0;
            break;
          case pet::Trait::Shy:  // ducks into the water, then peeks
            body = form().rest_blink;
            dy = ph < 1000 ? 3 : 1;
            break;
          case pet::Trait::HungryHearted:  // daydreams of crackers
            body = (ph / 200) % 2 ? form().chew : form().rest;
            idleDream = true;
            break;
          case pet::Trait::Calm:  // a long, slow, contented breath
            body = form().rest_blink;
            dy = ph < 800 ? 0 : 1;
            break;
          default: break;
        }
      }
    }
    if (s.groggy && (now / 4000) % 2 == 0) body = form().tired;
    if (curWeather == Weather::Storm) {  // hunkers down slightly in a storm, blinks at distant sky-flash
      dy += (P->dominant() == pet::Trait::Shy) ? 2 : 1;
      if (lightningStage > 0) {
        body = form().rest_blink;
        dx += (lightningStage == 2 ? -1 : 1);
      }
    }
  }

  const int bx = PET_LX + dx + rollX, by = PET_LY + dy;
  if (s.wanderedOff && s.dormant) {  // only its leaf note is here, and a rolled trail leading downstream
    gfx::blitStage(art::leaf_note, 29, 25);
    gfx::blitStage(art::tiny_tracks, 51, 36);
  } else
    gfx::blitStage(*body, bx, by, flip);
  if (s.sleep == Sleep::Bed && !s.dormant) gfx::blitStage(art::moss_bed, 17, 33);  // over the pet's base
  if (!s.dormant && s.sleep == Sleep::Awake && scene != Scene::Lift && scene != Scene::Dance) drawBurrs(bx, by, flip);
  if (scene == Scene::Lift) {  // a twig barbell with a weight on each end
    bool up = lf.phase == 1 && lf.ok;
    int barY = STAGE_PY(PET_LY + (up ? -5 : 9));
    int cx = (PET_LX + 20 + dx) * 2, w = 3 + lf.round * 2;
    gfx::fillRect(cx - 34, barY - 1, 68, 4, C_OUTLINE);
    gfx::fillRect(cx - 33, barY, 66, 2, uint8_t(11));
    for (int sd = -1; sd <= 1; sd += 2) {
      gfx::fillEllipse(cx + sd * 34, barY + 1, w + 1, w + 2, C_OUTLINE);
      gfx::fillEllipse(cx + sd * 34, barY + 1, w, w + 1, uint8_t(32 + 4));
      gfx::fillEllipse(cx + sd * 34 - 1, barY - 1, w / 2, w / 2, uint8_t(32 + 5));
    }
    if (lf.phase == 0) gfx::blitStage(art::sweat_drop, PET_LX + 34 + dx, PET_LY + 3 + int((now / 150) % 4));
    if (up) {
      gfx::blitStage(art::sparkle_big, PET_LX + 2, PET_LY - 6);
      gfx::blitStage(art::sparkle_big, PET_LX + 32, PET_LY - 4);
    }
  }
  if (anim == Anim::Dizzy)  // little stars circling its head
    for (int i = 0; i < 3; ++i) {
      int a = (animFrame * 2 + i * 4) % 12;
      static const int8_t kCx[12] = {0, 3, 5, 6, 5, 3, 0, -3, -5, -6, -5, -3}, kCy[12] = {-3, -3, -2, 0, 2, 3, 3, 3, 2, 0, -2, -3};
      gfx::blitStage((i % 2) ? art::sparkle0 : art::sparkle1, PET_LX + 18 + rollX + kCx[a] * 2, PET_LY - 3 + kCy[a]);
    }
  const bool present = !s.dormant && scene != Scene::Hatch;
  if (present && s.clean < 60) {  // dirt: one spot, then two, then three (under the waterline)
    gfx::blitStage(art::mud_spot_a, bx + 5, by + 16);
    if (s.clean < 40) gfx::blitStage(art::mud_spot_b, bx + 25, by + 18);
    if (s.clean < 20) gfx::blitStage(art::mud_spot_c, bx + 5, by + 10);
  }
  gfx::blitStage((frame / 4) % 2 ? art::waterline1 : art::waterline0, (gfx::STAGE_LW - 48) / 2, 38);
  bool backSnowOk = present && s.sleep == Sleep::Awake && body != form().sad && body != form().tired;
  drawWeatherFront(now, curWeather, bx, by, backSnowOk);
  if (s.dormant && !s.wanderedOff) gfx::blitStage(art::leaf_blanket, 19, 37);
  if (present && s.sleep == Sleep::Awake && anim == Anim::None) {
    const bool alt = (frame / 4) % 2;
    if (s.clean < 20) {  // very dirty: dust and a little smell
      gfx::blitStage(alt ? art::dust_puff1 : art::dust_puff0, bx - 6, by + 13);
      gfx::blitStage(alt ? art::stink_wisp1 : art::stink_wisp0, alt ? bx + 2 : bx + 34, by - 2 - int(frame % 4) / 2);
    }
    if (s.sick && (now / 2500) % 2 == 0) gfx::blitStage(art::sniffle_drip, bx + 18, by + 13);
    if (scene == Scene::Home) {
      Need n = P->topNeed();
      if (n == Need::Hungry && (now / 700) % 2 == 0) gfx::blitStage(art::tummy_rumble, bx + 37, by + 13);
      if (n == Need::Bored) gfx::blitStage(art::bored_dots, bx + 31, by);
      if (int32_t(sweatyUntil - now) > 0) gfx::blitStage(art::sweat_beads, bx + 14, by + 6);
    }
  }  // tucked up to the chin, after the waterline

  // floating z's while asleep / dormant
  if ((s.dormant && !s.wanderedOff) || (!s.dormant && s.sleep != Sleep::Awake)) {
    for (int i = 0; i < 2; ++i) {
      int t = int((now / 200 + i * 8) % 16);
      gfx::blitStage(art::zz, PET_LX + 30 + t / 4, PET_LY - 2 - t / 2);
    }
  }
  if (idleDream) {  // a tiny thought of a cracker
    gfx::fillEllipse((bx + 34) * 2, gfx::STAGE_Y + (by - 4) * 2, 9, 7, C_WHITE);
    gfx::blitStage(art::cracker, bx + 31, by - 7);
  }
  // reaction overlays
  const int mx = PET_LX + 17 + rollX, my = PET_LY + 15;  // the mouth
  if (anim == Anim::Eat) {
    if (f < 6) {  // the cracker arcs in from the right
      int x = mx + 26 - f * 26 / 5, y = my - 12 + f * 12 / 5 - f * (5 - f) / 2;
      gfx::blitStage(art::cracker, x, y);
    } else if (f < 20) {
      for (int i = 0; i < 4; ++i) {  // crumbs burst out, then tumble into the water
        int t = f - 6;
        int x = mx + (i - 2) * (2 + t / 3), y = my + 1 + t * (i % 2 ? 2 : 1) / 2;
        if (y < 40) gfx::blitStage(i % 2 ? art::crumb2 : art::crumb, x, y);
      }
    } else if (f < 25) {
      gfx::blitStage(art::sparkle_big, PET_LX + 30, PET_LY - 2 + (f - 20) / 2);
    }
  }
  if (anim == Anim::Snack) {
    if (f < 6) gfx::blitStage(art::raindrop, mx + 1, PET_LY - 10 + f * 3);  // the drop falls in
    else if (f < 10) gfx::blitStage(f % 2 ? art::splash1 : art::splash0, mx - 5, PET_LY + 1);
    else if (f >= 16) gfx::blitStage(art::sparkle_big, PET_LX + 30, PET_LY - 1);
  }
  if (anim == Anim::Brush) {  // the leaf brush sweeps across the fluff from the pressed side, a burr flies off
    bool fromRight = (brushLast == int(Btn::R));
    const art::Sprite& br = f % 2 ? art::bristle1 : art::bristle0;
    int brX = fromRight ? (bx + 38 - br.w - f * 3) : (bx + 2 + f * 3);
    gfx::blitStage(br, brX, by + 1 + (f % 2), fromRight);
    if (f >= 2) {
      int buX = fromRight ? (bx + 12 - art::burr.w - f * 2) : (bx + 28 + f * 2);
      gfx::blitStage(art::burr, buX, by + 2 - f * 2);
    }
  }
  if (anim == Anim::Tea) {
    if (f < 18) {
      int x = f < 5 ? mx + 26 - f * 3 : mx + 9;
      gfx::blitStage((frame / 3) % 2 ? art::teacup1 : art::teacup0, x, my - 4);
    } else {
      for (int i = 0; i < 2; ++i)  // warmth spreads through it
        gfx::blitStage(art::warmth_puff, PET_LX + 10 + i * 16, PET_LY + 2 - (f - 18) - i * 3);
    }
  }
  if (anim == Anim::Tuck && f >= 12) {
    gfx::blitStage(art::moss_bed, 17, 33);
    gfx::blitStage(art::zz_big, PET_LX + 30, PET_LY - 2 - (f - 12) / 2);
  }
  if (anim == Anim::Read) {
    // Open storybook in front of Pebblit, turning pages every ~0.75 s
    gfx::blitStage((f / 6) % 2 ? art::book1 : art::book0, PET_LX + 15, PET_LY + 19);
    if (f >= 10 && f < 28 && (f % 8) < 4)
      gfx::blitStage(art::warmth_puff, PET_LX + 28, PET_LY + 2 - (f % 8));
    if (f >= 28) gfx::blitStage(art::sparkle_big, PET_LX + 30, PET_LY - 2);
  }
  if (anim == Anim::Refuse || anim == Anim::Dizzy)
    gfx::blitStage(art::sweat_drop, bx + 33, by + 2 + (f % 8) / 2);
  if (anim == Anim::Hi || anim == Anim::Revive) {
    gfx::blitStage(art::sparkle_big, PET_LX + 2, PET_LY - 3 + (f % 4));
    gfx::blitStage(art::sparkle_big, PET_LX + 32, PET_LY - 1 - (f % 4));
  }
  if ((nuzzling || int32_t(nuzzleGlowUntil - now) > 0) && anim == Anim::None)  // warm glows float up after a nuzzle
    for (int i = 0; i < 2; ++i) {
      int t = int((frame + i * 6) % 12);
      gfx::blitStage(art::warmth_puff, bx + 12 + i * 12, by + 4 - t);
    }
  if (anim == Anim::Evolve && animFrame < 32 && animFrame % 3 == 0)  // shrink-and-grow flash
    gfx::blitStage(art::evolve_flash, PET_LX, PET_LY);
  if (s.stage == Stage::Child && s.sleep != Sleep::Awake && !s.dormant) {  // dreams of its leaning form
    gfx::fillEllipse(134, 30, 22, 14, C_STRIP);
    gfx::fillEllipse(112, 46, 3, 3, C_STRIP);
    gfx::blitSolid(*formFor(P->leaningAdult()).rest, 114, 18, 1, C_DIM);
  }
  if (anim == Anim::Happy || anim == Anim::Revive || anim == Anim::Evolve) {
    for (int i = 0; i < 3; ++i) {
      int x = PET_LX + 4 + int((animFrame * 7 + i * 13) % 32);
      int y = PET_LY + int((animFrame * 3 + i * 5) % 12);
      gfx::blitStage((animFrame + i) % 2 ? art::sparkle0 : art::sparkle1, x, y);
    }
  }
}

void drawBubble(uint32_t now) {
  Need n = P->topNeed();
  const auto& s = P->s;
  if (s.dormant) {
    gfx::fillRect(4, 15, 152, 12, C_CELL);
    display::text(80, 17, s.wanderedOff ? "exploring - call it home" : "deep asleep - wake gently", C_TEXT, 1);
    return;
  }
  if (n == Need::None || anim != Anim::None) return;
  // thought bubble, upper left, with the need's icon
  gfx::fillEllipse(24, 32, 17, 14, C_WHITE);
  gfx::fillEllipse(44, 50, 3, 3, C_WHITE);
  gfx::fillEllipse(49, 57, 2, 2, C_WHITE);
  const art::Sprite* icon = &art::icon_pantry;
  switch (n) {
    case Need::Sick: icon = &art::icon_mend; break;
    case Need::Tired: icon = &art::icon_bed; break;
    case Need::Mossy: icon = &art::icon_brush; break;
    case Need::Bored: icon = &art::icon_play; break;
    default: break;
  }
  gfx::blit(*icon, 12, 20, 2);
  if (P->needCount() > 1) gfx::fillEllipse(38, 22, 2, 2, C_WARN);  // "+" more needs waiting
  P->markShown(n);
  (void)now;
}

const char* bubbleAction() {
  if (P->s.dormant) return "Nuzzle";
  if (P->asleep()) return "Wake";
  switch (P->topNeed()) {
    case Need::Hungry: return "Feed";
    case Need::Mossy: return "Brush";
    case Need::Bored: return "Play";
    case Need::Tired: return "Bed";
    case Need::Sick: return "Tea";
    default: return "Hi!";
  }
}

// ---------------------------------------------------------------- scenes: draw
bool peeking(uint32_t now) { return activeDeadline(now, peekUntilMs); }

void drawHome(uint32_t now) {
  if (!sendOffAsked && anim == Anim::None && P->sendOffOffered() && !P->asleep()) {
    sendOffAsked = true;
    scene = Scene::SendOff;
  }
  drawStage(now);
  drawBubble(now);
  statusStrip();
  if (peeking(now)) {  // status peek overlay
    gfx::fillRect(50, 16, 106, 50, C_STRIP);
    gfx::frameRect(50, 16, 106, 50, C_BORDER);
    drawPips(54, 20, art::glyph_cracker, P->s.full, "food");
    drawPips(54, 31, art::glyph_spark, P->s.joy, "joy");
    drawPips(54, 42, art::glyph_droplet, P->s.clean, "clean");
    drawPips(54, 53, art::glyph_moon, P->s.energy, "energy");
  }
  drawToast(now);
  if (P->s.dormant) softKeys("Nuzzle", "Tea", "Brush");
  else softKeys(nuzzling ? "Nuzzle" : peeking(now) ? "Hide" : "Look", bubbleAction(), "Menu");
}

struct Item {
  const char* name;
  const art::Sprite* icon;
};
const Item kItems[] = {{"Pantry", &art::icon_pantry}, {"Brush", &art::icon_brush},   {"Play", &art::icon_play},
                       {"Read", &art::icon_read},     {"Bed", &art::icon_bed},       {"Mend", &art::icon_mend},
                       {"Status", &art::icon_status}, {"Settings", &art::icon_settings}, {"Shop", &art::icon_shop}};
constexpr int kAllItems = sizeof(kItems) / sizeof(kItems[0]);
// Indices into kItems - keep in step with the table above (openItem / bubbleAct / buildMenu use these).
enum ItemId : int { kItPantry, kItBrush, kItPlay, kItRead, kItBed, kItMend, kItStatus, kItSettings, kItShop, kItCount };
static_assert(kItCount == kAllItems, "ItemId out of step with kItems");
// While it sleeps, the menu is quiet: only Status and Settings (nothing that needs it awake).
int menuIds[kAllItems];
int kItemCount = kAllItems;
void buildMenu() {
  kItemCount = 0;
  bool quiet = P->asleep();
  for (int i = 0; i < kAllItems; ++i)
    if (!quiet || i == kItStatus || i == kItSettings) menuIds[kItemCount++] = i;
  if (carouselIdx >= kItemCount) carouselIdx = 0;
}

void drawCarousel(uint32_t now) {
  buildMenu();
  drawStage(now);
  gfx::fillRect(20, 20, 120, 80, C_STRIP);
  gfx::frameRect(20, 20, 120, 80, C_BORDER);
  for (int d = -1; d <= 1; ++d) {
    int i = (carouselIdx + d + kItemCount) % kItemCount;
    if (d == 0) gfx::blit(*kItems[menuIds[i]].icon, 62, 28, 3);
    else if (kItemCount > 2 || d > 0) gfx::blit(*kItems[menuIds[i]].icon, d < 0 ? 26 : 110, 40, 2);
  }
  display::text(80, 80, kItems[menuIds[carouselIdx]].name, C_TEXT, 1);
  for (int i = 0; i < kItemCount; ++i) gfx::fillRect(80 - kItemCount * 4 + i * 8, 92, 4, 3, i == carouselIdx ? C_TEXT : C_CELL);
  statusStrip();
  drawToast(now);
  softKeys("<", "OK", ">");
}

void drawPantry(uint32_t now) {
  drawStage(now);
  bool hasBerry = P->s.riverBerry > 0;
  int count = hasBerry ? 3 : 2;
  if (pantryIdx >= count) pantryIdx = 0;
  gfx::fillRect(16, 24, 128, 64, C_STRIP);
  gfx::frameRect(16, 24, 128, 64, C_BORDER);
  for (int i = 0; i < count; ++i) {
    int x = hasBerry ? (24 + i * 40) : (40 + i * 52);
    int w = hasBerry ? 32 : 36;
    if (i == pantryIdx) gfx::frameRect(x - 2, 30, w, 36, C_ACCENT);
    if (i == 0) gfx::blit(art::cracker, x + (hasBerry ? 2 : 1), 38, 3);
    else if (i == 1) gfx::blit(art::raindrop, x + (hasBerry ? 6 : 6), 36, 3);
    else gfx::blit(art::river_berry, x + 3, 36, 3);
  }
  char label[28];
  if (pantryIdx == 0) snprintf(label, sizeof(label), "Mineral cracker");
  else if (pantryIdx == 1) snprintf(label, sizeof(label), "Rain drop");
  else snprintf(label, sizeof(label), "River Berry (x%u)", P->s.riverBerry);
  display::text(80, 72, label, C_TEXT, 1);
  statusStrip();
  drawToast(now);
  softKeys("<", "Give", ">");
}

void drawShop(uint32_t now) {
  const auto& s = P->s;
  memset(display::fb, C_STRIP, sizeof(display::fb));
  statusStrip();
  char hdr[28];
  snprintf(hdr, sizeof(hdr), "Dew Shop  %u dew", s.dew);
  display::text(80, 15, hdr, C_ACCENT, 1);
  static constexpr int kRows = 7;  // 0 berry, 1..4 themes 0..3, 5 mystery pebble, 6 back
  int top = shopIdx > 3 ? shopIdx - 3 : 0;
  if (top > kRows - 5) top = kRows - 5;
  for (int row = 0; row < 5 && top + row < kRows; ++row) {
    int i = top + row;
    int y = 27 + row * 15;
    if (i == shopIdx) gfx::fillRect(6, y - 1, 148, 13, C_CELL);
    char left[22], right[14];
    if (i == 0) {
      snprintf(left, sizeof(left), "River Berry x%u", s.riverBerry);
      snprintf(right, sizeof(right), "%u dew", pet::rules::kBerryCost);
    } else if (i >= 1 && i <= 4) {
      uint8_t th = uint8_t(i - 1);
      snprintf(left, sizeof(left), "%s", pet::themeName(th));
      if (s.roomTheme == th) snprintf(right, sizeof(right), "active");
      else if (s.ownedThemes & (1u << th)) snprintf(right, sizeof(right), "use");
      else snprintf(right, sizeof(right), "%u dew", pet::themeCost(th));
    } else if (i == 5) {
      snprintf(left, sizeof(left), "Mystery Pebble");
      if (P->souvenirCount() >= pet::rules::kSouvenirCount) snprintf(right, sizeof(right), "all 8!");
      else snprintf(right, sizeof(right), "%u dew", pet::rules::kMysteryCost);
    } else {
      snprintf(left, sizeof(left), "< Back");
      right[0] = 0;
    }
    display::text(10, y + 2, left, i == shopIdx ? C_TEXT : C_DIM);
    if (right[0]) display::text(150, y + 2, right, i == shopIdx ? C_ACCENT : C_DIM, 2);
  }
  drawToast(now);
  const char* mid = "Buy";
  if (shopIdx == 6) mid = "Back";
  else if (shopIdx >= 1 && shopIdx <= 4) {
    uint8_t th = uint8_t(shopIdx - 1);
    if (s.roomTheme == th) mid = "OK";
    else if (s.ownedThemes & (1u << th)) mid = "Use";
    else mid = "Buy";
  } else if (shopIdx == 5 && P->souvenirCount() >= pet::rules::kSouvenirCount) {
    mid = "Done";
  }
  softKeys("^", mid, "v");
}

void drawBrush(uint32_t now) {
  drawStage(now);
  statusStrip();
  drawPips(30, 16, art::glyph_droplet, P->s.clean, "clean");
  drawToast(now);
  softKeys(brushLast == 0 ? "" : "sweep", "done", brushLast == 2 ? "" : "sweep");
}

void drawStatus() {
  memset(display::fb, C_STRIP, sizeof(display::fb));
  statusStrip();
  const auto& s = P->s;
  char line[40];
  if (statusPage == 0) {
    display::text(80, 16, "Needs", C_TEXT, 1);
    drawPips(28, 32, art::glyph_cracker, s.full, "food");
    drawPips(28, 46, art::glyph_spark, s.joy, "joy");
    drawPips(28, 60, art::glyph_droplet, s.clean, "clean");
    drawPips(28, 74, art::glyph_moon, s.energy, "energy");
    if (s.sick) display::text(80, 92, "has the sniffles", C_WARN, 1);
  } else if (statusPage == 2) {
    display::text(80, 16, "Personality", C_TEXT, 1);
    static const char* kNames[5] = {"curious", "playful", "shy", "foodie", "calm"};
    for (int i = 0; i < 5; ++i) {
      int y = 30 + i * 11;
      display::text(28, y, kNames[i], int(P->dominant()) == i ? C_ACCENT : C_DIM);
      gfx::fillRect(80, y + 1, 50, 5, C_CELL);
      gfx::fillRect(80, y + 1, s.traits[i] / 2, 5, C_TEXT);
    }
    snprintf(line, sizeof(line), "%s, loves %s", P->earlyBird() ? "early bird" : "night owl",
             P->favouriteFood() == pet::Food::Cracker ? "crackers" : "rain");
    display::text(80, 88, line, C_TEXT, 1);
  } else if (statusPage == 3) {
    display::text(80, 16, "Journal", C_TEXT, 1);
    char past[400];
    save::readPast(past, sizeof(past));
    if (!past[0]) display::text(80, 50, "no stones have gone", C_DIM, 1), display::text(80, 62, "downriver yet", C_DIM, 1);
    int y = 28;
    for (char* l = strtok(past, "\n"); l && y < 70; l = strtok(nullptr, "\n"), y += 11) display::text(80, y, l, C_TEXT, 1);
    int n = 0;
    for (int i = 0; i < pet::rules::kSouvenirCount; ++i) n += (s.souvenirs >> i) & 1;
    snprintf(line, sizeof(line), "souvenirs %d/%d", n, pet::rules::kSouvenirCount);
    display::text(80, 78, line, C_ACCENT, 1);
    int x = 8;
    for (int i = 0; i < pet::rules::kSouvenirCount; ++i) {
      gfx::fillRect(x, 92, 16, 10, (s.souvenirs >> i) & 1 ? C_TEXT : C_CELL);
      x += 19;
    }
  } else {
    display::text(80, 16, "Life", C_TEXT, 1);
    if (s.stage == Stage::Elder) snprintf(line, sizeof(line), "Elder (was %s)", pet::stageName(s.adultForm));
    else snprintf(line, sizeof(line), "%s", pet::stageName(s.stage));
    display::text(80, 28, line, C_TEXT, 1);
    uint32_t d = s.totalLivedMin / 1440, h = (s.totalLivedMin / 60) % 24;
    snprintf(line, sizeof(line), "age %lud %luh  dew %u", (unsigned long)d, (unsigned long)h, s.dew);
    display::text(80, 40, line, C_DIM, 1);
    snprintf(line, sizeof(line), "%s, %s%s", pet::seasonName(P->season()), pet::weatherName(P->weather()),
             (P->seasonOverridden() || P->weatherOverridden()) ? "*" : "");
    display::text(80, 52, line, C_ACCENT, 1);
    int w = s.bond / 52 + 1;  // 1..5 warmth glyphs, never a meter
    for (int i = 0; i < w; ++i) gfx::blit(art::glyph_warmth, 80 - w * 9 + i * 18, 65, 2);
    snprintf(line, sizeof(line), "answered %u / missed %u", s.ledger.answered, s.ledger.unanswered);
    display::text(80, 82, line, C_DIM, 1);
    if (s.hatchEpoch) {
      char dateStr[24];
      formatDate(s.hatchEpoch, dateStr, sizeof(dateStr));
      snprintf(line, sizeof(line), "hatched %s", dateStr);
      display::text(80, 94, line, C_DIM, 1);
    }
  }
  char pg[16];
  snprintf(pg, sizeof(pg), "%d/4", statusPage + 1);
  display::text(156, 16, pg, C_DIM, 2);
  softKeys("<", "back", ">");
}

enum SetId : uint8_t { S_CLOCK, S_ZONE, S_SUMMER, S_QFROM, S_QUNTIL, S_PAUSE, S_WIFI, S_SYNC, S_MOTION, S_ROTATE, S_NEW, S_ABOUT };
const char* kSettings[] = {"Clock",       "Time zone", "Summer time", "Quiet from",   "Quiet until", "Pause",
                           "WiFi setup",  "Sync time", "Motion setup", "Rotate 180",  "Reset pet",   "About"};
constexpr int kSettingCount = 12;
bool editing = false;
int settingsTop = 0;
bool syncRequested = false;  // a manual sync: report failure too

bool editable(int i) { return i == S_ZONE || i == S_QFROM || i == S_QUNTIL; }

void settingValue(int i, char* v, size_t n) {
  const auto& st = P->s.settings;
  v[0] = 0;
  switch (i) {
    case S_ZONE: snprintf(v, n, "UTC%+d", st.zoneHours); break;
    case S_SUMMER: snprintf(v, n, "%s", st.euSummer ? "EU auto" : "off"); break;
    case S_QFROM: snprintf(v, n, "%02d:00", st.quietStartMin / 60); break;
    case S_QUNTIL: snprintf(v, n, "%02d:00", st.quietEndMin / 60); break;
    case S_PAUSE: snprintf(v, n, "%s", st.paused ? "on" : "off"); break;
    case S_WIFI: snprintf(v, n, "%.12s", net::haveCreds() ? net::ssid() : "not set"); break;
    case S_SYNC:
      if (net::state() == net::State::Syncing) snprintf(v, n, "syncing...");
      else if (net::lastSyncMs()) snprintf(v, n, "%lum ago", (unsigned long)((millis() - net::lastSyncMs()) / 60000));
      else snprintf(v, n, "%s", net::haveCreds() ? "not yet" : "-");
      break;
    case S_MOTION: snprintf(v, n, "%s", !imu::ok() ? "no sensor" : motion.cal().valid ? "done" : "not set"); break;
    case S_ROTATE: snprintf(v, n, "%s", st.rotateMode == 1 ? "on" : st.rotateMode == 2 ? "auto" : "off"); break;
    case S_NEW: snprintf(v, n, "..."); break;
    case S_ABOUT: snprintf(v, n, "v0.9"); break;
  }
}

void drawSettings(uint32_t now) {
  memset(display::fb, C_STRIP, sizeof(display::fb));
  statusStrip();
  constexpr int kRows = 6;
  if (settingsIdx < settingsTop) settingsTop = settingsIdx;
  if (settingsIdx >= settingsTop + kRows) settingsTop = settingsIdx - kRows + 1;
  char v[24];
  for (int r = 0; r < kRows && settingsTop + r < kSettingCount; ++r) {
    int i = settingsTop + r, y = 18 + r * 15;
    if (i == settingsIdx) gfx::fillRect(4, y - 3, 148, 13, editing ? C_CELL_HELD : C_CELL);
    display::text(8, y, kSettings[i], i == settingsIdx ? C_TEXT : C_DIM);
    settingValue(i, v, sizeof(v));
    display::text(148, y, v, C_TEXT, 2);
  }
  // scroll bar
  int h = 90 * kRows / kSettingCount, y0 = 15 + 90 * settingsTop / kSettingCount;
  gfx::fillRect(155, 15, 2, 90, C_CELL);
  gfx::fillRect(155, y0, 2, h, C_TEXT);
  drawToast(now);
  if (editing) softKeys("-", "save", "+");
  else softKeys("up", "OK", "down");
}

void drawResetAsk() {
  memset(display::fb, C_STRIP, sizeof(display::fb));
  statusStrip();
  gfx::frameRect(6, 16, 148, 88, C_WARN);
  display::text(80, 22, "Really reset?", C_WARN, 1);
  char l[32];
  snprintf(l, sizeof(l), "%s and all", P->s.name[0] ? P->s.name : "your Pebblit");
  display::text(80, 38, l, C_TEXT, 1);
  display::text(80, 50, "its progress will be", C_TEXT, 1);
  display::text(80, 62, "erased for good.", C_TEXT, 1);
  display::text(80, 78, "a new Dewstone appears", C_DIM, 1);
  display::text(80, 90, "hold OK to erase", C_ACCENT, 1);
  softKeys("no", "hold:yes", "no");
}

void drawWifiSetup() {
  memset(display::fb, C_STRIP, sizeof(display::fb));
  statusStrip();
  display::text(80, 15, "WiFi setup", C_TEXT, 1);
  display::text(80, 27, "Join WiFi on phone:", C_DIM, 1);
  display::text(80, 39, net::apName(), C_ACCENT, 1);
  char s[32];
  snprintf(s, sizeof(s), "pass: %s", net::apPass());
  display::text(80, 51, s, C_ACCENT, 1);
  display::text(80, 65, "Open 192.168.4.1", C_DIM, 1);
  snprintf(s, sizeof(s), "MAC %s", net::macAddr());
  display::text(80, 81, s, C_TEXT, 1);
  softKeys("", "cancel", "");
}

int monthDays(int m, int y) {
  static const int8_t k[12] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
  return m == 2 && ((y % 4 == 0 && y % 100 != 0) || y % 400 == 0) ? 29 : k[(m - 1) % 12];
}

void drawClockSet(uint32_t now) {
  memset(display::fb, C_STRIP, sizeof(display::fb));
  display::text(80, 4, "Set the clock", C_TEXT, 1);
  char s[16];
  struct F { int x, y, w; const char* label; } f[5] = {
      {56, 26, 36, "hour"}, {104, 26, 36, "min"}, {36, 62, 30, "day"}, {80, 62, 30, "month"}, {128, 62, 44, "year"}};
  for (int i = 0; i < 5; ++i) {
    if (i == csField) gfx::fillRect(f[i].x - f[i].w / 2, f[i].y - 4, f[i].w, 16, C_CELL);
    int v = i == 0 ? csHour : i == 1 ? csMin : i == 2 ? csDay : i == 3 ? csMon : csYear;
    snprintf(s, sizeof(s), i == 4 ? "%04d" : "%02d", v % 10000);
    display::text(f[i].x, f[i].y, s, C_TEXT, 1);
    display::text(f[i].x, f[i].y + 14, f[i].label, C_DIM, 1);
  }
  display::text(80, 26, ":", C_TEXT, 1);
  display::text(58, 62, ".", C_TEXT, 1);
  display::text(102, 62, ".", C_TEXT, 1);
  display::text(80, 94, net::state() == net::State::Syncing ? "fetching the time..." : "M long = skip", C_DIM, 1);
  softKeys("-", csField < 4 ? "next" : "done", "+");
  (void)now;
}

void drawName(uint32_t now) {
  drawStage(now);
  gfx::fillRect(10, 18, 140, 70, C_STRIP);
  gfx::frameRect(10, 18, 140, 70, C_BORDER);
  display::text(80, 24, "Name your pebble", C_TEXT, 1);
  char shown[12];
  snprintf(shown, sizeof(shown), "%s", nameBuf);
  display::text(80, 44, shown, C_TEXT, 1);
  static const char kChars[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZ";
  char c[8];
  if (nameChar == 26) snprintf(c, sizeof(c), "[done]");
  else snprintf(c, sizeof(c), "%c", kChars[nameChar]);
  gfx::fillRect(60, 56, 40, 20, C_CELL);
  display::text(80, 62, c, C_ACCENT, 1);
  display::text(80, 80, "M long = delete", C_DIM, 1);
  softKeys("<", "OK", ">");
}

void drawHatch(uint32_t now) {
  gfx::nightPalette(false, P->s.roomTheme);
  gfx::sickTint(false);
  gfx::blitStage(art::riverbank, 0, 0);
  const art::Sprite* stone = hatchPhase >= 3 ? &art::dewstone_eyes : hatchPhase >= 1 ? &art::dewstone_glow : &art::dewstone_dark;
  bool wobbling = activeDeadline(now, hatchWobbleUntil);
  int wob = wobbling ? ((now / 80) % 2 ? 1 : -1) : 0;
  int rise = 0;
  if (hatchPhase == 2) rise = -int((now - hatchPhaseMs) / 400);
  if (rise < -4) rise = -4;
  if (hatchPhase >= 3) rise = -4;
  gfx::blitStage(*stone, 24 + wob, 22 + 4 + rise);  // rises to the (24,22) anchor
  // ripples when nudged
  if (wobbling) {
    int r = int(12 + (hatchWobbleUntil - now) / 40 % 10);
    gfx::fillRect(80 - r * 2, gfx::STAGE_Y + 92, r * 4, 1, E_FOAM);
  }
  gfx::blitStage((frame / 4) % 2 ? art::waterline1 : art::waterline0, (gfx::STAGE_LW - 48) / 2, 38);
  // seam brightness = progress
  uint32_t k = 300;
  if (hatchPhase == 1) k = 300 + uint32_t(700ull * (now - hatchStartMs) / (pet::rules::kDewstoneMin * 60000ull));
  if (hatchPhase >= 2) k = 1000;
  animateSeam(now, uint16_t(k > 1000 ? 1000 : k));
  statusStrip();
  if (hatchPhase == 0) {  // it waits for you: any of the three starts it warming
    gfx::fillRect(0, 13, display::W, 27, C_STRIP);
    display::text(80, 16, "a stone in the shallows", C_TEXT, 1);
    display::text(80, 28, "hold Wait: menu", C_DIM, 1);
  } else if (hatchPhase == 1) {
    uint32_t left = (pet::rules::kDewstoneMin * 60000ul - (now - hatchStartMs)) / 1000;
    char t[32];
    snprintf(t, sizeof(t), "warming up... %lu:%02lu", (unsigned long)(left / 60), (unsigned long)(left % 60));
    display::text(80, 16, t, C_TEXT, 1);
  }
  softKeys("Nudge", "Listen", "Wait");
}

// Three Leaves -------------------------------------------------------------------
struct Leaves {
  int round = 0, wins = 0;
  int pos[3] = {0, 1, 2};  // slot of leaf i
  int hidden = 0;          // leaf hiding the pebble
  int swapsLeft = 0, swapA = 0, swapB = 1, swapT = 0, swapLen = 12;
  int phase = 0;           // 0 show, 1 swapping, 2 pick, 3 reveal, 4 done
  uint32_t phaseMs = 0;
  int picked = -1;
} lv;

int slotX(int slot) { return 30 + slot * 50; }

void leavesStartRound(uint32_t now) {
  lv.phase = 0;
  lv.phaseMs = now;
  lv.hidden = int(P->rand(3));
  lv.swapsLeft = 3 + lv.round * 2;
  lv.swapLen = 14 - lv.round * 3;
  lv.picked = -1;
}

void drawLeaf(int cx, int cy, bool lifted) {
  int y = cy - (lifted ? 14 : 0);
  gfx::fillEllipse(cx, y, 20, 11, E_MOSS_DARK);
  gfx::fillEllipse(cx, y - 1, 18, 9, E_MOSS);
  gfx::fillEllipse(cx - 5, y - 4, 7, 3, E_MOSS_LIGHT);
  gfx::fillRect(cx - 16, y, 32, 1, E_MOSS_DARK);
}

void drawLeaves(uint32_t now) {
  bool night = P->inQuietHours(nowEpoch()) || P->s.sleep == Sleep::Bedtime;
  gfx::envPalette(night, P->s.roomTheme, P->season(), P->weather(), 0);
  gfx::blitStage(art::riverbank, 0, 0);
  int base = 78;
  for (int i = 0; i < 3; ++i) {
    int x = slotX(lv.pos[i]), y = base;
    if (lv.phase == 1 && (i == lv.swapA || i == lv.swapB)) {
      int other = i == lv.swapA ? lv.swapB : lv.swapA;
      int x0 = slotX(lv.pos[i]), x1 = slotX(lv.pos[other]);
      x = x0 + (x1 - x0) * lv.swapT / lv.swapLen;
      int arc = (lv.swapT * (lv.swapLen - lv.swapT)) * 40 / (lv.swapLen * lv.swapLen);
      y = base + (i == lv.swapA ? -arc : arc / 3);
    }
    bool lifted = (lv.phase == 0 && i == lv.hidden && now - lv.phaseMs < 1400) || (lv.phase >= 3 && (i == lv.hidden || i == lv.picked));
    if ((lv.phase == 0 && now - lv.phaseMs < 1400 && i == lv.hidden) || (lv.phase >= 3 && i == lv.hidden)) {
      gfx::fillEllipse(x, base + 2, 5, 4, C_OUTLINE);
      gfx::fillEllipse(x, base + 1, 4, 3, 32 + 5);
      gfx::fillRect(x - 1, base - 1, 2, 1, C_WHITE);  // the glint
    }
    drawLeaf(x, y, lifted);
  }
  char s[32];
  snprintf(s, sizeof(s), "round %d/3   found %d", lv.round + 1, lv.wins);
  statusStrip();
  display::text(80, 18, s, C_TEXT, 1);
  if (lv.phase == 3) display::text(80, 32, lv.picked == lv.hidden ? "found it!" : "not there...", C_ACCENT, 1);
  if (lv.phase == 2) softKeys("this", "this", "this");
  else softKeys("", "", "");
}

void leavesStep(uint32_t now) {
  switch (lv.phase) {
    case 0:
      if (now - lv.phaseMs > 1900) {
        lv.phase = 1;
        lv.swapT = 0;
        lv.swapA = int(P->rand(3));
        lv.swapB = (lv.swapA + 1 + int(P->rand(2))) % 3;
      }
      break;
    case 1:
      if (++lv.swapT >= lv.swapLen) {
        int t = lv.pos[lv.swapA];
        lv.pos[lv.swapA] = lv.pos[lv.swapB];
        lv.pos[lv.swapB] = t;
        if (--lv.swapsLeft <= 0) {
          lv.phase = 2;
        } else {
          lv.swapT = 0;
          lv.swapA = int(P->rand(3));
          lv.swapB = (lv.swapA + 1 + int(P->rand(2))) % 3;
        }
      }
      break;
    case 3:
      if (now - lv.phaseMs > 1500) {
        if (++lv.round >= 3) {
          bool won = lv.wins >= 2;
          P->gameResult(won, pet::Game::Leaves);
          markDirty(true);
          scene = Scene::Home;
          startAnim(won ? Anim::Happy : Anim::None);
          showToast(won ? "what a game!" : "good try!", now);
        } else {
          leavesStartRound(now);
        }
      }
      break;
    default: break;
  }
}

// ---------------------------------------------------------------- scenes: input
void react(Reaction r, Anim okAnim, uint32_t now) {
  switch (r) {
    case Reaction::Ok: startAnim(okAnim); break;
    case Reaction::Revived: {
      startAnim(Anim::Revive);
      int sv = P->takeSouvenir();
      static char msg[40];
      if (sv >= 0) snprintf(msg, sizeof(msg), "brought a %s", pet::souvenirName(sv));
      showToast(sv >= 0 ? msg : "it wakes up!", now, sv >= 0 ? 3500 : 1500);
      break;
    }
    case Reaction::Full: startAnim(Anim::Refuse); showToast("too full", now); break;
    case Reaction::TooManySnacks: startAnim(Anim::Refuse); showToast("no more snacks", now); break;
    case Reaction::TooSleepy: startAnim(Anim::Refuse); showToast("too sleepy...", now); break;
    case Reaction::Asleep: showToast("shh, sleeping", now); break;
    case Reaction::Dormant: showToast("needs gentle care", now); break;
    default: break;
  }
  markDirty(true);
}

void openPlay(uint32_t now) {
  Reaction r = P->canPlay();
  if (r != Reaction::Ok) {
    scene = Scene::Home;
    react(r, Anim::None, now);
    return;
  }
  playIdx = 0;
  scene = Scene::PlayPick;
}

void echoStart(uint32_t now) {
  ec = Echo();
  for (int i = 0; i < 9; ++i) ec.seq[i] = uint8_t(i < 5 ? P->motif(i).colour % 3 : esp_random() % 3);
  ec.stepMs = now + 800;
  scene = Scene::Echo;
}

void echoStep(uint32_t now) {
  if (ec.phase == 0 && int32_t(now - ec.stepMs) >= 0) {  // show the sequence, one glow at a time
    if (ec.lit >= 0) {
      ec.lit = -1;
      ec.stepMs = now + 180;
      if (++ec.shown >= ec.len) {
        ec.phase = 1;
        ec.input = 0;
      }
    } else {
      ec.lit = ec.seq[ec.shown];
      ec.stepMs = now + 520 - ec.len * 30;
    }
  } else if (ec.phase == 1 && ec.lit >= 0 && int32_t(now - ec.stepMs) >= 0) {
    ec.lit = -1;
  } else if (ec.phase == 2 && int32_t(now - ec.stepMs) >= 0) {
    if (ec.ok && ec.len < 9) {
      ++ec.len;
      ec.shown = 0;
      ec.lit = -1;
      ec.phase = 0;
      ec.stepMs = now + 600;
    } else {
      bool won = ec.best >= 5;
      P->gameResult(won, pet::Game::Echo);
      markDirty(true);
      scene = Scene::Home;
      startAnim(won ? Anim::Happy : Anim::None);
      char t[28];
      snprintf(t, sizeof(t), "echoed %d glows%s", ec.best, won ? "!" : "");
      showToast(t, now, 2500);
    }
  }
}

void drawEcho() {
  bool night = P->inQuietHours(nowEpoch()) || P->s.sleep == Sleep::Bedtime;
  gfx::envPalette(night, P->s.roomTheme, P->season(), P->weather(), 0);
  gfx::blitStage(art::riverbank, 0, 0);
  static const uint8_t kGlow[3][3] = {{255, 184, 92}, {150, 222, 255}, {255, 140, 132}};
  for (int i = 0; i < 3; ++i) {  // three stones in the shallows; the lit one glows its colour
    int x = 30 + i * 50, y = 70;
    gfx::fillEllipse(x, y + 2, 17, 10, C_OUTLINE);
    gfx::fillEllipse(x, y, 15, 8, ec.lit == i ? uint8_t(C_SEAM) : uint8_t(32 + 4));
    gfx::fillEllipse(x - 4, y - 3, 5, 2, 32 + 5);
  }
  if (ec.lit >= 0) gfx::setColour(C_SEAM, kGlow[ec.lit][0], kGlow[ec.lit][1], kGlow[ec.lit][2]);
  statusStrip();
  char s[24];
  snprintf(s, sizeof(s), "length %d", ec.len);
  display::text(80, 18, s, C_TEXT, 1);
  if (ec.phase == 1) display::text(80, 32, "your turn", C_ACCENT, 1);
  if (ec.phase == 2) display::text(80, 32, ec.ok ? "lovely!" : "oops...", C_ACCENT, 1);
  if (ec.phase == 1) softKeys("glow", "glow", "glow");
  else softKeys("", "", "");
}

// ---------------------------------------------------------------- exercise
uint32_t liftPeriod() { return 2200 - lf.round * 300; }  // slow swing (user: was too hard)
int liftZoneHalf() { return 20 - lf.round * 3; }  // of 100; centred at 65

void liftStart(uint32_t now) {
  lf = LiftGame();
  lf.t0 = now;
  scene = Scene::Lift;
}

void liftFinish(uint32_t now) {
  bool won = lf.lifted >= 2;
  if (lf.lifted > P->s.liftBest) P->s.liftBest = uint8_t(lf.lifted);
  P->gameResult(won, pet::Game::Lift);
  sweatyUntil = now + 60000;
  markDirty(true);
  scene = Scene::Home;
  startAnim(won ? Anim::Happy : Anim::None);
  char t[28];
  snprintf(t, sizeof(t), lf.lifted == 3 ? "lifted a river stone!" : "lifted %d of 3", lf.lifted);
  showToast(t, now, 2500);
}

void liftStep(uint32_t now) {
  if (lf.phase == 0) {
    uint32_t per = liftPeriod(), ph = (now - lf.t0) % per;
    lf.meter = int(ph < per / 2 ? ph * 200 / per : (per - ph) * 200 / per);  // 0..100..0
  } else if (int32_t(now - lf.until) >= 0) {
    if (++lf.round >= 3) liftFinish(now);
    else {
      lf.phase = 0;
      lf.t0 = now;
    }
  }
}

void liftPress(uint32_t now) {
  if (lf.phase != 0) return;
  lf.ok = abs(lf.meter - 65) <= liftZoneHalf();
  if (lf.ok) ++lf.lifted;
  lf.phase = 1;
  lf.until = now + 1300;
}

void drawLift(uint32_t now) {
  drawStage(now);
  // power meter on the right: green zone, swinging marker
  int x = 146, y0 = 20, h = 80;
  gfx::fillRect(x - 1, y0 - 1, 10, h + 2, C_OUTLINE);
  gfx::fillRect(x, y0, 8, h, C_CELL);
  int zc = y0 + h - 65 * h / 100, zh = liftZoneHalf() * h / 100;
  gfx::fillRect(x, zc - zh, 8, zh * 2, uint8_t(13));
  int my = y0 + h - lf.meter * h / 100;
  gfx::fillRect(x - 3, my - 1, 14, 3, C_WHITE);
  statusStrip();
  char t[28];
  snprintf(t, sizeof(t), "lift %d/3: %s", lf.round + 1, kWeights[lf.round]);
  display::text(70, 16, t, C_TEXT, 1);
  if (lf.phase == 1) display::text(70, 28, lf.ok ? "hup! lifted!" : "oof... too heavy", C_ACCENT, 1);
  softKeys("", lf.phase == 0 ? "LIFT!" : "", "");
}

void danceStart(uint32_t now) {
  dn = DanceGame();
  for (int i = 0; i < DanceGame::kNotes; ++i) {
    do dn.lane[i] = uint8_t(esp_random() % 3);
    while (i >= 2 && dn.lane[i] == dn.lane[i - 1] && dn.lane[i] == dn.lane[i - 2]);  // never 3 alike in a row
  }
  dn.beat = P->s.stage == Stage::Pebbling ? 900 : 780;  // relaxed tempo (user: was too fast)
  dn.start = now + 1500;  // a count-in before the first note
  scene = Scene::Dance;
}

uint32_t noteTime(int i) { return dn.start + uint32_t(i + 2) * dn.beat; }

void danceFinish(uint32_t now) {
  bool won = dn.hits >= DanceGame::kNotes / 2;
  if (dn.hits > P->s.danceBest) P->s.danceBest = uint8_t(dn.hits);
  P->gameResult(won, pet::Game::Dance);
  sweatyUntil = now + 60000;
  markDirty(true);
  scene = Scene::Home;
  startAnim(won ? Anim::Happy : Anim::None);
  char t[28];
  snprintf(t, sizeof(t), "danced %d/%d steps%s", dn.hits, DanceGame::kNotes, won ? "!" : "");
  showToast(t, now, 2500);
}

void danceStep(uint32_t now) {
  for (int i = 0; i < DanceGame::kNotes; ++i)
    if (dn.state[i] == 0 && int32_t(now - noteTime(i)) > 300) {
      dn.state[i] = 2;  // went past the ring
      dn.combo = 0;
    }
  if (int32_t(now - noteTime(DanceGame::kNotes - 1)) > 900) danceFinish(now);
}

void dancePress(int lane, uint32_t now) {
  for (int i = 0; i < DanceGame::kNotes; ++i) {
    if (dn.state[i] != 0) continue;
    int32_t d = int32_t(now - noteTime(i));
    if (d < -300) break;  // nothing near the ring yet (wide, forgiving window)
    if (dn.lane[i] == lane) {
      dn.state[i] = 1;
      ++dn.hits;
      if (++dn.combo > dn.bestCombo) dn.bestCombo = dn.combo;
      dn.flashOk = true;
    } else {
      dn.combo = 0;
      dn.flashOk = false;
    }
    dn.flashUntil = now + 200;
    return;
  }
}

void drawDance(uint32_t now) {
  drawStage(now);
  // the note track: notes glide from the right into the ring on the left
  gfx::fillRect(0, 88, 160, 20, C_STRIP);
  int rx = 18, ry = 98;
  gfx::fillEllipse(rx, ry, 9, 9, int32_t(now - dn.flashUntil) < 0 ? (dn.flashOk ? uint8_t(13) : C_SEAM) : C_BORDER);
  gfx::fillEllipse(rx, ry, 7, 7, C_STRIP);
  static const char* kL[3] = {"L", "M", "R"};
  const uint8_t kCol[3] = {C_ACCENT, C_WHITE, uint8_t(13)};
  for (int i = 0; i < DanceGame::kNotes; ++i) {
    if (dn.state[i] == 1) continue;
    int x = rx + int((int32_t(noteTime(i) - now)) * 30 / int32_t(dn.beat));
    if (x < 4 || x > 156) continue;
    gfx::fillEllipse(x, ry, 6, 6, dn.state[i] == 2 ? C_CELL : kCol[dn.lane[i]]);
    display::text(x, ry - 3, kL[dn.lane[i]], C_OUTLINE, 1);
  }
  statusStrip();
  char t[28];
  if (int32_t(now - dn.start) < 0) snprintf(t, sizeof(t), "get ready...");
  else snprintf(t, sizeof(t), "steps %d  combo %d", dn.hits, dn.combo);
  display::text(80, 16, t, C_TEXT, 1);
  softKeys("L", "M", "R");
}

void dripStart(uint32_t now) {
  dr = DripGame();
  dr.px = 40.0f;
  dr.start = now;
  dr.lastStepMs = now;
  dr.nextSpawn = now + 400;
  scene = Scene::Drip;
}

void dripStep(uint32_t now) {
  uint32_t elapsed = now - dr.start;
  if (elapsed >= DripGame::kDurationMs) {
    bool won = dr.caught >= 10;
    bool best = dr.caught > P->s.dripBest;
    if (best) P->s.dripBest = uint8_t(dr.caught > 255 ? 255 : dr.caught);
    P->gameResult(won, pet::Game::Drip);
    gestures.swallowHeld();
    rightDown = false;
    lastInputMs = now;
    scene = Scene::Home;
    startAnim(won ? Anim::Happy : Anim::None);
    char msg[32];
    if (best && dr.caught > 0) snprintf(msg, sizeof(msg), "caught %d! new best!", dr.caught);
    else if (won) snprintf(msg, sizeof(msg), "caught %d drips!", dr.caught);
    else snprintf(msg, sizeof(msg), "caught %d - nice try!", dr.caught);
    showToast(msg, now, 3000);
    markDirty(true);
    return;
  }
  float dt = dr.lastStepMs ? (now - dr.lastStepMs) / 1000.0f : 0.04f;
  dr.lastStepMs = now;
  if (dt > 0.1f) dt = 0.1f;
  bool stunned = int32_t(dr.stunUntil - now) > 0;
  int dir = 0;
  bool flip = isFlipped();
  if (buttons::held(flip ? buttons::RIGHT : buttons::LEFT)) dir -= 1;
  if (buttons::held(flip ? buttons::LEFT : buttons::RIGHT)) dir += 1;
  if (dir != 0) {
    float speed = stunned ? 25.0f : 50.0f;
    dr.px += dir * speed * dt;
    dr.vx = 0.0f;
  } else if (motion.cal().valid && imu::ok()) {
    const auto& cal = motion.cal();
    float rawTilt = lastAcc[cal.tiltAxis] * cal.tiltSign / 1000.0f;  // ~sin(angle), no dead zone
    if (flip) rawTilt = -rawTilt;
    if (rawTilt > 1.0f) rawTilt = 1.0f;
    if (rawTilt < -1.0f) rawTilt = -1.0f;
    dr.tiltFilt += (rawTilt - dr.tiltFilt) * 0.5f;  // smooth raw IMU jitter without lag
    float scale = stunned ? 0.5f : 1.0f;
    constexpr float kAccel = 1050.0f;   // logical px/s^2 at 1 g
    constexpr float kDrag = 6.5f;       // 1/s: responsive braking + smooth glide
    constexpr float kMaxSpeed = 85.0f;  // logical px/s cap so steep tilts stay controllable
    dr.vx += dr.tiltFilt * kAccel * scale * dt;
    dr.vx *= expf(-kDrag * dt);
    float maxV = kMaxSpeed * scale;
    if (dr.vx > maxV) dr.vx = maxV;
    if (dr.vx < -maxV) dr.vx = -maxV;
    dr.px += dr.vx * dt;
  } else {
    dr.vx *= expf(-6.5f * dt);
    dr.px += dr.vx * dt;
  }
  if (dr.px < 12.0f) {
    dr.px = 12.0f;
    if (dr.vx < 0.0f) dr.vx = -dr.vx * 0.25f;
  } else if (dr.px > 68.0f) {
    dr.px = 68.0f;
    if (dr.vx > 0.0f) dr.vx = -dr.vx * 0.25f;
  }

  if (int32_t(now - dr.nextSpawn) >= 0) {
    for (auto& drop : dr.d) {
      if (!drop.active) {
        drop.active = true;
        drop.x = int16_t(8 + P->rand(65));
        drop.y = 0;
        drop.grit = P->rand(4) == 0;  // 25% grit
        drop.vy = int8_t(1 + (P->rand(3) == 0 ? 1 : 0));
        break;
      }
    }
    uint32_t gap = elapsed > 18000 ? 480 : 650;
    dr.nextSpawn = now + gap;
  }

  int px = int(dr.px + 0.5f);
  for (auto& drop : dr.d) {
    if (!drop.active) continue;
    drop.y += drop.vy;
    if (drop.y >= 26 && drop.y <= 38 && abs(drop.x - px) <= 10) {
      drop.active = false;
      if (drop.grit) {
        ++dr.gritHits;
        dr.stunUntil = now + 450;
      } else {
        ++dr.caught;
        dr.catchUntil = now + 260;
      }
    } else if (drop.y > 44) {
      drop.active = false;
    }
  }
}

void drawDrip(uint32_t now) {
  bool night = P->inQuietHours(nowEpoch()) || P->s.sleep == Sleep::Bedtime;
  gfx::envPalette(night, P->s.roomTheme, P->season(), P->weather(), 0);
  gfx::blitStage(art::riverbank, 0, 0);
  bool stunned = int32_t(dr.stunUntil - now) > 0;
  bool happy = int32_t(dr.catchUntil - now) > 0;
  const art::FormFrames& F = form();
  const art::Sprite* body = stunned ? F.sad : (happy ? F.happy0 : ((frame / 4) % 2 ? F.puff : F.rest));
  int px = int(dr.px + 0.5f);
  int bx = px - 20;
  gfx::blitStage(*body, bx, PET_LY);
  gfx::blitStage((frame / 4) % 2 ? art::waterline1 : art::waterline0, (gfx::STAGE_LW - 48) / 2, 38);
  for (const auto& drop : dr.d) {
    if (!drop.active) continue;
    if (drop.grit) gfx::blitStage(art::burr, drop.x - 3, drop.y);
    else gfx::blitStage(art::raindrop, drop.x - 2, drop.y);
  }
  if (happy) gfx::blitStage(art::sparkle0, px - 2, PET_LY - 3);
  if (stunned) gfx::blitStage(art::sweat_drop, px + 10, PET_LY + 2);
  statusStrip();
  int rem = int((DripGame::kDurationMs > (now - dr.start) ? DripGame::kDurationMs - (now - dr.start) : 0) / 1000);
  char t[28];
  snprintf(t, sizeof(t), "drips %d   %ds", dr.caught, rem);
  display::text(80, 16, t, C_TEXT, 1);
  softKeys("<", "Tilt/L/R", ">");
}

int playItems(int* ids) {  // 0 Three Leaves, 1 Echo Glow, 2 Pebble Lift, 3 River Dance, 4 Drip Catch
  int n = 0;
  ids[n++] = 0;
  if (P->s.stage != Stage::Pebbling) ids[n++] = 1;
  ids[n++] = 2;
  ids[n++] = 3;
  ids[n++] = 4;
  return n;
}

void drawPlayPick(uint32_t now) {
  drawStage(now);
  int ids[5], n = playItems(ids);
  int rowH = 12;
  int h = 18 + n * rowH;
  int y0 = 18;
  gfx::fillRect(24, y0, 112, h, C_STRIP);
  gfx::frameRect(24, y0, 112, h, C_BORDER);
  display::text(80, y0 + 3, "Play", C_TEXT, 1);
  static const char* names[5] = {"Three Leaves", "Echo Glow", "Pebble Lift", "River Dance", "Drip Catch"};
  for (int i = 0; i < n; ++i) {
    if (i == playIdx) gfx::fillRect(30, y0 + 15 + i * rowH, 100, 11, C_CELL);
    display::text(80, y0 + 17 + i * rowH, names[ids[i]], i == playIdx ? C_TEXT : C_DIM, 1);
  }
  statusStrip();
  softKeys("up", "play", "down");
}

void openItem(int idx, uint32_t now) {
  switch (idx) {
    case kItPantry: scene = Scene::Pantry; pantryIdx = 0; break;
    case kItBrush:
      if (P->s.dormant || !P->asleep()) {
        scene = Scene::Brush;
        brushLast = -1;
        brushSweeps = 0;
      } else {
        scene = Scene::Home;
        react(Reaction::Asleep, Anim::None, now);
      }
      break;
    case kItPlay: openPlay(now); break;
    case kItRead: {
      scene = Scene::Home;
      Reaction r = P->readBook();
      react(r, Anim::Read, now);
      if (r == Reaction::Ok) {
        Weather w = P->weather();
        if (w == Weather::Storm) showToast("snug through the storm", now, 3500);
        else if (w == Weather::Rain) showToast("cozy in the rain", now, 3500);
        else {
          static const char* kBooks[4] = {"reading: River Tales", "reading: Moss & Moon", "reading: Pebble Lore",
                                          "reading: Skipping Stones"};
          showToast(kBooks[esp_random() % 4], now, 3500);
        }
      }
      break;
    }
    case kItBed: scene = Scene::Home; react(P->tuckIntoBed(), Anim::Tuck, now); showToast("tucked into the moss bed", now); break;
    case kItMend: scene = Scene::Home; react(P->mend(), Anim::Tea, now); if (P->s.teaGiven) showToast("warm tea... now rest", now); break;
    case kItStatus: scene = Scene::Status; statusPage = 0; break;
    case kItSettings: scene = Scene::Settings; settingsIdx = 0; editing = false; break;
    case kItShop: scene = Scene::Shop; shopIdx = 0; break;
  }
}

void bubbleAct(uint32_t now) {
  if (P->s.dormant) {
    react(P->nuzzle(), Anim::None, now);
    return;
  }
  if (P->asleep()) {
    scene = Scene::WakeAsk;
    return;
  }
  switch (P->topNeed()) {
    case Need::Hungry: react(P->feedCracker(), Anim::Eat, now); break;
    case Need::Mossy: openItem(kItBrush, now); break;
    case Need::Bored: openPlay(now); break;
    case Need::Tired: openItem(kItBed, now); break;
    case Need::Sick: openItem(kItMend, now); break;
    default:  // nothing needed: say hi - a hop and its glow motif
      startAnim(Anim::Hi);
      greetStartMs = now;
      greetEndMs = now;
      for (int i = 0; i < 5; ++i) greetEndMs += P->motif(i).len * 100u;
      break;
  }
}

void finishName() {
  if (!nameLen) snprintf(nameBuf, sizeof(nameBuf), "PIP");
  snprintf(P->s.name, sizeof(P->s.name), "%s", nameBuf);
  markDirty(true);
  scene = Scene::Home;
  startAnim(Anim::Happy);
}

void applyClock(bool skip) {
  uint32_t old = nowEpoch();
  auto& st = P->s.settings;
  if (skip) {
    if (st.clock == pet::ClockState::Known) st.clock = pet::ClockState::Approx;
  } else {
    // the chosen local date and time; the summer-time offset is applied for that date
    int64_t local = int64_t(pet::daysFromCivil(csYear, unsigned(csMon), unsigned(csDay))) * 86400 + csHour * 3600 + csMin * 60;
    uint32_t e = uint32_t(local - st.tzOffsetSec);
    P->updateTz(e);
    e = uint32_t(local - st.tzOffsetSec);
    setEpoch(e);
    P->onClockStepped(old, e);  // the correction itself is never simulated
    st.clock = pet::ClockState::Known;
  }
  markDirty(true);
  scene = P->s.stage == Stage::Dewstone ? Scene::Hatch : Scene::Home;
}

void handle(const Ev& e, uint32_t now) {
  P->input();
  switch (scene) {
    case Scene::Home:
      if (P->s.dormant) {  // three gentle actions revive
        if (e.k != Kind::Short) break;
        if (e.b == Btn::L) react(P->nuzzle(), Anim::None, now);
        if (e.b == Btn::M) react(P->mend(), Anim::None, now);
        if (e.b == Btn::R) react(P->brushSweep(), Anim::None, now);
        if (P->s.dormant && P->s.reviveActions) {
          char t[24];
          snprintf(t, sizeof(t), "stirring... %d/3", P->s.reviveActions);
          showToast(t, now);
        }
        break;
      }
      // LEFT (user 2026-12-13): click = Look toggle (a quick peep; hides by itself after 4 s), hold = nuzzle
      if (e.b == Btn::L && e.k == Kind::Short) {
        uint32_t peekEnd = now + 4000;
        peekUntilMs = peeking(now) ? 0 : (peekEnd ? peekEnd : 1u);
      }
      if (e.b == Btn::L && e.k == Kind::HoldStart) {
        peekUntilMs = 0;
        if (P->asleep()) scene = Scene::WakeAsk;
        else {
          nuzzling = true;
          Reaction r = P->nuzzle();
          react(r, Anim::None, now);
          if (r == Reaction::Ok && P->weather() == Weather::Storm && !P->s.dormant) showToast("safe with you", now);
        }
      }
      if (e.b == Btn::L && e.k == Kind::HoldEnd) nuzzling = false;
      if (e.b == Btn::M && e.k == Kind::Short) bubbleAct(now);
      if (e.b == Btn::R && (e.k == Kind::Repeat || e.k == Kind::Long)) {  // hold Menu (~0.4 s) = put down now: black at once
        gestures.swallowHeld();  // no further repeats (they would wake the screen again)
        screenOn = false;
        nuzzling = false;
        rightDown = false;
        peekUntilMs = 0;
        display::sleep(true);
        P->setScreenOn(false);
        forceSave();
      }
      if (e.b == Btn::R && e.k == Kind::Short) {  // asleep: the quiet menu (Status, Settings), no waking
        bool quiet = P->asleep();
        if (quiet) {
          carouselIdx = 0;
          showToast("shh - quiet menu", now);
        }
        scene = Scene::Carousel;
        buildMenu();
      }
      break;
    case Scene::SendOff:
      if (e.k != Kind::Short) break;
      if (e.b == Btn::M) {
        scene = Scene::Home;
        startAnim(Anim::Farewell);
      } else {
        P->sendOffLater();
        markDirty(true);
        scene = Scene::Home;
        showToast("not yet - stay a while", now);
      }
      break;
    case Scene::PlayPick:
      if (e.k != Kind::Short && e.k != Kind::Long) break;
      if (e.b == Btn::M && e.k == Kind::Long) { scene = Scene::Home; break; }
      {
        int ids[5], n = playItems(ids);
        if (e.b == Btn::L) playIdx = (playIdx + n - 1) % n;
        else if (e.b == Btn::R) playIdx = (playIdx + 1) % n;
        else if (ids[playIdx] == 0) {
          lv = Leaves();
          leavesStartRound(now);
          scene = Scene::Leaves;
        } else if (ids[playIdx] == 1) echoStart(now);
        else if (ids[playIdx] == 2) liftStart(now);
        else if (ids[playIdx] == 3) danceStart(now);
        else dripStart(now);
      }
      break;
    case Scene::Drip:
      if (e.b == Btn::M && e.k == Kind::Long) scene = Scene::Home;
      break;
    case Scene::Lift:   // presses are taken on button-down in pollGestures
    case Scene::Dance:
      break;
    case Scene::Echo:
      if (ec.phase == 1 && e.k == Kind::Short) {
        int pick = int(e.b);
        ec.lit = pick;
        ec.stepMs = now + 250;
        if (pick != ec.seq[ec.input]) {
          ec.ok = false;
          ec.phase = 2;
          ec.stepMs = now + 1200;
        } else if (++ec.input >= ec.len) {
          ec.best = ec.len;
          ec.phase = 2;
          ec.stepMs = now + 900;
        }
      }
      break;
    case Scene::MotionSetup:
      if (e.b == Btn::M && e.k == Kind::Long) {
        scene = Scene::Settings;
        break;
      }
      if (e.b == Btn::M && e.k == Kind::Short && !msCaptureAt && msStep < 4) {
        msCaptureAt = now + 1500;  // let it settle, then average 1 s
        msSum[0] = msSum[1] = msSum[2] = 0;
        msN = 0;
      }
      break;
    case Scene::WakeAsk:
      if (e.k != Kind::Short) break;
      if (e.b == Btn::M) {
        react(P->wake(), Anim::Wake, now);
        showToast("*yawn*", now);
      }
      scene = Scene::Home;
      break;
    case Scene::Carousel:
      buildMenu();
      if ((e.b == Btn::L) && (e.k == Kind::Short || e.k == Kind::Repeat)) carouselIdx = (carouselIdx + kItemCount - 1) % kItemCount;
      if ((e.b == Btn::R) && (e.k == Kind::Short || e.k == Kind::Repeat)) carouselIdx = (carouselIdx + 1) % kItemCount;
      if (e.b == Btn::M && e.k == Kind::Short) openItem(menuIds[carouselIdx], now);
      if (e.b == Btn::M && e.k == Kind::Long) scene = Scene::Home;
      break;
    case Scene::Pantry: {
      int count = P->s.riverBerry > 0 ? 3 : 2;
      if (e.b == Btn::L && e.k == Kind::Short) pantryIdx = (pantryIdx + count - 1) % count;
      if (e.b == Btn::R && e.k == Kind::Short) pantryIdx = (pantryIdx + 1) % count;
      if (e.b == Btn::M && e.k == Kind::Short) {
        scene = Scene::Home;
        if (pantryIdx == 2 && P->s.riverBerry > 0) {
          Reaction r = P->feedBerry();
          react(r, Anim::Snack, now);
          if (r == Reaction::Ok) showToast("yummy river berry!", now);
        } else {
          bool fav = (pantryIdx == 0) == (P->favouriteFood() == pet::Food::Cracker);
          Reaction r = pantryIdx == 0 ? P->feedCracker() : P->feedRaindrop();
          react(r, pantryIdx == 0 ? Anim::Eat : Anim::Snack, now);
          if (r == Reaction::Ok) {
            Weather w = P->weather();
            if (pantryIdx == 1 && w == Weather::Storm) showToast("caught a storm drop!", now);
            else if (pantryIdx == 1 && w == Weather::Rain) showToast("fresh from the sky!", now);
            else if (fav) showToast("its favourite!", now);
          }
        }
      }
      if (e.b == Btn::M && e.k == Kind::Long) scene = Scene::Carousel;
      break;
    }
    case Scene::Shop:
      if (e.b == Btn::M && e.k == Kind::Long) { scene = Scene::Home; break; }
      if (e.k != Kind::Short && e.k != Kind::Repeat) break;
      if (e.b == Btn::L) shopIdx = (shopIdx + 6) % 7;
      else if (e.b == Btn::R) shopIdx = (shopIdx + 1) % 7;
      else if (e.b == Btn::M) {
        if (shopIdx == 6) {
          scene = Scene::Home;
        } else if (shopIdx == 0) {
          if (P->buyBerry()) { showToast("bought River Berry!", now); markDirty(true); }
          else showToast(P->s.riverBerry >= pet::rules::kBerryMax ? "pantry full (max 9)" : "not enough dew", now);
        } else if (shopIdx >= 1 && shopIdx <= 4) {
          uint8_t th = uint8_t(shopIdx - 1);
          bool had = (P->s.ownedThemes & (1u << th)) != 0;
          if (P->buyOrSelectTheme(th)) {
            showToast(had ? "theme applied!" : "new theme unlocked!", now);
            markDirty(true);
          } else showToast("not enough dew", now);
        } else {
          int sv = P->buyMysteryPebble();
          if (sv >= 0) {
            P->takeSouvenir();
            char msg[36];
            snprintf(msg, sizeof(msg), "found: %s!", pet::souvenirName(sv));
            showToast(msg, now, 3000);
            markDirty(true);
          } else {
            showToast(P->souvenirCount() >= pet::rules::kSouvenirCount ? "all 8 collected!" : "not enough dew", now);
          }
        }
      }
      break;
    case Scene::Brush:
      if ((e.b == Btn::L || e.b == Btn::R) && e.k == Kind::Short) {
        int side = int(e.b);
        if (side != brushLast) {  // alternate L and R to sweep
          brushLast = side;
          Reaction r = P->brushSweep();
          ++brushSweeps;
          startAnim(Anim::Brush);
          if (snowDust > 0) triggerSnowPuff(now);
          if (r == Reaction::Revived) {
            scene = Scene::Home;
            react(r, Anim::Revive, now);
          }
          markDirty();
        }
      }
      if (e.b == Btn::M) {
        scene = Scene::Home;
        if (brushSweeps && P->s.clean >= 90) startAnim(Anim::Happy);
      }
      break;
    case Scene::Status:
      if (e.b == Btn::L && e.k == Kind::Short) statusPage = (statusPage + 3) % 4;
      if (e.b == Btn::R && e.k == Kind::Short) statusPage = (statusPage + 1) % 4;
      if (e.b == Btn::M) scene = Scene::Home;
      break;
    case Scene::Settings: {
      auto& st = P->s.settings;
      if (e.k == Kind::Long && e.b == Btn::M) {
        editing = false;
        scene = P->s.stage == Stage::Dewstone ? Scene::Hatch : Scene::Home;
        break;
      }
      if (e.k != Kind::Short && e.k != Kind::Repeat) break;
      if (editing) {  // L/R change the value, M saves
        if (e.b == Btn::M) {
          editing = false;
          P->updateTz(nowEpoch());
          markDirty(true);
        } else {
          int d = e.b == Btn::R ? 1 : -1;
          if (settingsIdx == S_ZONE) st.zoneHours = int8_t(st.zoneHours + d > 14 ? -12 : st.zoneHours + d < -12 ? 14 : st.zoneHours + d);
          else {
            uint16_t& v = settingsIdx == S_QFROM ? st.quietStartMin : st.quietEndMin;
            v = uint16_t((v / 60 + (d > 0 ? 1 : 23)) % 24 * 60);
          }
        }
        break;
      }
      if (e.b == Btn::L) {
        settingsIdx = (settingsIdx + kSettingCount - 1) % kSettingCount;
      } else if (e.b == Btn::R) {
        settingsIdx = (settingsIdx + 1) % kSettingCount;
      } else if (e.b == Btn::M && e.k == Kind::Short) {
        if (editable(settingsIdx)) editing = true;
        if (settingsIdx == S_CLOCK) showClockSet();
        if (settingsIdx == S_SUMMER) {
          st.euSummer = !st.euSummer;
          P->updateTz(nowEpoch());
          markDirty(true);
        }
        if (settingsIdx == S_PAUSE) {
          st.paused = !st.paused;
          markDirty(true);
          showToast(st.paused ? "napping in the moss bed" : "welcome back", now);
        }
        if (settingsIdx == S_WIFI) {
          net::startSetupAp();
          scene = Scene::WifiSetup;
        }
        if (settingsIdx == S_SYNC) {
          if (!net::haveCreds()) showToast("do WiFi setup first", now);
          else {
            syncRequested = true;
            net::startSync();
          }
        }
        if (settingsIdx == S_MOTION && imu::ok()) {
          scene = Scene::MotionSetup;
          msStep = 0;
          msCaptureAt = 0;
        }
        if (settingsIdx == S_ROTATE) {
          st.rotateMode = uint8_t((st.rotateMode + 1) % 3);
          if (st.rotateMode == 2 && (!imu::ok() || !motion.cal().valid))
            showToast("do Motion setup for auto", now, 2500);
          display::setFlipped(isFlipped());
          markDirty(true);
        }
        if (settingsIdx == S_NEW) scene = Scene::ResetAsk;  // destructive: its own confirm screen
        if (settingsIdx == S_ABOUT) {
          char m[32];
          snprintf(m, sizeof(m), "MAC %s", net::macAddr());
          showToast(m, now, 5000);
        }
      }
      break;
    }
    case Scene::ResetAsk:  // only a long hold of M erases; anything else cancels
      if (e.b == Btn::M && e.k == Kind::Long) {
        Serial.println("reset from settings");
        save::erase();
        delay(100);
        ESP.restart();
      } else if (e.k == Kind::Short) {
        scene = Scene::Settings;
        showToast("nothing was erased", now);
      }
      break;
    case Scene::WifiSetup:
      if (e.b == Btn::M) {
        net::stopSetupAp();
        scene = Scene::Settings;
      }
      break;
    case Scene::ClockSet: {
      if (e.b == Btn::M && e.k == Kind::Long) {
        applyClock(true);
        break;
      }
      int step = 0;
      if (e.b == Btn::L && (e.k == Kind::Short || e.k == Kind::Repeat)) step = -1;
      if (e.b == Btn::R && (e.k == Kind::Short || e.k == Kind::Repeat)) step = +1;
      if (step) {
        if (csField == 0) csHour = (csHour + step + 24) % 24;
        if (csField == 1) csMin = (csMin + step * (e.k == Kind::Repeat ? 5 : 1) + 60) % 60;
        if (csField == 2) csDay = (csDay - 1 + step + monthDays(csMon, csYear)) % monthDays(csMon, csYear) + 1;
        if (csField == 3) csMon = (csMon - 1 + step + 12) % 12 + 1;
        if (csField == 4) csYear = csYear + step < 2024 ? 2024 : csYear + step > 2099 ? 2099 : csYear + step;
        if (csDay > monthDays(csMon, csYear)) csDay = monthDays(csMon, csYear);
      }
      if (e.b == Btn::M && e.k == Kind::Short) {
        if (csField < 4) ++csField;
        else applyClock(false);
      }
      break;
    }
    case Scene::Name: {
      if ((e.b == Btn::L) && (e.k == Kind::Short || e.k == Kind::Repeat)) nameChar = (nameChar + 26) % 27;
      if ((e.b == Btn::R) && (e.k == Kind::Short || e.k == Kind::Repeat)) nameChar = (nameChar + 1) % 27;
      if (e.b == Btn::M && e.k == Kind::Short) {
        if (nameChar == 26 || nameLen == 8) finishName();
        else {
          nameBuf[nameLen++] = char('A' + nameChar);
          nameBuf[nameLen] = 0;
          if (nameLen == 8) nameChar = 26;
        }
      }
      if (e.b == Btn::M && e.k == Kind::Long && nameLen) nameBuf[--nameLen] = 0;
      break;
    }
    case Scene::Hatch:
      if (e.b == Btn::R && e.k == Kind::Long) {  // hold Wait = menu (the menu is on the right later too); Settings only
        settingsIdx = 0;
        editing = false;
        scene = Scene::Settings;
        break;
      }
      if (e.k != Kind::Short) break;
      if (hatchPhase == 0) {  // Nudge, Listen or Wait: it starts to warm up
        hatchPhase = 1;
        hatchStartMs = now;
      }
      if (e.b != Btn::R) {
        uint32_t wobbleEnd = now + 500;
        hatchWobbleUntil = wobbleEnd ? wobbleEnd : 1u;  // Wait just lets it be
      }
      if (e.b == Btn::M) showToast("...a faint hum", now);
      if (e.b == Btn::R) showToast("you wait quietly", now);
      break;
    case Scene::Leaves:
      if (lv.phase == 2 && e.k == Kind::Short) {
        int slot = int(e.b);
        for (int i = 0; i < 3; ++i)
          if (lv.pos[i] == slot) lv.picked = i;
        if (lv.picked == lv.hidden) ++lv.wins;
        lv.phase = 3;
        lv.phaseMs = now;
      }
      break;
  }
}

void greet(uint32_t now) {
  if (P->s.stage == Stage::Dewstone || P->s.dormant) return;
  greetStartMs = now + 300;
  greetEndMs = greetStartMs;
  for (int i = 0; i < 5; ++i) greetEndMs += P->motif(i).len * 100u;
  if (!P->asleep()) {
    if (P->s.bond >= 60) startAnim(Anim::Happy);          // happy hop
    if (P->s.bond > 150) greetEndMs += 600;                // seam flares a little longer
  }
  if (now - lastCheckInMs > 3600000ul || !lastCheckInMs) {
    P->noteCheckIn(nowEpoch());
    lastCheckInMs = now;
    markDirty();
  }
}

void finishSendOff(uint32_t now) {
  char line[48];
  snprintf(line, sizeof(line), "%s %s %lud", P->s.name[0] ? P->s.name : "?", pet::stageName(P->s.adultForm),
           (unsigned long)(P->s.totalLivedMin / 1440));
  save::appendPast(line);
  pet::Settings keep = P->s.settings;
  uint16_t head = P->packMotifHead();
  pet::Trait heir = P->dominant();
  uint16_t keepDew = P->s.dew, keepSouv = P->s.souvenirs;
  uint8_t keepBerry = P->s.riverBerry, keepTheme = P->s.roomTheme, keepOwned = P->s.ownedThemes;
  uint32_t e = nowEpoch();
  P->s = pet::PetState();
  P->s.settings = keep;
  P->s.dew = keepDew;
  P->s.souvenirs = keepSouv;
  P->s.riverBerry = keepBerry;
  P->s.roomTheme = keepTheme;
  P->s.ownedThemes = keepOwned;
  P->seed((uint64_t(esp_random()) << 32) | esp_random(), (uint64_t(esp_random()) << 32) | esp_random());
  P->s.inheritedMotif = head;
  P->s.inheritedTrait = uint8_t(heir);  // the graduate passes on its strongest trait
  P->s.lastSimEpoch = e;
  hatchPhase = 0;
  sendOffAsked = false;
  scene = Scene::Hatch;
  showToast("a new Dewstone...", now, 3000);
  markDirty(true);
}

const char* kMsPrompt[4] = {"hold it flat, screen up", "tilt it to the LEFT", "tilt it to the RIGHT",
                            "turn it screen DOWN"};

void motionSetupStep(uint32_t now) {
  if (!msCaptureAt || int32_t(now - msCaptureAt) < 0) return;
  msSum[0] += lastAcc[0];
  msSum[1] += lastAcc[1];
  msSum[2] += lastAcc[2];
  ++msN;
  if (now - msCaptureAt < 1000) return;
  for (int a = 0; a < 3; ++a) msAvg[msStep][a] = int16_t(msSum[a] / (msN ? msN : 1));
  Serial.printf("motion setup %d: %d %d %d\n", msStep, msAvg[msStep][0], msAvg[msStep][1], msAvg[msStep][2]);
  msCaptureAt = 0;
  if (++msStep < 4) return;
  pet::ImuCal c;
  int best = -1;
  for (int a = 0; a < 3; ++a) {  // up axis: biggest change flat -> face down
    int d = abs(msAvg[0][a] - msAvg[3][a]);
    if (d > best) { best = d; c.upAxis = uint8_t(a); }
  }
  c.upSign = msAvg[0][c.upAxis] > msAvg[3][c.upAxis] ? 1 : -1;
  best = -1;
  for (int a = 0; a < 3; ++a) {  // tilt axis: biggest change left -> right (not the up axis)
    if (a == c.upAxis) continue;
    int d = abs(msAvg[2][a] - msAvg[1][a]);
    if (d > best) { best = d; c.tiltAxis = uint8_t(a); }
  }
  c.tiltSign = msAvg[2][c.tiltAxis] > msAvg[1][c.tiltAxis] ? 1 : -1;
  c.valid = best > 300;
  if (c.valid) {
    motion.setCal(c);
    imu::storeCal(c);
  }
  Serial.printf("motion cal: tilt axis %d sign %d, up axis %d sign %d, %s\n", c.tiltAxis, c.tiltSign, c.upAxis, c.upSign,
                c.valid ? "saved" : "FAILED (tilt more)");
  showToast(c.valid ? "motion learned!" : "tilt a bit more", now, 2500);
  scene = Scene::Settings;
}

void drawMotionSetup(uint32_t now) {
  memset(display::fb, C_STRIP, sizeof(display::fb));
  statusStrip();
  display::text(80, 18, "Motion setup", C_TEXT, 1);
  char s[24];
  snprintf(s, sizeof(s), "step %d of 4", msStep + 1);
  display::text(80, 34, s, C_DIM, 1);
  display::text(80, 52, kMsPrompt[msStep < 4 ? msStep : 3], C_ACCENT, 1);
  display::text(80, 70, msCaptureAt ? "hold still..." : "then press MIDDLE", C_DIM, 1);
  if (msStep == 3) display::text(80, 84, "(MIDDLE is at the bottom)", C_DIM, 1);
  drawToast(now);
  softKeys("", msCaptureAt ? "..." : "ready", "");
}

// Tilt rolling (user: make it more playable): a little physics. The tilt (mg along the calibrated axis)
// accelerates it, water friction slows it, it bumps softly off the banks and drifts home when level.
float rollPos = 0, rollVel = 0;
uint32_t lastRollMs = 0;
void rollStep(uint32_t now) {
  float dt = lastRollMs ? (now - lastRollMs) / 1000.0f : 0;
  lastRollMs = now;
  if (dt > 0.2f) dt = 0.2f;
  const auto& cal = motion.cal();
  bool canRoll = scene == Scene::Home && !P->s.dormant && P->s.sleep == Sleep::Awake && anim == Anim::None &&
                 cal.valid && imu::ok();
  float tilt = 0;
  if (canRoll) {
    tilt = lastAcc[cal.tiltAxis] * cal.tiltSign / 1000.0f;  // about sin(angle)
    if (isFlipped()) tilt = -tilt;
    const float kDead = 0.12f;                              // ~7 deg dead zone: steady in hand / on desk
    if (tilt > -kDead && tilt < kDead) tilt = 0;
    else tilt = tilt > 0 ? tilt - kDead : tilt + kDead;     // smooth start past dead zone
  }
  float acc = tilt * 130.0f;                                // gentle water acceleration (logical px/s^2)
  if (tilt == 0) acc = -rollPos * 5.0f;                     // drift back to its spot when level
  rollVel += acc * dt;
  rollVel *= tilt == 0 ? 0.86f : 0.90f;                     // water friction
  rollPos += rollVel * dt;
  const float kEdge = 14;                                   // stays in open water between the moss banks
  if (rollPos > kEdge) { rollPos = kEdge; rollVel = -rollVel * 0.25f; }   // soft bump off the bank
  if (rollPos < -kEdge) { rollPos = -kEdge; rollVel = -rollVel * 0.25f; }
  if (!canRoll && rollPos > -0.5f && rollPos < 0.5f) rollPos = rollVel = 0;
  rollX = int(rollPos + (rollPos >= 0 ? 0.5f : -0.5f));
  static uint32_t lastMotionDewMs = 0;
  if (canRoll && (rollVel > 6.0f || rollVel < -6.0f)) {
    if (snowDust > 0) triggerSnowPuff(now);
    if (now - lastMotionDewMs > 8000) {
      lastMotionDewMs = now;
      P->motionDew();
      markDirty();
    }
  }
}

void motionStep(uint32_t now) {
  if (!imu::ok() || !screenOn || int32_t(now - nextImuMs) < 0) return;
  nextImuMs = now + 20;  // 50 Hz
  int16_t x, y, z;
  if (!imu::read(x, y, z)) return;
  lastAcc[0] = x;
  lastAcc[1] = y;
  lastAcc[2] = z;
  if (scene == Scene::MotionSetup) {
    motionSetupStep(now);
    return;
  }
  pet::Motion m = motion.update(now, x, y, z);
  if (P->s.settings.rotateMode == 2 && motion.cal().valid) {  // Auto 180 rotation from the 3rd IMU axis
    const auto& c = motion.cal();
    int vertAxis = 3 - c.upAxis - c.tiltAxis;
    int8_t cyc = ((c.upAxis + 1) % 3 == c.tiltAxis) ? 1 : -1;
    int downMg = int(lastAcc[vertAxis]) * cyc * c.upSign * c.tiltSign;
    bool want = autoFlipped;
    if (downMg > 450) want = true;
    else if (downMg < -450) want = false;
    if (want != autoFlipped) {
      if (!autoFlipSince) autoFlipSince = now;
      else if (now - autoFlipSince >= 400) {
        autoFlipped = want;
        autoFlipSince = 0;
        display::setFlipped(autoFlipped);
      }
    } else {
      autoFlipSince = 0;
    }
  }
  if (scene != Scene::Home) return;
  const auto& s = P->s;
  bool awake = !s.dormant && s.sleep == Sleep::Awake && s.stage != Stage::Dewstone;
  if (motion.tiltMoved() && motion.cal().valid && awake) lastInputMs = now;  // active tilting keeps the screen on
  if (m == pet::Motion::Shake && awake) {
    if (P->weather() == Weather::Snow && snowDust > 0) {
      triggerSnowPuff(now);
      startAnim(Anim::Happy);
    } else {
      P->shaken();
      startAnim(Anim::Dizzy);
      showToast("whoa... dizzy", now);
    }
    markDirty();
  }
  if (m == pet::Motion::FaceDown && motion.cal().valid && awake) {  // face-down = bedtime
    P->tuckIntoBed();
    markDirty(true);
    screenOn = false;
    display::sleep(true);
    P->setScreenOn(false);
    forceSave();
  }
}

void netStep(uint32_t now) {
  static uint32_t lastTzMs = 0;
  if (now - lastTzMs > 60000 || !lastTzMs) {  // summer time can switch at any hour
    lastTzMs = now;
    P->updateTz(nowEpoch());
  }
  if (scene == Scene::WifiSetup) {
    net::loopSetupAp();
    if (net::setupGotCreds()) {
      delay(300);  // let the phone receive the "Saved" page
      net::stopSetupAp();
      syncRequested = true;
      net::startSync();
      scene = Scene::Settings;
      showToast("connecting...", now, 3000);
    }
    return;
  }
  net::State st = net::state();
  if (st == net::State::Done) {
    uint32_t old = nowEpoch(), e = net::syncedEpochNow();
    setEpoch(e);
    P->onClockStepped(old, e);  // the correction itself is never simulated
    P->s.settings.clock = pet::ClockState::Known;
    P->updateTz(e);
    markDirty(true);
    net::ack();
    Serial.printf("ntp: %lu (was %lu)\n", (unsigned long)e, (unsigned long)old);
    if (scene == Scene::ClockSet) scene = P->s.stage == Stage::Dewstone ? Scene::Hatch : Scene::Home;
    if (syncRequested || scene == Scene::Hatch) showToast("time synced", now);
    syncRequested = false;
  } else if (st == net::State::Failed) {
    net::ack();
    Serial.println("ntp: failed");
    if (syncRequested) showToast("WiFi sync failed", now, 2500);
    syncRequested = false;
  } else if (st == net::State::Idle && net::haveCreds() && net::lastSyncMs() &&
             now - net::lastSyncMs() > 24ul * 3600ul * 1000ul) {
    net::startSync();  // daily resync keeps the RTC drift small
  }
}

void hatchStep(uint32_t now) {
  if (hatchPhase == 1 && now - hatchStartMs >= pet::rules::kDewstoneMin * 60000ull) {
    hatchPhase = 2;
    hatchPhaseMs = now;
  } else if (hatchPhase == 2 && now - hatchPhaseMs > 2000) {
    hatchPhase = 3;
    hatchPhaseMs = now;
  } else if (hatchPhase == 3 && now - hatchPhaseMs > 1500) {
    P->hatch();
    markDirty(true);
    nameLen = 0;
    nameBuf[0] = 0;
    nameChar = 0;
    scene = Scene::Name;
  }
}

// ---------------------------------------------------------------- save policy
void maybeSave(uint32_t now) {
  bool due = dirty && (urgentSave || now - dirtySinceMs > 10000);
  if (!due && now - lastSaveMs > 300000 && dirty) due = true;
  if (!due) return;
  if (save::store(P->s)) {
    dirty = urgentSave = false;
    lastSaveMs = now;
  }
}

// ---------------------------------------------------------------- console
void printStat() {
  const auto& s = P->s;
  Serial.printf("%s '%s' full %u joy %u clean %u energy %u health %u bond %u | sleep %d sick %d dormant %d armed %d imm %u\n",
                pet::stageName(s.stage), s.name, s.full, s.joy, s.clean, s.energy, s.health, s.bond, int(s.sleep),
                s.sick, s.dormant, s.armed, s.immunityMin);
  Serial.printf("  need %s (+%u) | lived %lu min, stage %lu min | ledger answered %u unanswered %u | epoch %lu clock %d | %s%s %s%s\n",
                pet::needName(P->topNeed()), P->needCount(), (unsigned long)s.totalLivedMin,
                (unsigned long)s.stageLivedMin, s.ledger.answered, s.ledger.unanswered, (unsigned long)nowEpoch(),
                int(s.settings.clock), pet::seasonName(P->season()), P->seasonOverridden() ? "*" : "",
                pet::weatherName(P->weather()), P->weatherOverridden() ? "*" : "");
}

}  // namespace

// ---------------------------------------------------------------- public
pet::Pet& thePet() { return *P; }

void markDirty(bool urgent) {
  if (!dirty) dirtySinceMs = millis();
  dirty = true;
  urgentSave |= urgent;
}

void forceSave() {
  markDirty(true);
  maybeSave(millis());
}

void showClockSet() {
  csBaseEpoch = nowEpoch();
  int m = localMinutes(csBaseEpoch);
  csHour = m / 60;
  csMin = m % 60;
  time_t t = time_t(int64_t(csBaseEpoch) + P->s.settings.tzOffsetSec);
  struct tm tmv;
  gmtime_r(&t, &tmv);
  csDay = tmv.tm_mday;
  csMon = tmv.tm_mon + 1;
  csYear = tmv.tm_year + 1900;
  csField = 0;
  scene = Scene::ClockSet;
}

void begin(pet::Pet& p, bool havePet) {
  P = &p;
  display::setFlipped(isFlipped());
  bool imuOk = imu::begin();
  pet::ImuCal cal;
  if (imuOk && imu::loadCal(cal)) motion.setCal(cal);
  Serial.printf("imu: %s, motion setup %s\n", imuOk ? "ok" : "not found", cal.valid ? "loaded" : "not done");
  net::begin();
  if (net::haveCreds()) net::startSync();  // the clock screen closes by itself when this succeeds
  lastInputMs = millis();
  // Ask for the time only when it is truly unknown (a brand-new board); otherwise carry on.
  bool unknown = P->s.settings.clock == pet::ClockState::None;
  if (!havePet) {
    scene = Scene::Hatch;
    hatchPhase = 0;
  } else {
    scene = Scene::Home;
    greet(millis());
  }
  if (unknown) showClockSet();
}

void consoleLine(const char* line) {
  char cmd[16] = "";
  char arg[16] = "";
  long v = 0;
  int n = sscanf(line, "%15s %15s %ld", cmd, arg, &v);
  auto& s = P->s;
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
    else if (!strcmp(arg, "dormant")) { s.health = 0; P->tick(); }
    else if (!strcmp(arg, "wander")) { s.dormant = val != 0; s.wanderedOff = val != 0; }
    else if (!strcmp(arg, "stage")) { s.stage = Stage(val % 8); if (pet::isAdult(s.stage)) s.adultForm = s.stage; startAnim(Anim::Evolve); }
    else if (!strcmp(arg, "adultdays")) { s.stageLivedMin = uint32_t(val) * 1440; sendOffAsked = false; }
    else if (!strcmp(arg, "dew")) { s.dew = uint16_t(val); }
    else { Serial.println("set full|joy|clean|energy|health|bond|sick|dormant|stage <v>"); return; }
    markDirty(true);
    printStat();
  } else if ((!strcmp(cmd, "warp") || !strcmp(cmd, "ff")) && n >= 2) {
    long mins = atol(arg);
    for (long i = 0; i < mins; ++i) {
      P->tick();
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
    if (k == Kind::Short && scene == Scene::Dance) dancePress(int(b), millis());       // as if pressed down
    else if (k == Kind::Short && scene == Scene::Lift && b == Btn::M) liftPress(millis());
    else push(b, k);
    Serial.println("ok");
  } else if (!strcmp(cmd, "do")) {  // care actions for testing: do nuzzle|brush|tea|cracker|rain|bed
    char what[10] = "";
    sscanf(line, "%*s %9s", what);
    uint32_t now = millis();
    lastInputMs = now;
    scene = Scene::Home;
    if (!strcmp(what, "nuzzle")) react(P->nuzzle(), Anim::Happy, now);
    else if (!strcmp(what, "brush")) react(P->brushSweep(), Anim::Brush, now);
    else if (!strcmp(what, "tea")) react(P->mend(), Anim::Tea, now);
    else if (!strcmp(what, "cracker")) react(P->feedCracker(), Anim::Eat, now);
    else if (!strcmp(what, "rain")) react(P->feedRaindrop(), Anim::Snack, now);
    else if (!strcmp(what, "bed")) react(P->tuckIntoBed(), Anim::Tuck, now);
    else if (!strcmp(what, "read")) react(P->readBook(), Anim::Read, now);
    Serial.println(toast);
  } else if (!strcmp(cmd, "go")) {  // jump to a scene for testing: go home|lift|dance|echo|leaves|status|settings
    char where[12] = "";
    sscanf(line, "%*s %11s", where);
    uint32_t now = millis();
    lastInputMs = now;
    if (!strcmp(where, "lift")) liftStart(now);
    else if (!strcmp(where, "dance")) danceStart(now);
    else if (!strcmp(where, "drip")) dripStart(now);
    else if (!strcmp(where, "echo")) echoStart(now);
    else if (!strcmp(where, "leaves")) { lv = Leaves(); leavesStartRound(now); scene = Scene::Leaves; }
    else if (!strcmp(where, "status")) { statusPage = 0; scene = Scene::Status; }
    else if (!strcmp(where, "settings")) { settingsIdx = 0; scene = Scene::Settings; }
    else if (!strcmp(where, "shop")) { shopIdx = 0; scene = Scene::Shop; }
    else scene = Scene::Home;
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
    P->onClockStepped(old, e);
    s.settings.clock = pet::ClockState::Known;
    if (scene == Scene::ClockSet) scene = s.stage == Stage::Dewstone ? Scene::Hatch : Scene::Home;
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
    syncRequested = true;
    net::startSync();
    Serial.println("ntp: syncing...");
  } else if (!strcmp(cmd, "imu")) {
    const auto& c = motion.cal();
    Serial.printf("acc mg: %d %d %d, lean %d, face-down %d, cal valid %d tilt axis %d sign %d up axis %d sign %d\n",
                  lastAcc[0], lastAcc[1], lastAcc[2], motion.lean(), motion.faceDown(),
                  int(c.valid), int(c.tiltAxis), int(c.tiltSign), int(c.upAxis), int(c.upSign));
  } else if (!strcmp(cmd, "hatch")) {
    P->hatch();
    if (scene == Scene::Hatch) scene = Scene::Home;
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
        P->setWeatherOverride(ov);
        lastShownWeather = P->weather();
        weatherInit = true;
        snowDust = 0;
        nextSnowDustMs = 0;
        lightningStage = 0;
        nextLightningMs = 0;
        uint32_t now = millis();
        lastInputMs = now;
        if (screenOn && scene == Scene::Home) showToast(weatherToast(P->weather()), now);
        Serial.printf("weather: %s (%s)\n", pet::weatherName(P->weather()),
                      P->weatherOverridden() ? "manual" : "auto");
      } else {
        Serial.println("usage: weather clear|mist|rain|storm|snow|auto");
      }
    } else {
      Serial.printf("weather: %s (%s) | season: %s (%s)\n", pet::weatherName(P->weather()),
                    P->weatherOverridden() ? "manual" : "auto", pet::seasonName(P->season()),
                    P->seasonOverridden() ? "manual" : "auto");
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
        P->setSeasonOverride(ov);
        lastInputMs = millis();
        Serial.printf("season: %s (%s) | weather: %s (%s)\n", pet::seasonName(P->season()),
                      P->seasonOverridden() ? "manual" : "auto", pet::weatherName(P->weather()),
                      P->weatherOverridden() ? "manual" : "auto");
      } else {
        Serial.println("usage: season spring|summer|autumn|winter|auto");
      }
    } else {
      Serial.printf("season: %s (%s)\n", pet::seasonName(P->season()),
                    P->seasonOverridden() ? "manual" : "auto");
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
  motionStep(now);
  netStep(now);
  Ev e;
  while (popEvent(e)) {
    lastInputMs = now;
    if (!screenOn) {  // a press while the screen is off only wakes it
      screenOn = true;
      motion.resetTiltAnchor();
      display::sleep(false);
      P->setScreenOn(true);
      greet(now);
      continue;
    }
    handle(e, now);
  }

  bool inGame = scene == Scene::Leaves || scene == Scene::Echo || scene == Scene::Lift || scene == Scene::Dance ||
                scene == Scene::Drip;
  if (inGame) P->input();

  // the sim follows the wall clock (catch-up included); paused or no change -> nothing runs
  bool wasSick = P->s.sick, wasDormant = P->s.dormant;
  Stage wasStage = P->s.stage;
  if (P->advanceTo(nowEpoch())) {
    if (P->s.sick != wasSick || P->s.dormant != wasDormant || P->s.stage != wasStage) markDirty(true);
    else markDirty();
  }
  if (P->s.stage != wasStage && wasStage != Stage::Dewstone) {  // grew up
    char t[28];
    snprintf(t, sizeof(t), "grew into %s!", pet::stageName(P->s.stage));
    startAnim(Anim::Evolve);
    showToast(t, now, 4000);
    if (!screenOn) {  // a big moment: wake the screen for it
      screenOn = true;
      motion.resetTiltAnchor();
      display::sleep(false);
      lastInputMs = now;
    }
  } else if (int sv = P->takeSouvenir(); sv >= 0 && scene == Scene::Home) {
    char t[36];
    snprintf(t, sizeof(t), "found: %s!", pet::souvenirName(sv));
    showToast(t, now, 3500);
  }

  // screen power: off after 30 s without input (never during the hatch or a game)
  bool busy = inGame || (scene == Scene::Hatch && hatchPhase >= 1) || scene == Scene::ClockSet ||
              scene == Scene::MotionSetup || scene == Scene::WifiSetup;
  if (busy) lastInputMs = now;
  if (screenOn && !busy && now - lastInputMs > kScreenOffMs) {
    screenOn = false;
    nuzzling = false;
    scene = scene == Scene::Hatch ? Scene::Hatch : Scene::Home;
    display::sleep(true);
    P->setScreenOn(false);
    forceSave();
  }
  P->setScreenOn(screenOn);
  updateLed();
  led::update(now);
  maybeSave(now);

  bool rolling = rollX != 0 || rollVel > 1 || rollVel < -1;
  uint32_t frameMs = (inGame || rolling) ? kGameFrameMs : kIdleFrameMs;
  if ((int32_t)(now - nextFrameMs) < 0) return;
  nextFrameMs = now + frameMs;
  ++frame;
  if (!screenOn) return;

  if (anim != Anim::None) {
    lastInputMs = now;  // a reaction playing is activity too
    if (++animFrame >= animLen(anim)) {
      if (anim == Anim::Farewell) finishSendOff(now);
      anim = Anim::None;
    }
  }
  if (P->s.groggy && anim == Anim::None && (frame % 64) == 0) P->s.groggy = false;
  if (scene == Scene::Hatch) hatchStep(now);
  weatherStep(now);
  rollStep(now);
  if (scene == Scene::Leaves) leavesStep(now);
  if (scene == Scene::Echo) echoStep(now);
  if (scene == Scene::Lift) liftStep(now);
  if (scene == Scene::Dance) danceStep(now);
  if (scene == Scene::Drip) dripStep(now);

  switch (scene) {
    case Scene::Home: drawHome(now); break;
    case Scene::WakeAsk:
      drawHome(now);
      gfx::fillRect(30, 40, 100, 30, C_STRIP);
      gfx::frameRect(30, 40, 100, 30, C_BORDER);
      display::text(80, 50, "Wake it up?", C_TEXT, 1);
      softKeys("no", "yes", "no");
      break;
    case Scene::SendOff:
      drawHome(now);
      gfx::fillRect(14, 30, 132, 50, C_STRIP);
      gfx::frameRect(14, 30, 132, 50, C_BORDER);
      display::text(80, 38, "a long, good life...", C_TEXT, 1);
      display::text(80, 52, "graduate downriver?", C_DIM, 1);
      display::text(80, 66, "(its Dewstone keeps its heart)", C_DIM, 1);
      softKeys("not yet", "graduate", "not yet");
      break;
    case Scene::MotionSetup: drawMotionSetup(now); break;
    case Scene::WifiSetup: drawWifiSetup(); break;
    case Scene::ResetAsk: drawResetAsk(); break;
    case Scene::PlayPick: drawPlayPick(now); break;
    case Scene::Echo: drawEcho(); break;
    case Scene::Lift: drawLift(now); break;
    case Scene::Dance: drawDance(now); break;
    case Scene::Drip: drawDrip(now); break;
    case Scene::Carousel: drawCarousel(now); break;
    case Scene::Pantry: drawPantry(now); break;
    case Scene::Shop: drawShop(now); break;
    case Scene::Brush: drawBrush(now); break;
    case Scene::Status: drawStatus(); break;
    case Scene::Settings: drawSettings(now); break;
    case Scene::ClockSet: drawClockSet(now); break;
    case Scene::Name: drawName(now); break;
    case Scene::Hatch: drawHatch(now); break;
    case Scene::Leaves: drawLeaves(now); break;
  }
  if (scene != Scene::Hatch && !(scene == Scene::Echo && ec.lit >= 0)) animateSeam(now);
  display::push();
}

}  // namespace app
