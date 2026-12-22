// Riverbank visitors on the Home stage (pet_core visitors.h decides who and when): the sheep grazes on the
// right bank, the river dino wades on the left. "Hi!" greets the visitor once per visit.
#include <cstdio>

#include "ui_internal.h"

namespace app {

pet::Visit currentVisit(const AppContext& c) {
  const auto& s = c.pet->s;
  if (c.visitOverride >= 0) return {pet::Visitor(c.visitOverride), 1};  // console `visit`
  if (s.settings.clock == pet::ClockState::None || s.stage == pet::Stage::Dewstone || s.dormant) return {};
  uint32_t e = nowEpoch();
  if (c.pet->inQuietHours(e)) return {};
  return pet::visitAt(e, s.settings.tzOffsetSec);
}

void drawVisitor(const AppContext& c, uint32_t now) {
  const pet::Visit v = currentVisit(c);
  const bool alt = (now / 1400) % 3 == 0;  // now and then the sheep grazes, the dino nods
  if (v.who == pet::Visitor::Sheep) gfx::blitStage(alt ? art::visitor_sheep1 : art::visitor_sheep0, 62, 33);
  else if (v.who == pet::Visitor::Dino) gfx::blitStage(alt ? art::visitor_dino1 : art::visitor_dino0, 1, 26);
}

bool greetVisitor(AppContext& c, uint32_t now) {
  const pet::Visit v = currentVisit(c);
  if (v.who == pet::Visitor::None || c.greetedVisitSlot == v.slot) return false;
  c.greetedVisitSlot = v.slot;
  startAnim(c, Anim::Hi);
  int gift = c.pet->greetVisitor(v.who);
  const bool sheep = v.who == pet::Visitor::Sheep;
  if (gift >= 0) {
    showFindToast(c, gift, sheep ? "a wool tuft for you!" : "a fossil track!", now, 3500);
  } else {
    showToast(c, sheep ? "baa! (a friendly sheep)" : "a tiny happy rumble!", now);
  }
  markDirty(gift >= 0);  // a souvenir is kept at once, a plain hello can wait
  return true;
}

}  // namespace app
