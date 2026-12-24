#include "ui_internal.h"

#include <cstdio>

#include "hal/buttons.h"
#include "hal/display.h"
#include "hal/imu.h"
#include "result_text.h"

namespace app {

namespace {

using pet::Stage;

constexpr const char* kWeights[] = {"acorn", "pebble", "river stone"};
static_assert(sizeof(kWeights) / sizeof(kWeights[0]) == pet::games::LiftGame::kTiers, "one name per Lift weight");
constexpr Scene kGameScenes[] = {Scene::Leaves, Scene::Echo, Scene::Lift, Scene::Dance,
                                 Scene::Drip,   Scene::Skip, Scene::Lamb};
static_assert(sizeof(kGameScenes) / sizeof(kGameScenes[0]) == pet::kGameCount, "one scene per pet::Game");

void showSoloResult(AppContext& c, const pet::games::GameOutcome& out, bool newBest, uint32_t now) {
  if (out.game == pet::Game::Drip || out.game == pet::Game::Lift) {  // timed rounds: the last press must not reach Home
    swallowHeldButtons(c);
    c.lastInputMs = now;
  }
  c.scene = Scene::Home;
  startAnim(c, out.won ? Anim::Happy : Anim::None);
  char text[pet::games::kResultTextLen];
  pet::games::soloResultText(out, newBest, text, sizeof(text));
  showToast(c, text, now, pet::games::soloResultMs(out.game));
}

void finishGameOutcome(AppContext& c, const pet::games::GameOutcome& out, uint32_t now) {
  if ((out.aborted || out.finished) && partyGameRuns(c)) return partyGameEnded(c, out, now);
  if (out.aborted) return setScene(c, Scene::Home, now, true);
  if (out.finished) showSoloResult(c, out, payGame(c, out, now), now);
}

void drawLiftBarbellProp(const AppContext& c, int petDx, uint32_t now) {
  bool up = c.lift.phase() == 1 && c.lift.lastOk();
  int barY = stagePy(PET_LY + (up ? -5 : 9));
  int cx = (PET_LX + 20 + petDx) * 2, w = 3 + c.lift.tier() * 2;
  gfx::fillRect(cx - 34, barY - 1, 68, 4, C_OUTLINE);
  gfx::fillRect(cx - 33, barY, 66, 2, uint8_t(11));
  for (int sd = -1; sd <= 1; sd += 2) {
    gfx::fillEllipse(cx + sd * 34, barY + 1, w + 1, w + 2, C_OUTLINE);
    gfx::fillEllipse(cx + sd * 34, barY + 1, w, w + 1, uint8_t(32 + 4));
    gfx::fillEllipse(cx + sd * 34 - 1, barY - 1, w / 2, w / 2, uint8_t(32 + 5));
  }
  if (c.lift.phase() == 0) gfx::blitStage(art::sweat_drop, PET_LX + 34 + petDx, PET_LY + 3 + int((now / 150) % 4));
  if (up) {
    gfx::blitStage(art::sparkle_big, PET_LX + 2, PET_LY - 6);
    gfx::blitStage(art::sparkle_big, PET_LX + 32, PET_LY - 4);
  }
}

void drawLift(AppContext& c, uint32_t now) {
  StageOverride ov;
  bool up = c.lift.phase() == 1 && c.lift.lastOk();
  const auto& F = form(c);
  ov.body = up ? F.happy1 : c.lift.phase() == 1 ? F.refuse : F.eat0;  // strain, then triumph or wobble
  ov.dx = (c.lift.phase() == 0 && ((now / 90) % 2)) ? 1 : 0;          // trembling with effort
  ov.dy = up ? -2 : 1;
  ov.hideBurrs = true;
  ov.drawProp = drawLiftBarbellProp;
  drawStage(c, now, &ov);
  // power meter on the right: green zone, swinging marker
  int x = 146, y0 = 20, h = 80;
  gfx::fillRect(x - 1, y0 - 1, 10, h + 2, C_OUTLINE);
  gfx::fillRect(x, y0, 8, h, C_CELL);
  int zc = y0 + h - 65 * h / 100, zh = c.lift.zoneHalf() * h / 100;
  gfx::fillRect(x, zc - zh, 8, zh * 2, uint8_t(13));
  int my = y0 + h - c.lift.meter() * h / 100;
  gfx::fillRect(x - 3, my - 1, 14, 3, C_WHITE);
  statusStrip(c);
  char t[28];
  snprintf(t, sizeof(t), "lifts %d %lus", c.lift.lifted(), (unsigned long)c.lift.remainingSec(now));
  display::text(70, 16, t, C_TEXT, 1);
  if (c.lift.phase() == 1) display::text(70, 28, c.lift.lastOk() ? "hup!" : "oof...", C_ACCENT, 1);  // above the pet
  else display::text(70, 28, kWeights[c.lift.tier()], C_TEXT, 1);
  softKeys(c, "", c.lift.phase() == 0 ? "Lift!" : "", c.lift.phase() == 0 ? "Back" : "");
}

void drawDance(AppContext& c, uint32_t now) {
  StageOverride ov;
  ov.hideBurrs = true;
  if (pet::timeReached(now, c.dance.startMs() + 1u)) {
    uint32_t t = now - c.dance.startMs(), k = t / c.dance.beatMs();
    const auto& F = form(c);
    ov.body = (k % 2) ? F.happy0 : F.happy1;
    ov.flip = (k % 4) >= 2;
    ov.dx = (k % 4 == 1) ? 3 : (k % 4 == 3) ? -3 : 0;
    ov.dy = (t % c.dance.beatMs()) < c.dance.beatMs() / 3 ? -3 : 0;
  }
  drawStage(c, now, &ov);
  // the note track: notes glide from the right into the ring on the left
  gfx::fillRect(0, 88, 160, 20, C_STRIP);
  int rx = 18, ry = 98;
  gfx::fillEllipse(rx, ry, 9, 9, c.dance.flashing(now) ? (c.dance.flashOk() ? uint8_t(13) : C_SEAM) : C_BORDER);
  gfx::fillEllipse(rx, ry, 7, 7, C_STRIP);
  static const char* kL[3] = {"L", "M", "R"};
  const uint8_t kCol[3] = {C_ACCENT, C_WHITE, uint8_t(13)};
  for (int i = 0; i < pet::games::DanceGame::kNotes; ++i) {
    uint8_t st = c.dance.noteState(i);
    if (st == 1) continue;
    int x = rx + int((int32_t(c.dance.noteTime(i) - now)) * 30 / int32_t(c.dance.beatMs()));
    if (x < 4 || x > 156) continue;
    uint8_t lane = c.dance.lane(i);
    gfx::fillEllipse(x, ry, 6, 6, st == 2 ? C_CELL : kCol[lane]);
    display::text(x, ry - 3, kL[lane], C_OUTLINE, 1);
  }
  statusStrip(c);
  char t[28];
  if (int32_t(now - c.dance.startMs()) < 0) snprintf(t, sizeof(t), "get ready...");
  else snprintf(t, sizeof(t), "steps %d  combo %d", c.dance.hits(), c.dance.combo());
  display::text(80, 16, t, C_TEXT, 1);
  softKeys(c, "L", "M", "R");
}

void dripStep(AppContext& c, uint32_t now) {
  pet::games::ContinuousInput ci;
  bool flip = isFlipped(c);
  ci.leftHeld = buttons::held(flip ? buttons::RIGHT : buttons::LEFT);
  ci.rightHeld = buttons::held(flip ? buttons::LEFT : buttons::RIGHT);
  if (c.motion.cal().valid && imu::ok()) {
    const auto& cal = c.motion.cal();
    ci.hasTilt = true;
    ci.tiltNorm = c.lastAcc[cal.tiltAxis] * cal.tiltSign / 1000.0f;
    if (flip) ci.tiltNorm = -ci.tiltNorm;
  }
  finishGameOutcome(c, c.drip.step(now, ci, c.gameRng), now);
}

}  // namespace

// The only place that pays for a game: once for each that was finished.
bool payGame(AppContext& c, const pet::games::GameOutcome& out, uint32_t now) {
  const bool newBest = c.pet->gameResult(out.won, out.game, out.score);
  if (out.workout) { uint32_t sw = now + kSweatyMs; c.sweatyUntil = sw ? sw : 1u; }
  markDirty(true);
  return newBest;
}

Scene gameSceneOf(pet::Game game) { return kGameScenes[int(game)]; }

uint8_t playableGames(const AppContext& c) {
  constexpr uint8_t kAll = (1u << pet::kGameCount) - 1;
  return c.pet->s.stage == Stage::Pebbling ? uint8_t(kAll & ~(1u << int(pet::Game::Echo))) : kAll;
}

int listGames(uint8_t games, pet::Game (&list)[pet::kGameCount]) {
  int n = 0;
  for (uint8_t i = 0; i < pet::kGameCount; ++i)
    if ((games >> i) & 1u) list[n++] = pet::Game(i);
  return n;
}

void drawGameList(const pet::Game* list, int n, int marked) {
  int rowH = 11, h = 17 + n * rowH, y0 = 14;  // 7 games fit above the soft keys
  gfx::fillRect(24, y0, 112, h, C_STRIP);
  gfx::frameRect(24, y0, 112, h, C_BORDER);
  display::text(80, y0 + 3, "Play", C_TEXT, 1);
  for (int i = 0; i < n; ++i) {
    if (i == marked) gfx::fillRect(30, y0 + 14 + i * rowH, 100, 10, C_CELL);
    display::text(80, y0 + 15 + i * rowH, pet::gameName(list[i]), i == marked ? C_TEXT : C_DIM, 1);
  }
}

namespace {

void drawPlayPick(AppContext& c, uint32_t now) {
  drawStage(c, now);
  pet::Game list[pet::kGameCount];
  const int n = listGames(playableGames(c), list);
  drawGameList(list, n, c.playIdx);
  statusStrip(c);
  softKeys(c, "Up", "Play", "Down");
}

bool toGamePress(Kind k, pet::games::PressKind& out) {
  if (k == Kind::Down) { out = pet::games::PressKind::Down; return true; }
  if (k == Kind::Short) { out = pet::games::PressKind::Short; return true; }
  if (k == Kind::Long) { out = pet::games::PressKind::Long; return true; }
  return false;
}

}  // namespace

void openPlay(AppContext& c, uint32_t now) {
  pet::Reaction r = c.pet->canPlay();
  if (r != pet::Reaction::Ok) {
    c.scene = Scene::Home;
    react(c, r, Anim::None, now);
    return;
  }
  c.playIdx = 0;
  c.scene = Scene::PlayPick;
}

void startGame(AppContext& c, pet::Game game, uint32_t startMs, bool slowDance) {
  switch (game) {
    case pet::Game::Leaves: c.leaves.start(startMs, c.gameRng); break;
    case pet::Game::Echo: c.echo.start(startMs, c.gameRng); break;
    case pet::Game::Lift: c.lift.start(startMs); break;
    case pet::Game::Dance: c.dance.start(startMs, slowDance, c.gameRng); break;
    case pet::Game::Drip: c.drip.start(startMs); break;
    case pet::Game::Skip: c.skip.start(startMs, c.gameRng); break;
    case pet::Game::Lamb: c.lamb.start(startMs, c.gameRng); break;
  }
  c.scene = gameSceneOf(game);
}

void startSoloGame(AppContext& c, pet::Game game, uint32_t now) {
  startGame(c, game, now, c.pet->s.stage == Stage::Pebbling);
}

void stepGameScene(AppContext& c, uint32_t now) {
  switch (c.scene) {
    case Scene::Leaves: finishGameOutcome(c, c.leaves.step(now, c.gameRng), now); break;
    case Scene::Echo: finishGameOutcome(c, c.echo.step(now), now); break;
    case Scene::Lift: finishGameOutcome(c, c.lift.step(now), now); break;
    case Scene::Dance: finishGameOutcome(c, c.dance.step(now), now); break;
    case Scene::Drip: dripStep(c, now); break;
    case Scene::Skip: finishGameOutcome(c, c.skip.step(now, c.gameRng), now); break;
    case Scene::Lamb: finishGameOutcome(c, c.lamb.step(now, c.gameRng), now); break;
    default: break;
  }
}

void drawGameScene(AppContext& c, uint32_t now) {
  switch (c.scene) {
    case Scene::PlayPick: drawPlayPick(c, now); break;
    case Scene::Leaves: drawLeaves(c, now); break;
    case Scene::Echo: drawEcho(c); break;
    case Scene::Lift: drawLift(c, now); break;
    case Scene::Dance: drawDance(c, now); break;
    case Scene::Drip: drawDrip(c, now); break;
    case Scene::Skip: drawSkip(c, now); break;
    case Scene::Lamb: drawLamb(c, now); break;
    default: break;
  }
}

void handleGameScene(AppContext& c, const Ev& e, uint32_t now) {
  if (c.scene == Scene::PlayPick) {
    if (e.k != Kind::Short && e.k != Kind::Long) return;
    if (e.b == Btn::M && e.k == Kind::Long) { c.scene = Scene::Home; return; }
    pet::Game list[pet::kGameCount];
    const int n = listGames(playableGames(c), list);
    if (e.b == Btn::L) c.playIdx = (c.playIdx + n - 1) % n;
    else if (e.b == Btn::R) c.playIdx = (c.playIdx + 1) % n;
    else startSoloGame(c, list[c.playIdx], now);
    return;
  }
  pet::games::PressKind pk;
  if (!toGamePress(e.k, pk)) return;
  if (partyGameRuns(c) && !partyGamePress(now)) return;
  pet::Button btn = pet::Button(uint8_t(e.b));
  switch (c.scene) {
    case Scene::Leaves: c.leaves.onButton(btn, pk, now); break;
    case Scene::Echo: c.echo.onButton(btn, pk, now); break;
    case Scene::Lift: c.lift.onButton(btn, pk, now); break;
    case Scene::Dance: c.dance.onButton(btn, pk, now); break;
    case Scene::Drip: c.drip.onButton(btn, pk, now); break;
    case Scene::Skip: finishGameOutcome(c, c.skip.onButton(btn, pk, now), now); break;
    case Scene::Lamb: finishGameOutcome(c, c.lamb.onButton(btn, pk, now), now); break;
    default: break;
  }
}

bool gameSuppressesSeam(const AppContext& c) {
  return c.scene == Scene::Echo && c.echo.litStone() >= 0;
}

}  // namespace app
