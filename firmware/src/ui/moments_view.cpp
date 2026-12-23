// Calendar moments on the riverbank: the once-a-year gift (toast, glow, LED blink) and each moment's
// all-day scene touch. The dates and gifts are pure rules (pet_calendar.cpp); this file only shows them.
#include "ui_internal.h"

#include "hal/display.h"
#include "hal/mood_light.h"

namespace app {

namespace {

int posMod(int v, int m) { return ((v % m) + m) % m; }

bool eveningOrNight(const AppContext& c, int fromMin) {
  int m = localMinutes(c, nowEpoch());
  return m >= fromMin || m < 6 * 60;  // a moment day ends at 06:00
}

void drawStars(uint32_t now) {  // the longest night: a sky full of twinkling stars
  for (int i = 0; i < 14; ++i) {
    if (((now / 400 + i * 3) % 5) == 0) continue;
    int x = 4 + (i * 53) % 152, y = gfx::STAGE_Y + 2 + (i * 17) % 28;
    gfx::fillRect(x, y, 2, 2, i % 3 ? E_FOAM : C_WHITE);
  }
}

void drawCandleBoats(uint32_t now) {  // walnut-shell boats with a candle drifting on the far water
  for (int i = 0; i < 2; ++i) {
    int x = posMod(int(now / 90) + i * 90, display::W + 40) - 20, y = gfx::STAGE_Y + 50 + i * 6;
    gfx::fillEllipse(x + 6, y + 3, 6, 2, W_LEAF);  // the half shell
    gfx::fillRect(x + 5, y - 3, 2, 4, C_WHITE);    // the candle
    gfx::fillRect(x + 5, y - 6 + int((now / 250 + i) % 2), 2, 2, C_ACCENT);  // its flame
  }
}

void drawFireflies(uint32_t now) {  // midsummer: fireflies over the reeds and moss
  for (int i = 0; i < 8; ++i) {
    if (((now / 300 + i * 5) % 6) < 2) continue;
    int x = posMod(i * 41 + int(now / 220) * (i % 2 ? 1 : -1), display::W);
    int y = gfx::STAGE_Y + 30 + (i * 13) % 40 + int((now / 500 + i) % 3) * 2;
    gfx::fillRect(x, y, 2, 2, E_GLOW);
  }
}

void drawBlossom(uint32_t now) {  // first blossom: extra petals, whatever the weather
  for (int i = 0; i < 8; ++i) {
    int t = int(now / 150) + i * 17;
    int x = posMod(i * 29 + t * 2 + ((t / 3) % 3) - 1, display::W);
    int y = gfx::STAGE_Y + posMod(i * 21 + t, gfx::STAGE_LH * 2 - 12);
    gfx::fillRect(x, y, 2, 2, W_PETAL);
  }
}

}  // namespace

bool momentNight(const AppContext& c) {
  return c.pet->moment() == pet::Moment::WinterSolstice && eveningOrNight(c, 16 * 60);
}

void drawMomentBack(const AppContext& c, uint32_t now, bool night) {
  const pet::Weather w = c.pet->weather();
  const bool clearSky = w != pet::Weather::Rain && w != pet::Weather::Storm;  // no stars or moon through rain
  switch (c.pet->moment()) {
    case pet::Moment::WinterSolstice:
      if (night && clearSky) drawStars(now);
      break;
    case pet::Moment::WinterFeast: drawCandleBoats(now); break;
    case pet::Moment::SpringEquinox: drawBlossom(now); break;
    case pet::Moment::Midsummer:
      if (clearSky && (night || eveningOrNight(c, 19 * 60))) drawFireflies(now);
      break;
    case pet::Moment::AutumnEquinox:
      if (night && clearSky) {  // a big low harvest moon, left of the dream bubble
        gfx::fillEllipse(30, gfx::STAGE_Y + 16, 9, 9, C_ACCENT);
        gfx::fillEllipse(27, gfx::STAGE_Y + 13, 2, 2, W_LEAF);
      }
      break;
    default: break;
  }
}

void drawMomentFront(const AppContext& c, uint32_t now) {
  if (c.pet->moment() != pet::Moment::YearsEnd || !eveningOrNight(c, 16 * 60)) return;
  gfx::fillRect(18, gfx::STAGE_Y + 62, 2, 12, W_LEAF);  // a quiet sparkler in the left moss mound
  gfx::blitStage((now / 150) % 2 ? art::sparkle0 : art::sparkle1, 7, 28);
}

// Every 2 s on Home: today's gift, once a year (the rules decide). Never wakes the screen, never covers
// another toast or reaction.
void momentStep(AppContext& c, uint32_t now) {
  constexpr uint32_t kCheckMs = 2000;
  if (c.nextMomentCheckMs && !pet::deadlineOver(now, c.nextMomentCheckMs, kCheckMs)) return;
  c.nextMomentCheckMs = (now + kCheckMs) ? now + kCheckMs : 1u;
  if (!c.screenOn || c.scene != Scene::Home || c.anim != Anim::None) return;
  if (activeDeadline(now, c.toastUntilMs)) return;
  pet::Moment mo = c.pet->celebrateMoment();
  if (mo == pet::Moment::None) return;
  showToast(c, pet::momentToast(mo), now, 3500);
  if (!c.pet->asleep()) startAnim(c, Anim::Happy);
  c.greetStartMs = c.greetEndMs = now + 300;  // the glow motif plays on its seam
  for (int i = 0; i < 5; ++i) c.greetEndMs += c.pet->motif(i).len * 100u;
  if (!c.pet->inQuietHours(nowEpoch())) hal::moodLight().set(hal::MoodPattern::Blink);
  markDirty(true);
}

}  // namespace app
