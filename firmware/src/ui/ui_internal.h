// Internal UI types, AppContext, and module boundaries shared across src/ui/*.cpp.
#pragma once
#include <cstddef>
#include <cstdint>

#include "app.h"
#include "game_dance.h"
#include "game_drip.h"
#include "game_echo.h"
#include "game_lamb.h"
#include "game_leaves.h"
#include "game_lift.h"
#include "game_skip.h"
#include "gen/art.h"
#include "glow_motif.h"
#include "hal/mood_light.h"
#include "motion.h"
#include "pcg32.h"
#include "save_timer.h"
#include "time_math.h"
#include "ui/gfx.h"

namespace app {

// Framebuffer palette indices
constexpr uint8_t C_BLACK = 0, C_TEXT = 1, C_CELL = 2, C_CELL_HELD = 3, C_WARN = 4, C_WHITE = 5, C_DIM = 6,
                  C_STRIP = 7, C_BORDER = 8, C_ACCENT = 9;
constexpr uint8_t E_MOSS_DARK = 16 + 5, E_MOSS = 16 + 6, E_MOSS_LIGHT = 16 + 7, E_WATER_LIGHT = 16 + 10,
                  E_FOAM = 16 + 11, E_GLOW = 16 + 12;
constexpr uint8_t W_PETAL = 48, W_LEAF = 49;
constexpr uint8_t C_SEAM = 32 + 10;
constexpr uint8_t C_OUTLINE = 32 + 1;

constexpr uint32_t kIdleFrameMs = 125, kPartyFrameMs = 62, kGameFrameMs = 40, kScreenOffMs = 30000;
constexpr int PET_LX = 20, PET_LY = 16;
constexpr int stagePy(int ly) { return gfx::STAGE_Y + ly * 2; }

// The simulation and the LED do not run on every loop (~500 a second): that kept the CPU busy (docs/hw_findings.md).
constexpr uint32_t kSimStepMs = 100, kLedStepMs = 20;
constexpr uint32_t kUiTimerMaxMs = 60000;  // activeDeadline() takes anything further ahead for a stale timer
constexpr uint32_t kSweatyMs = 60000;      // after a workout
static_assert(kSweatyMs <= kUiTimerMaxMs, "the sweat would vanish at once");

// Is this timer (toast, glow, blink...) still running? Also right after weeks with the screen off.
inline bool activeDeadline(uint32_t now, uint32_t& untilMs) {
  if (!untilMs) return false;
  if (pet::deadlineOver(now, untilMs, kUiTimerMaxMs)) {
    untilMs = 0;
    return false;
  }
  return true;
}

enum class Scene : uint8_t {
  Hatch, Name, ClockSet, Home, Carousel, Pantry, Brush, Status, Settings,
  Leaves, WakeAsk, SendOff, MotionSetup, PlayPick, Echo, Lift,
  Dance, ResetAsk, Drip, Shop, Skip, Bed, PhonePortal, Lamb, Party
};

enum ItemId : int {
  kItPantry, kItBrush, kItPlay, kItRead, kItBed, kItMend, kItStatus, kItSettings, kItShop, kItFriends, kItCount
};

enum class Anim : uint8_t {
  None, Eat, Snack, Happy, Refuse, Brush, Revive, Wake, Evolve, Farewell, Dizzy, Tea, Tuck, Hi, Read, Splash
};

constexpr int animLen(Anim a) {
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
    case Anim::Splash: return 16;
    default: return 14;
  }
}

struct SceneTraits {
  uint8_t frameMs;
  bool isGame;
  bool alwaysKeepAwake;
};

constexpr SceneTraits sceneTraits(Scene sc) {
  switch (sc) {
    case Scene::Leaves:
    case Scene::Echo:
    case Scene::Lift:
    case Scene::Dance:
    case Scene::Drip:
    case Scene::Skip:
    case Scene::Lamb:
      return {uint8_t(kGameFrameMs), true, true};
    case Scene::Bed:
      return {uint8_t(kGameFrameMs), false, true};
    case Scene::Party:
      return {uint8_t(kPartyFrameMs), false, true};
    case Scene::ClockSet:
    case Scene::MotionSetup:
    case Scene::PhonePortal:
      return {uint8_t(kIdleFrameMs), false, true};
    default:
      return {uint8_t(kIdleFrameMs), false, false};
  }
}

struct WeatherFxState {
  uint32_t nextLightningMs = 0;
  uint32_t nextSnowDustMs = 0;
  uint8_t lightningStage = 0;
  uint8_t snowDust = 0;
  uint8_t snowPuffFrames = 0;
  pet::Weather lastShown = pet::Weather::Clear;
  bool init = false;
};

struct AppContext {
  pet::Pet* pet = nullptr;
  Scene scene = Scene::Home;
  bool screenOn = true;
  // nextFrameMs paces redraws (faster while it rolls); nextTickMs paces `frame` and animations at the
  // scene's own rate, so rolling smoothly never speeds a reaction up.
  uint32_t lastInputMs = 0, frame = 0, nextFrameMs = 0, nextTickMs = 0;
  uint32_t nextSimMs = 0, nextLedMs = 0;  // pace the simulation and the LED
  pet::SaveTimer saveTimer;

  // Home & reaction animations
  Anim anim = Anim::None;
  int animFrame = 0;
  uint32_t peekUntilMs = 0;
  bool nuzzling = false;
  uint32_t nextBlinkMs = 2000, blinkUntilMs = 0;
  uint32_t toastUntilMs = 0;
  uint32_t nextMomentCheckMs = 0;  // calendar moments: next gift check (0 = now)
  uint32_t greetStartMs = 0, greetEndMs = 0, lastCheckInMs = 0;
  uint32_t sweatyUntil = 0, nuzzleGlowUntil = 0;
  uint32_t sendOffAskedMs = 0;
  char grewUp[28] = {};         // it grew up; told and shown once no party is open
  char toast[40] = {};
  int8_t toastIcon = -1;  // souvenir picture shown left of the toast (-1 none)
  uint32_t greetedVisitSlot = 0;  // the visit already greeted with Hi!
  int8_t visitOverride = -1;      // console `visit`: -1 by the clock, else a pet::Visitor
  bool tapLog = false;            // console `taplog on`: print every pat-pat decision
  uint16_t tapLogSeq = 0;

  hal::MoodPattern ledTest = hal::MoodPattern::Off;  // console `led`: this pattern until `led off`

  // Held-button visual feedback
  bool midDown = false, midLongFired = false, rightDown = false;
  uint32_t midDownMs = 0, rightDownMs = 0;

  // Motion & tilt roll
  pet::MotionGestures motion;
  pet::RockDetector rock;
  uint32_t nextImuMs = 0, lastRollMs = 0, lastMotionDewMs = 0, autoFlipSince = 0;
  float rollPos = 0.0f, rollVel = 0.0f;
  int rollX = 0;
  int16_t lastAcc[3] = {0, 0, 1000};
  bool autoFlipped = false;
  uint8_t bankSplashFrames = 0;
  int8_t bankSplashSide = 0;
  uint32_t bankSplashCoolMs = 0;

  // Weather visuals & Network sync state
  WeatherFxState weather;
  uint32_t lastTzMs = 0;
  bool syncRequested = false;

  // Mini-games & transient RNG
  pet::Pcg32 gameRng;
  int playIdx = 0;
  pet::games::LeavesGame leaves;
  pet::games::EchoGame echo;
  pet::games::LiftGame lift;
  pet::games::DanceGame dance;
  pet::games::DripGame drip;
  pet::games::SkipGame skip;
  pet::games::LambGame lamb;

  // Scene cursors & buffers
  int carouselIdx = 0, pantryIdx = 0, statusPage = 0, settingsIdx = 0, settingsTop = 0, shopIdx = 0,
      shopList = 0;  // Dew Shop: 0 top, 1 themes, 2 beds
  bool editing = false;
  int brushLast = -1, brushSweeps = 0;
  int csField = 0, csHour = 12, csMin = 0, csDay = 1, csMon = 1, csYear = 2026;
  uint32_t csBaseEpoch = 0;
  char nameBuf[9] = {};
  int nameLen = 0, nameChar = 0;
  bool phoneNamed = false;   // the phone has just given the name: the portal closes at nameCloseMs
  uint32_t nameCloseMs = 0;  // (the reply gets out first)
  uint32_t hatchStartMs = 0, hatchWobbleUntil = 0, hatchPhaseMs = 0;
  int hatchPhase = 0;
  int msStep = 0, msN = 0;
  uint32_t msCaptureAt = 0;
  int32_t msSum[3] = {};
  int16_t msAvg[4][3] = {};
};

struct StageOverride {
  const art::Sprite* body = nullptr;
  int8_t dx = 0;
  int8_t dy = 0;
  bool flip = false;
  bool hideBurrs = false;
  void (*drawProp)(const AppContext& ctx, int petDx, uint32_t now) = nullptr;
};

// app.cpp core helpers
AppContext& ctx();
void setScene(AppContext& c, Scene next, bool swallowHeld = false);
void swallowHeldButtons(AppContext& c);
void reseedGames(AppContext& c);  // luck that nobody can know
void useLeftHold();  // the scene used this LEFT hold: its release is not a tap as well
void pushEvent(Btn b, Kind k);
void sleepScreenNow(AppContext& c);
void wakeScreenNow(AppContext& c, uint32_t now, bool doGreet);

// chrome.cpp
uint32_t nowEpoch();
void setEpoch(uint32_t e);
void showToast(AppContext& c, const char* s, uint32_t now, uint32_t ms = 1800);
void showFindToast(AppContext& c, int souvenir, const char* s, uint32_t now, uint32_t ms = 3500);  // + its picture
const art::Sprite& souvenirArt(int i);  // sv_* sprite for souvenir index i
void startAnim(AppContext& c, Anim a);
void formatDate(const AppContext& c, uint32_t epoch, char* out, size_t n, bool withYear = true);
int localMinutes(const AppContext& c, uint32_t epoch);
constexpr uint8_t kGlowRgb[4][3] = {{255, 184, 92}, {150, 222, 255}, {255, 140, 132}, {204, 164, 255}};  // Pet::motif()
void showGlow(uint8_t entry, const pet::MotifGlow& glow);  // sets that palette entry
void animateSeam(const AppContext& c, uint32_t now, uint16_t brightOverride = 0);
void updateLed(const AppContext& c);
void softKeys(const AppContext& c, const char* l, const char* m, const char* r);
void statusStrip(const AppContext& c);
void drawPips(int x, int y, const art::Sprite& glyph, uint8_t value, const char* label = nullptr);
void drawToast(AppContext& c, uint32_t now);

// weather_fx.cpp
const char* weatherToast(pet::Weather w);
void resetWeatherFx(AppContext& c, pet::Weather current);
void triggerSnowPuff(AppContext& c, uint32_t now);
void weatherStep(AppContext& c, uint32_t now);
constexpr int kStatusFormsPage = 6;  // Status page index of the Forms collection (console `go forms`)
// calendar moments (moments_view.cpp)
void momentStep(AppContext& c, uint32_t now);
bool momentNight(const AppContext& c);  // the longest night darkens the sky from 16:00
void drawMomentBack(const AppContext& c, uint32_t now, bool night);
void drawMomentFront(const AppContext& c, uint32_t now);
void drawWeatherBack(uint32_t now, pet::Season season, pet::Weather weather, bool night);
void drawWeatherFront(const AppContext& c, uint32_t now, pet::Weather weather, int bx, int by, bool petPresent);

// stage_view.cpp
const art::FormFrames& formFor(pet::Stage st);
const art::FormFrames& form(const AppContext& c);
const art::Sprite& activeBedSprite(const AppContext& c);
void drawStage(AppContext& c, uint32_t now, const StageOverride* ov = nullptr);
const art::Sprite& needIcon(pet::Need need);  // not for Need::None
void drawBubble(AppContext& c, uint32_t now);
const char* bubbleAction(const AppContext& c);

// motion_net.cpp
bool isFlipped(const AppContext& c);
void rollStep(AppContext& c, uint32_t now);
bool rollHeld(const AppContext& c);  // a reaction holds it still where it rolled to
void motionStep(AppContext& c, uint32_t now);
void motionWake(AppContext& c, uint32_t now);  // the screen turns on: samples start fresh
void netStep(AppContext& c, uint32_t now);

// scenes_care.cpp
void react(AppContext& c, pet::Reaction r, Anim okAnim, uint32_t now);
void noteGrowth(AppContext& c, bool allForms);     // it has grown up: shown as soon as the player can see it
void noteGrowthSince(AppContext& c, pet::Stage wasStage, uint8_t wasForms);  // if it has: compares with before
void showHomeNews(AppContext& c, uint32_t now);    // a growth or a find that waited
void patPat(AppContext& c, uint32_t now);  // double-tap on the case (motion_net.cpp)
pet::Visit currentVisit(const AppContext& c);  // visitors_view.cpp
void drawVisitor(const AppContext& c, uint32_t now);
bool greetVisitor(AppContext& c, uint32_t now);  // Hi! with a visitor here: true if greeted
void openItem(AppContext& c, int idx, uint32_t now);
void bubbleAct(AppContext& c, uint32_t now);
void greet(AppContext& c, uint32_t now);
void finishSendOff(AppContext& c, uint32_t now);
void drawCareScene(AppContext& c, uint32_t now);
void handleCareScene(AppContext& c, const Ev& e, uint32_t now);

// scenes_shop.cpp
void enterShop(AppContext& c);
void drawShop(AppContext& c, uint32_t now);
void handleShop(AppContext& c, const Ev& e, uint32_t now);

// scenes_bed.cpp
void enterBed(AppContext& c);
void finishRockSleep(AppContext& c, uint32_t now);
void stepBed(AppContext& c, uint32_t now);
void drawBed(AppContext& c, uint32_t now);
void handleBed(AppContext& c, const Ev& e, uint32_t now);

// scenes_games.cpp & scenes_games_river.cpp
void openPlay(AppContext& c, uint32_t now);
Scene gameSceneOf(pet::Game game);
void startSoloGame(AppContext& c, pet::Game game, uint32_t now);
void startGame(AppContext& c, pet::Game game, uint32_t startMs, bool slowDance);  // startMs: now, or a bit earlier
void stepGameScene(AppContext& c, uint32_t now);
void drawGameScene(AppContext& c, uint32_t now);
void handleGameScene(AppContext& c, const Ev& e, uint32_t now);
bool gameSuppressesSeam(const AppContext& c);
bool payGame(AppContext& c, const pet::games::GameOutcome& out, uint32_t now);  // true: a new best
int listGames(uint8_t games, pet::Game (&list)[pet::kGameCount]);  // those of the mask, in order
void drawGameList(const pet::Game* list, int n, int marked);
void drawLeaves(AppContext& c, uint32_t now);
void drawEcho(AppContext& c);
void drawDrip(AppContext& c, uint32_t now);
void drawSkip(AppContext& c, uint32_t now);
void drawLamb(AppContext& c, uint32_t now);  // scene_lamb.cpp

// scene_party.cpp: a game that the friends around the leaf play at the same time
bool partyGameRuns();
bool partyGamePress(uint32_t now);  // false: that press was meant for the screen before the game
void partyGameEnded(AppContext& c, const pet::games::GameOutcome& out, uint32_t now);
void drawGameChips();  // party_round_view.cpp: the strip of such a game

// scenes_status.cpp
void enterStatus(AppContext& c);
void drawStatus(AppContext& c, uint32_t now);
void handleStatus(AppContext& c, const Ev& e, uint32_t now);

// scenes_setup.cpp
void enterClockSet(AppContext& c);
void enterSettings(AppContext& c);
void clearNamePicker(AppContext& c);  // no letters picked
void landNamed(AppContext& c);        // the pet has just got its name: Home, with a hop
void hatchStep(AppContext& c, uint32_t now);
void motionSetupStep(AppContext& c, uint32_t now);
void drawSetupScene(AppContext& c, uint32_t now);
void handleSetupScene(AppContext& c, const Ev& e, uint32_t now);

// portal.cpp (phone portal session: heap-allocated only while open)
bool portalStart(bool preferHome, uint32_t now);  // home network if one is known, else direct
bool portalActive();
void portalStop();
void portalLoop(uint32_t now);
bool portalTimedOut(uint32_t now);
uint32_t portalMinutesLeft(uint32_t now);
const char* portalKeyText();          // pairing key for the screen / QR ("" when closed)
uint16_t portalRejected();            // requests with a wrong key since opening
bool portalTakeAlert();               // true once after a request with a wrong key
bool portalTakeWifiChanged();         // a network was added through the page (read + clear)
const pet::PetState* portalStaged();  // backup waiting for the hold-OK confirm, or nullptr
void portalDropStaged();
bool portalApplyStaged(pet::Pet& p, uint32_t wallNow);  // restore + store; rolls back on NVS failure

// scene_portal.cpp
void openPhonePortal(AppContext& c, uint32_t now);
void phonePortalStep(AppContext& c, uint32_t now);
void drawPhonePortal(AppContext& c, uint32_t now);
void handlePhonePortal(AppContext& c, const Ev& e, uint32_t now);

// scene_party.cpp (Friends, Feature 7)
void openFriends(AppContext& c, uint32_t now);  // refused: it says why on Home
void partyStep(uint32_t now);                    // every loop, also after the way home: the goodbye takes a moment
void handleParty(AppContext& c, const Ev& e, uint32_t now);
void drawFriends(AppContext& c, uint32_t now);
bool partyOpen();
bool partyGlows(const AppContext& c, uint32_t now);  // the own motif plays at the leaf and sets the seam

// console_party.cpp (console `party`)
void cmdParty(AppContext& c, const char* line);

// console.cpp
void printStat(const AppContext& c);

// console_world.cpp (console `weather`, `season`, `moment`); n = words on the line, command included
void cmdWeather(AppContext& c, const char* arg, int n);
void cmdSeason(AppContext& c, const char* arg, int n);
void cmdMoment(AppContext& c, const char* arg, int n);

// frame_stats.cpp (console `perf`)
void frameStatsBusy(uint32_t us);
void frameStatsFrame(uint32_t lateMs, uint32_t drawUs, uint32_t pushUs);
void printFrameStats(uint32_t nowMs);  // prints the window since the last call and starts a new one

}  // namespace app
