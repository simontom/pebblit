#include "ui_internal.h"

#include "hal/display.h"

namespace app {
namespace {

void drawBedProp(const AppContext& c, int petDx, uint32_t now) {
  gfx::blitStage(activeBedSprite(c), 17 + petDx / 2, 33);
  if (c.rock.drowsy() >= 70) {
    int lift = int((now / 260) % 5);
    gfx::blitStage(art::zz, 50 + petDx / 2, 13 - lift);
  }
}

const char* tuckToast(uint8_t bedStyle) {
  switch (bedStyle) {
    case 1: return "tucked into driftwood";
    case 2: return "tucked into flat fern";
    case 3: return "snug in soft wool";
    default: return "tucked into the moss bed";
  }
}

}  // namespace

void enterBed(AppContext& c) {
  c.rock.reset();
  c.scene = Scene::Bed;
}

void finishRockSleep(AppContext& c, uint32_t now) {
  c.scene = Scene::Home;
  pet::Reaction r = c.pet->rockToSleep();
  react(c, r, Anim::Tuck, now);
  if (r == pet::Reaction::Ok) showToast(c, "rocked to sleep", now, 2200);
}

void stepBed(AppContext& c, uint32_t now) {
  if (c.scene != Scene::Bed) return;
  c.rock.tick(now);
  if (c.rock.done()) finishRockSleep(c, now);
}

void drawBed(AppContext& c, uint32_t now) {
  const auto& F = form(c);
  const uint8_t d = c.rock.drowsy();
  StageOverride ov;
  ov.body = d >= 70 ? F.sleep : (d >= 35 ? F.tired : F.rest);
  ov.dx = c.rock.sway();
  ov.dy = d >= 70 ? 1 : 0;
  ov.drawProp = drawBedProp;
  drawStage(c, now, &ov);
  statusStrip(c);

  const bool fast = c.rock.tooFast(now);
  const char* prompt = fast ? "gentler..."
                            : d >= 70 ? "almost asleep..."
                            : d >= 35 ? "getting sleepy..."
                                      : "rock gently...";
  gfx::fillRect(20, 14, 120, 22, C_STRIP);
  gfx::frameRect(20, 14, 120, 22, C_BORDER);
  display::text(80, 17, prompt, fast ? C_WARN : C_TEXT, 1);
  gfx::fillRect(26, 27, 108, 5, C_CELL);
  int fillW = (108 * int(d)) / 100;
  if (fillW > 0) gfx::fillRect(26, 27, fillW, 5, C_ACCENT);
  gfx::frameRect(25, 26, 110, 7, C_BORDER);

  drawToast(c, now);
  softKeys(c, "Back", "Tuck", "Rock");
}

void handleBed(AppContext& c, const Ev& e, uint32_t now) {
  if (e.b == Btn::M && e.k == Kind::Long) {
    c.scene = Scene::Home;
    return;
  }
  if (e.k != Kind::Short) return;
  if (e.b == Btn::L) {
    c.scene = Scene::Home;
  } else if (e.b == Btn::M) {
    c.scene = Scene::Home;
    pet::Reaction r = c.pet->tuckIntoBed();
    react(c, r, Anim::Tuck, now);
    if (r == pet::Reaction::Ok) showToast(c, tuckToast(c.pet->s.bedStyle), now);
  } else if (e.b == Btn::R) {
    if (c.rock.nudge(now)) finishRockSleep(c, now);
  }
}

}  // namespace app
