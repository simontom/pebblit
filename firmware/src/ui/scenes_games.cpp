#include "ui_internal.h"

#include <array>
#include <cstdio>

#include "hal/buttons.h"
#include "hal/display.h"
#include "hal/imu.h"

namespace app {

namespace {

using pet::Sleep;
using pet::Stage;

enum PlayId : int { kPlayLeaves, kPlayEcho, kPlayLift, kPlayDance, kPlayDrip, kPlayCount };
constexpr const char* kWeights[3] = {"acorn", "pebble", "river stone"};
constexpr Scene kPlayScenes[] = {Scene::Leaves, Scene::Echo, Scene::Lift, Scene::Dance, Scene::Drip};
static_assert(sizeof(kPlayScenes) / sizeof(kPlayScenes[0]) == kPlayCount, "kPlayScenes size mismatch");

void finishGameOutcome(AppContext& c, const pet::games::GameOutcome& out, uint32_t now) {
  if (out.aborted) {
    setScene(c, Scene::Home, now, true);
    return;
  }
  if (!out.finished) return;
  bool newBest = c.pet->gameResult(out.won, out.game, out.score);
  if (out.workout) { uint32_t sw = now + 60000u; c.sweatyUntil = sw ? sw : 1u; }
  if (out.game == pet::Game::Drip) {
    swallowHeldButtons(c);
    c.lastInputMs = now;
  }
  markDirty(true);
  c.scene = Scene::Home;
  startAnim(c, out.won ? Anim::Happy : Anim::None);
  char msg[32];
  switch (out.game) {
    case pet::Game::Leaves:
      showToast(c, out.won ? "what a game!" : "good try!", now);
      break;
    case pet::Game::Echo:
      snprintf(msg, sizeof(msg), "echoed %u glows%s", unsigned(out.score), out.won ? "!" : "");
      showToast(c, msg, now, 2500);
      break;
    case pet::Game::Lift:
      if (out.score == 3u) snprintf(msg, sizeof(msg), "lifted a river stone!");
      else snprintf(msg, sizeof(msg), "lifted %u of 3", unsigned(out.score));
      showToast(c, msg, now, 2500);
      break;
    case pet::Game::Dance:
      snprintf(msg, sizeof(msg), "danced %u/%d steps%s", unsigned(out.score), pet::games::DanceGame::kNotes,
               out.won ? "!" : "");
      showToast(c, msg, now, 2500);
      break;
    case pet::Game::Drip:
      if (newBest && out.score > 0u) snprintf(msg, sizeof(msg), "caught %u! new best!", unsigned(out.score));
      else if (out.won) snprintf(msg, sizeof(msg), "caught %u drips!", unsigned(out.score));
      else snprintf(msg, sizeof(msg), "caught %u - nice try!", unsigned(out.score));
      showToast(c, msg, now, 3000);
      break;
  }
}

void drawRiverbankBg(const AppContext& c) {
  bool night = c.pet->inQuietHours(nowEpoch()) || c.pet->s.sleep == Sleep::Bedtime;
  gfx::envPalette(night, c.pet->s.roomTheme, c.pet->season(), c.pet->weather(), 0);
  gfx::blitStage(art::riverbank, 0, 0);
}

int slotX(int slot) { return 30 + slot * 50; }

void drawLeaf(int cx, int cy, bool lifted) {
  int y = cy - (lifted ? 14 : 0);
  gfx::fillEllipse(cx, y, 20, 11, E_MOSS_DARK);
  gfx::fillEllipse(cx, y - 1, 18, 9, E_MOSS);
  gfx::fillEllipse(cx - 5, y - 4, 7, 3, E_MOSS_LIGHT);
  gfx::fillRect(cx - 16, y, 32, 1, E_MOSS_DARK);
}

void drawLeaves(AppContext& c, uint32_t now) {
  drawRiverbankBg(c);
  int base = 78;
  int t = c.leaves.swapProgressPermille(now);
  int ph = c.leaves.phase();
  int hid = c.leaves.hiddenLeaf();
  int pk = c.leaves.pickedLeaf();
  for (int i = 0; i < 3; ++i) {
    int x = slotX(c.leaves.slotOfLeaf(i)), y = base;
    if (ph == 1 && (i == c.leaves.swapA() || i == c.leaves.swapB())) {
      int other = i == c.leaves.swapA() ? c.leaves.swapB() : c.leaves.swapA();
      int x0 = slotX(c.leaves.slotOfLeaf(i)), x1 = slotX(c.leaves.slotOfLeaf(other));
      x = x0 + (x1 - x0) * t / 1000;
      int arc = (t * (1000 - t)) * 40 / 1000000;
      y = base + (i == c.leaves.swapA() ? -arc : arc / 3);
    }
    bool showReveal = (ph == 0 && (now - c.leaves.phaseStartMs()) < 1400u);
    bool lifted = (showReveal && i == hid) || (ph >= 3 && (i == hid || i == pk));
    if ((showReveal && i == hid) || (ph >= 3 && i == hid)) {
      gfx::fillEllipse(x, base + 2, 5, 4, C_OUTLINE);
      gfx::fillEllipse(x, base + 1, 4, 3, 32 + 5);
      gfx::fillRect(x - 1, base - 1, 2, 1, C_WHITE);  // the glint
    }
    drawLeaf(x, y, lifted);
  }
  char s[32];
  snprintf(s, sizeof(s), "round %d/3   found %d", c.leaves.round() + 1, c.leaves.wins());
  statusStrip(c);
  display::text(80, 18, s, C_TEXT, 1);
  if (ph == 3) display::text(80, 32, pk == hid ? "found it!" : "not there...", C_ACCENT, 1);
  if (ph == 2) softKeys(c, "this", "this", "this");
  else softKeys(c, "", "", "");
}

void drawEcho(AppContext& c) {
  drawRiverbankBg(c);
  static const uint8_t kGlow[3][3] = {{255, 184, 92}, {150, 222, 255}, {255, 140, 132}};
  int lit = c.echo.litStone();
  for (int i = 0; i < 3; ++i) {  // three stones in the shallows; the lit one glows its colour
    int x = 30 + i * 50, y = 70;
    gfx::fillEllipse(x, y + 2, 17, 10, C_OUTLINE);
    gfx::fillEllipse(x, y, 15, 8, lit == i ? uint8_t(C_SEAM) : uint8_t(32 + 4));
    gfx::fillEllipse(x - 4, y - 3, 5, 2, 32 + 5);
  }
  if (lit >= 0) gfx::setColour(C_SEAM, kGlow[lit][0], kGlow[lit][1], kGlow[lit][2]);
  statusStrip(c);
  char s[24];
  snprintf(s, sizeof(s), "length %d", c.echo.length());
  display::text(80, 18, s, C_TEXT, 1);
  if (c.echo.phase() == 1) display::text(80, 32, "your turn", C_ACCENT, 1);
  if (c.echo.phase() == 2) display::text(80, 32, c.echo.roundOk() ? "lovely!" : "oops...", C_ACCENT, 1);
  if (c.echo.phase() == 1) softKeys(c, "glow", "glow", "glow");
  else softKeys(c, "", "", "");
}

void drawLiftBarbellProp(const AppContext& c, int petDx, uint32_t now) {
  bool up = c.lift.phase() == 1 && c.lift.roundOk();
  int barY = stagePy(PET_LY + (up ? -5 : 9));
  int cx = (PET_LX + 20 + petDx) * 2, w = 3 + c.lift.round() * 2;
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
  bool up = c.lift.phase() == 1 && c.lift.roundOk();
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
  int r = c.lift.round() < 3 ? c.lift.round() : 2;
  char t[28];
  snprintf(t, sizeof(t), "lift %d/3: %s", r + 1, kWeights[r]);
  display::text(70, 16, t, C_TEXT, 1);
  if (c.lift.phase() == 1) display::text(70, 28, c.lift.roundOk() ? "hup! lifted!" : "oof... too heavy", C_ACCENT, 1);
  softKeys(c, "", c.lift.phase() == 0 ? "LIFT!" : "", "");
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

void drawDrip(AppContext& c, uint32_t now) {
  drawRiverbankBg(c);
  bool stunned = c.drip.stunned(now);
  bool happy = c.drip.celebratingCatch(now);
  const art::FormFrames& F = form(c);
  const art::Sprite* body = stunned ? F.sad : (happy ? F.happy0 : ((c.frame / 4) % 2 ? F.puff : F.rest));
  int px = c.drip.playerLogicalX();
  int bx = px - 20;
  gfx::blitStage(*body, bx, PET_LY);
  gfx::blitStage((c.frame / 4) % 2 ? art::waterline1 : art::waterline0, (gfx::STAGE_LW - 48) / 2, 38);
  for (int i = 0; i < pet::games::DripGame::kMaxDrops; ++i) {
    const auto& drop = c.drip.drop(i);
    if (!drop.active) continue;
    if (drop.grit) gfx::blitStage(art::burr, drop.x - 3, drop.y);
    else gfx::blitStage(art::raindrop, drop.x - 2, drop.y);
  }
  if (happy) gfx::blitStage(art::sparkle0, px - 2, PET_LY - 3);
  if (stunned) gfx::blitStage(art::sweat_drop, px + 10, PET_LY + 2);
  statusStrip(c);
  char t[28];
  snprintf(t, sizeof(t), "drips %d   %lus", c.drip.caught(), (unsigned long)c.drip.remainingSec(now));
  display::text(80, 16, t, C_TEXT, 1);
  softKeys(c, "<", "Tilt/L/R", ">");
}

int playItems(const AppContext& c, int* ids) {
  int n = 0;
  ids[n++] = kPlayLeaves;
  if (c.pet->s.stage != Stage::Pebbling) ids[n++] = kPlayEcho;
  ids[n++] = kPlayLift;
  ids[n++] = kPlayDance;
  ids[n++] = kPlayDrip;
  return n;
}

void drawPlayPick(AppContext& c, uint32_t now) {
  drawStage(c, now);
  int ids[kPlayCount], n = playItems(c, ids);
  int rowH = 12, h = 18 + n * rowH, y0 = 18;
  gfx::fillRect(24, y0, 112, h, C_STRIP);
  gfx::frameRect(24, y0, 112, h, C_BORDER);
  display::text(80, y0 + 3, "Play", C_TEXT, 1);
  static const char* names[] = {"Three Leaves", "Echo Glow", "Pebble Lift", "River Dance", "Drip Catch"};
  static_assert(sizeof(names) / sizeof(names[0]) == kPlayCount, "names size mismatch");
  for (int i = 0; i < n; ++i) {
    if (i == c.playIdx) gfx::fillRect(30, y0 + 15 + i * rowH, 100, 11, C_CELL);
    display::text(80, y0 + 17 + i * rowH, names[ids[i]], i == c.playIdx ? C_TEXT : C_DIM, 1);
  }
  statusStrip(c);
  softKeys(c, "up", "play", "down");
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

void startGameScene(AppContext& c, Scene gameScene, uint32_t now) {
  switch (gameScene) {
    case Scene::Leaves: c.leaves.start(now, c.gameRng); c.scene = Scene::Leaves; break;
    case Scene::Echo: {
      std::array<uint8_t, 5> motif{};
      for (int i = 0; i < 5; ++i) motif[size_t(i)] = c.pet->motif(i).colour;
      c.echo.start(now, motif, c.gameRng);
      c.scene = Scene::Echo;
      break;
    }
    case Scene::Lift: c.lift.start(now); c.scene = Scene::Lift; break;
    case Scene::Dance: c.dance.start(now, c.pet->s.stage == Stage::Pebbling, c.gameRng); c.scene = Scene::Dance; break;
    case Scene::Drip: c.drip.start(now); c.scene = Scene::Drip; break;
    default: break;
  }
}

void stepGameScene(AppContext& c, uint32_t now) {
  switch (c.scene) {
    case Scene::Leaves: finishGameOutcome(c, c.leaves.step(now, c.gameRng), now); break;
    case Scene::Echo: finishGameOutcome(c, c.echo.step(now), now); break;
    case Scene::Lift: finishGameOutcome(c, c.lift.step(now), now); break;
    case Scene::Dance: finishGameOutcome(c, c.dance.step(now), now); break;
    case Scene::Drip: dripStep(c, now); break;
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
    default: break;
  }
}

void handleGameScene(AppContext& c, const Ev& e, uint32_t now) {
  if (c.scene == Scene::PlayPick) {
    if (e.k != Kind::Short && e.k != Kind::Long) return;
    if (e.b == Btn::M && e.k == Kind::Long) { c.scene = Scene::Home; return; }
    int ids[kPlayCount], n = playItems(c, ids);
    if (e.b == Btn::L) c.playIdx = (c.playIdx + n - 1) % n;
    else if (e.b == Btn::R) c.playIdx = (c.playIdx + 1) % n;
    else startGameScene(c, kPlayScenes[ids[c.playIdx]], now);
    return;
  }
  pet::games::PressKind pk;
  if (!toGamePress(e.k, pk)) return;
  pet::Button btn = pet::Button(uint8_t(e.b));
  switch (c.scene) {
    case Scene::Leaves: c.leaves.onButton(btn, pk, now); break;
    case Scene::Echo: c.echo.onButton(btn, pk, now); break;
    case Scene::Lift: c.lift.onButton(btn, pk, now); break;
    case Scene::Dance: c.dance.onButton(btn, pk, now); break;
    case Scene::Drip: c.drip.onButton(btn, pk, now); break;
    default: break;
  }
}

bool gameSuppressesSeam(const AppContext& c) {
  return c.scene == Scene::Echo && c.echo.litStone() >= 0;
}

}  // namespace app
