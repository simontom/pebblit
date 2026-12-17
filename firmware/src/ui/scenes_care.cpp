#include "ui_internal.h"
#include <Arduino.h>
#include <cstdio>
#include <cstring>
#include "hal/display.h"
#include "hal/save.h"

namespace app {
namespace {

using pet::Need;
using pet::Reaction;
using pet::Stage;
using pet::Weather;

bool peeking(AppContext& c, uint32_t now) { return activeDeadline(now, c.peekUntilMs); }

void drawHome(AppContext& c, uint32_t now) {
  if (!c.sendOffAsked && c.anim == Anim::None && c.pet->sendOffOffered() && !c.pet->asleep()) {
    c.sendOffAsked = true; c.scene = Scene::SendOff;
  }
  drawStage(c, now); drawBubble(c, now); statusStrip(c);
  if (peeking(c, now)) {  // status peek overlay
    gfx::fillRect(50, 16, 106, 50, C_STRIP); gfx::frameRect(50, 16, 106, 50, C_BORDER);
    drawPips(54, 20, art::glyph_cracker, c.pet->s.full, "food");
    drawPips(54, 31, art::glyph_spark, c.pet->s.joy, "joy");
    drawPips(54, 42, art::glyph_droplet, c.pet->s.clean, "clean");
    drawPips(54, 53, art::glyph_moon, c.pet->s.energy, "energy");
  }
  drawToast(c, now);
  if (c.pet->s.dormant) softKeys(c, "Nuzzle", "Tea", "Brush");
  else softKeys(c, c.nuzzling ? "Nuzzle" : peeking(c, now) ? "Hide" : "Look", bubbleAction(c), "Menu");
}

struct Item { const char* name; const art::Sprite* icon; };
const Item kItems[] = {{"Pantry", &art::icon_pantry}, {"Brush", &art::icon_brush},       {"Play", &art::icon_play},
                       {"Read", &art::icon_read},     {"Bed", &art::icon_bed},           {"Mend", &art::icon_mend},
                       {"Status", &art::icon_status}, {"Settings", &art::icon_settings}, {"Shop", &art::icon_shop}};
constexpr int kAllItems = sizeof(kItems) / sizeof(kItems[0]);
static_assert(kItCount == kAllItems, "ItemId out of step with kItems");
// While it sleeps, the menu is quiet: only Status and Settings (nothing that needs it awake).
int menuIds[kAllItems];
int kItemCount = kAllItems;

void buildMenu(AppContext& c) {
  kItemCount = 0;
  bool quiet = c.pet->asleep();
  for (int i = 0; i < kAllItems; ++i)
    if (!quiet || i == kItStatus || i == kItSettings) menuIds[kItemCount++] = i;
  if (c.carouselIdx >= kItemCount) c.carouselIdx = 0;
}

void drawCarousel(AppContext& c, uint32_t now) {
  buildMenu(c); drawStage(c, now);
  gfx::fillRect(20, 20, 120, 80, C_STRIP); gfx::frameRect(20, 20, 120, 80, C_BORDER);
  for (int d = -1; d <= 1; ++d) {
    int i = (c.carouselIdx + d + kItemCount) % kItemCount;
    if (d == 0) gfx::blit(*kItems[menuIds[i]].icon, 62, 28, 3);
    else if (kItemCount > 2 || d > 0) gfx::blit(*kItems[menuIds[i]].icon, d < 0 ? 26 : 110, 40, 2);
  }
  display::text(80, 80, kItems[menuIds[c.carouselIdx]].name, C_TEXT, 1);
  for (int i = 0; i < kItemCount; ++i)
    gfx::fillRect(80 - kItemCount * 4 + i * 8, 92, 4, 3, i == c.carouselIdx ? C_TEXT : C_CELL);
  statusStrip(c); drawToast(c, now); softKeys(c, "<", "OK", ">");
}

void drawPantry(AppContext& c, uint32_t now) {
  drawStage(c, now);
  bool hasBerry = c.pet->s.riverBerry > 0;
  int count = hasBerry ? 3 : 2;
  if (c.pantryIdx >= count) c.pantryIdx = 0;
  gfx::fillRect(16, 24, 128, 64, C_STRIP); gfx::frameRect(16, 24, 128, 64, C_BORDER);
  for (int i = 0; i < count; ++i) {
    int x = hasBerry ? (24 + i * 40) : (40 + i * 52), w = hasBerry ? 32 : 36;
    if (i == c.pantryIdx) gfx::frameRect(x - 2, 30, w, 36, C_ACCENT);
    if (i == 0) gfx::blit(art::cracker, x + (hasBerry ? 2 : 1), 38, 3);
    else if (i == 1) gfx::blit(art::raindrop, x + 6, 36, 3);
    else gfx::blit(art::river_berry, x + 3, 36, 3);
  }
  char label[28];
  if (c.pantryIdx == 0) snprintf(label, sizeof(label), "Mineral cracker");
  else if (c.pantryIdx == 1) snprintf(label, sizeof(label), "Rain drop");
  else snprintf(label, sizeof(label), "River Berry (x%u)", c.pet->s.riverBerry);
  display::text(80, 72, label, C_TEXT, 1);
  statusStrip(c); drawToast(c, now); softKeys(c, "<", "Give", ">");
}

void drawShop(AppContext& c, uint32_t now) {
  const auto& s = c.pet->s;
  memset(display::fb, C_STRIP, sizeof(display::fb)); statusStrip(c);
  char hdr[28]; snprintf(hdr, sizeof(hdr), "Dew Shop  %u dew", s.dew);
  display::text(80, 15, hdr, C_ACCENT, 1);
  static constexpr int kRows = 7;  // 0 berry, 1..4 themes 0..3, 5 mystery pebble, 6 back
  int top = c.shopIdx > 3 ? c.shopIdx - 3 : 0;
  if (top > kRows - 5) top = kRows - 5;
  for (int row = 0; row < 5 && top + row < kRows; ++row) {
    int i = top + row, y = 27 + row * 15;
    if (i == c.shopIdx) gfx::fillRect(6, y - 1, 148, 13, C_CELL);
    char left[22], right[14];
    if (i == 0) { snprintf(left, sizeof(left), "River Berry x%u", s.riverBerry); snprintf(right, sizeof(right), "%u dew", pet::rules::kBerryCost); }
    else if (i >= 1 && i <= 4) {
      uint8_t th = uint8_t(i - 1);
      snprintf(left, sizeof(left), "%s", pet::themeName(th));
      if (s.roomTheme == th) snprintf(right, sizeof(right), "active");
      else if (s.ownedThemes & (1u << th)) snprintf(right, sizeof(right), "use");
      else snprintf(right, sizeof(right), "%u dew", pet::themeCost(th));
    } else if (i == 5) {
      snprintf(left, sizeof(left), "Mystery Pebble");
      if (c.pet->souvenirCount() >= pet::rules::kSouvenirCount) snprintf(right, sizeof(right), "all 8!");
      else snprintf(right, sizeof(right), "%u dew", pet::rules::kMysteryCost);
    } else { snprintf(left, sizeof(left), "< Back"); right[0] = 0; }
    display::text(10, y + 2, left, i == c.shopIdx ? C_TEXT : C_DIM);
    if (right[0]) display::text(150, y + 2, right, i == c.shopIdx ? C_ACCENT : C_DIM, 2);
  }
  drawToast(c, now);
  const char* mid = "Buy";
  if (c.shopIdx == 6) mid = "Back";
  else if (c.shopIdx >= 1 && c.shopIdx <= 4) {
    uint8_t th = uint8_t(c.shopIdx - 1);
    mid = s.roomTheme == th ? "OK" : (s.ownedThemes & (1u << th)) ? "Use" : "Buy";
  } else if (c.shopIdx == 5 && c.pet->souvenirCount() >= pet::rules::kSouvenirCount) mid = "Done";
  softKeys(c, "^", mid, "v");
}

void drawBrush(AppContext& c, uint32_t now) {
  drawStage(c, now); statusStrip(c);
  drawPips(30, 16, art::glyph_droplet, c.pet->s.clean, "clean");
  drawToast(c, now);
  softKeys(c, c.brushLast == 0 ? "" : "Sweep", "Done", c.brushLast == 2 ? "" : "Sweep");
}

void handleHome(AppContext& c, const Ev& e, uint32_t now) {
  if (c.pet->s.dormant) {  // three gentle actions revive
    if (e.k != Kind::Short) return;
    if (e.b == Btn::L) react(c, c.pet->nuzzle(), Anim::None, now);
    if (e.b == Btn::M) react(c, c.pet->mend(), Anim::None, now);
    if (e.b == Btn::R) react(c, c.pet->brushSweep(), Anim::None, now);
    if (c.pet->s.dormant && c.pet->s.reviveActions) {
      char t[24]; snprintf(t, sizeof(t), "stirring... %d/3", c.pet->s.reviveActions); showToast(c, t, now);
    }
    return;
  }
  if (e.b == Btn::L && e.k == Kind::Short) { uint32_t pe = now + 4000; c.peekUntilMs = peeking(c, now) ? 0 : (pe ? pe : 1u); }
  if (e.b == Btn::L && e.k == Kind::HoldStart) {
    c.peekUntilMs = 0;
    if (c.pet->asleep()) c.scene = Scene::WakeAsk;
    else {
      c.nuzzling = true;
      Reaction r = c.pet->nuzzle();
      react(c, r, Anim::None, now);
      if (r == Reaction::Ok && c.pet->weather() == Weather::Storm && !c.pet->s.dormant) showToast(c, "safe with you", now);
    }
  }
  if (e.b == Btn::L && e.k == Kind::HoldEnd) c.nuzzling = false;
  if (e.b == Btn::M && e.k == Kind::Short) bubbleAct(c, now);
  if (e.b == Btn::R && (e.k == Kind::Repeat || e.k == Kind::Long)) sleepScreenNow(c);
  if (e.b == Btn::R && e.k == Kind::Short) {
    if (c.pet->asleep()) { c.carouselIdx = 0; showToast(c, "shh - quiet menu", now); }
    c.scene = Scene::Carousel; buildMenu(c);
  }
}

void handlePantry(AppContext& c, const Ev& e, uint32_t now) {
  int count = c.pet->s.riverBerry > 0 ? 3 : 2;
  if (e.b == Btn::L && e.k == Kind::Short) c.pantryIdx = (c.pantryIdx + count - 1) % count;
  if (e.b == Btn::R && e.k == Kind::Short) c.pantryIdx = (c.pantryIdx + 1) % count;
  if (e.b == Btn::M && e.k == Kind::Short) {
    c.scene = Scene::Home;
    if (c.pantryIdx == 2 && c.pet->s.riverBerry > 0) {
      Reaction r = c.pet->feedBerry(); react(c, r, Anim::Snack, now);
      if (r == Reaction::Ok) showToast(c, "yummy river berry!", now);
    } else {
      bool fav = (c.pantryIdx == 0) == (c.pet->favouriteFood() == pet::Food::Cracker);
      Reaction r = c.pantryIdx == 0 ? c.pet->feedCracker() : c.pet->feedRaindrop();
      react(c, r, c.pantryIdx == 0 ? Anim::Eat : Anim::Snack, now);
      if (r == Reaction::Ok) {
        Weather w = c.pet->weather();
        if (c.pantryIdx == 1 && w == Weather::Storm) showToast(c, "caught a storm drop!", now);
        else if (c.pantryIdx == 1 && w == Weather::Rain) showToast(c, "fresh from the sky!", now);
        else if (fav) showToast(c, "its favourite!", now);
      }
    }
  }
  if (e.b == Btn::M && e.k == Kind::Long) c.scene = Scene::Carousel;
}

void handleShop(AppContext& c, const Ev& e, uint32_t now) {
  if (e.b == Btn::M && e.k == Kind::Long) { c.scene = Scene::Home; return; }
  if (e.k != Kind::Short && e.k != Kind::Repeat) return;
  if (e.b == Btn::L) c.shopIdx = (c.shopIdx + 6) % 7;
  else if (e.b == Btn::R) c.shopIdx = (c.shopIdx + 1) % 7;
  else if (e.b == Btn::M) {
    if (c.shopIdx == 6) c.scene = Scene::Home;
    else if (c.shopIdx == 0) {
      if (c.pet->buyBerry()) { showToast(c, "bought River Berry!", now); markDirty(true); }
      else showToast(c, c.pet->s.riverBerry >= pet::rules::kBerryMax ? "pantry full (max 9)" : "not enough dew", now);
    } else if (c.shopIdx >= 1 && c.shopIdx <= 4) {
      uint8_t th = uint8_t(c.shopIdx - 1);
      bool had = (c.pet->s.ownedThemes & (1u << th)) != 0;
      if (c.pet->buyOrSelectTheme(th)) { showToast(c, had ? "theme applied!" : "new theme unlocked!", now); markDirty(true); }
      else showToast(c, "not enough dew", now);
    } else {
      int sv = c.pet->buyMysteryPebble();
      if (sv >= 0) {
        c.pet->takeSouvenir();
        char msg[36]; snprintf(msg, sizeof(msg), "found: %s!", pet::souvenirName(sv));
        showToast(c, msg, now, 3000); markDirty(true);
      } else showToast(c, c.pet->souvenirCount() >= pet::rules::kSouvenirCount ? "all 8 collected!" : "not enough dew", now);
    }
  }
}

void handleBrush(AppContext& c, const Ev& e, uint32_t now) {
  if ((e.b == Btn::L || e.b == Btn::R) && e.k == Kind::Short && int(e.b) != c.brushLast) {
    c.brushLast = int(e.b);
    Reaction r = c.pet->brushSweep(); ++c.brushSweeps; startAnim(c, Anim::Brush);
    if (c.weather.snowDust > 0) triggerSnowPuff(c, now);
    if (r == Reaction::Revived) { c.scene = Scene::Home; react(c, r, Anim::Revive, now); }
    markDirty();
  }
  if (e.b == Btn::M) { c.scene = Scene::Home; if (c.brushSweeps && c.pet->s.clean >= 90) startAnim(c, Anim::Happy); }
}

}  // namespace

void react(AppContext& c, pet::Reaction r, Anim okAnim, uint32_t now) {
  switch (r) {
    case Reaction::Ok: startAnim(c, okAnim); break;
    case Reaction::Revived: {
      startAnim(c, Anim::Revive);
      int sv = c.pet->takeSouvenir();
      static char msg[40];
      if (sv >= 0) snprintf(msg, sizeof(msg), "brought a %s", pet::souvenirName(sv));
      showToast(c, sv >= 0 ? msg : "it wakes up!", now, sv >= 0 ? 3500 : 1500);
      break;
    }
    case Reaction::Full: startAnim(c, Anim::Refuse); showToast(c, "too full", now); break;
    case Reaction::TooManySnacks: startAnim(c, Anim::Refuse); showToast(c, "no more snacks", now); break;
    case Reaction::TooSleepy: startAnim(c, Anim::Refuse); showToast(c, "too sleepy...", now); break;
    case Reaction::Asleep: showToast(c, "shh, sleeping", now); break;
    case Reaction::Dormant: showToast(c, "needs gentle care", now); break;
    default: break;
  }
  markDirty(true);
}

void openItem(AppContext& c, int idx, uint32_t now) {
  switch (idx) {
    case kItPantry: c.scene = Scene::Pantry; c.pantryIdx = 0; break;
    case kItBrush:
      if (c.pet->s.dormant || !c.pet->asleep()) { c.scene = Scene::Brush; c.brushLast = -1; c.brushSweeps = 0; }
      else { c.scene = Scene::Home; react(c, Reaction::Asleep, Anim::None, now); }
      break;
    case kItPlay: openPlay(c, now); break;
    case kItRead: {
      c.scene = Scene::Home;
      Reaction r = c.pet->readBook();
      react(c, r, Anim::Read, now);
      if (r == Reaction::Ok) {
        Weather w = c.pet->weather();
        if (w == Weather::Storm) showToast(c, "snug through the storm", now, 3500);
        else if (w == Weather::Rain) showToast(c, "cozy in the rain", now, 3500);
        else {
          static const char* kBooks[4] = {"reading: River Tales", "reading: Moss & Moon", "reading: Pebble Lore",
                                          "reading: Skipping Stones"};
          showToast(c, kBooks[esp_random() % 4], now, 3500);
        }
      }
      break;
    }
    case kItBed:
      if (c.pet->s.dormant || c.pet->asleep()) { c.scene = Scene::Home; react(c, c.pet->tuckIntoBed(), Anim::Tuck, now); }
      else enterBed(c);
      break;
    case kItMend: c.scene = Scene::Home; react(c, c.pet->mend(), Anim::Tea, now); if (c.pet->s.teaGiven) showToast(c, "warm tea... now rest", now); break;
    case kItStatus: enterStatus(c); break;
    case kItSettings: enterSettings(c); break;
    case kItShop: c.scene = Scene::Shop; c.shopIdx = 0; break;
    default: break;
  }
}

void bubbleAct(AppContext& c, uint32_t now) {
  if (c.pet->s.dormant) { react(c, c.pet->nuzzle(), Anim::None, now); return; }
  if (c.pet->asleep()) { c.scene = Scene::WakeAsk; return; }
  switch (c.pet->topNeed()) {
    case Need::Hungry: react(c, c.pet->feedCracker(), Anim::Eat, now); break;
    case Need::Mossy: openItem(c, kItBrush, now); break;
    case Need::Bored: openPlay(c, now); break;
    case Need::Tired: openItem(c, kItBed, now); break;
    case Need::Sick: openItem(c, kItMend, now); break;
    default:  // nothing needed: say hi - a hop and its glow motif
      startAnim(c, Anim::Hi);
      c.greetStartMs = c.greetEndMs = now;
      for (int i = 0; i < 5; ++i) c.greetEndMs += c.pet->motif(i).len * 100u;
      break;
  }
}

void greet(AppContext& c, uint32_t now) {
  if (c.pet->s.stage == Stage::Dewstone || c.pet->s.dormant) return;
  c.greetStartMs = c.greetEndMs = now + 300;
  for (int i = 0; i < 5; ++i) c.greetEndMs += c.pet->motif(i).len * 100u;
  if (!c.pet->asleep()) {
    if (c.pet->s.bond >= 60) startAnim(c, Anim::Happy);  // happy hop
    if (c.pet->s.bond > 150) c.greetEndMs += 600;        // seam flares a little longer
  }
  if (now - c.lastCheckInMs > 3600000ul || !c.lastCheckInMs) {
    c.pet->noteCheckIn(nowEpoch()); c.lastCheckInMs = now; markDirty();
  }
}

void finishSendOff(AppContext& c, uint32_t now) {
  auto& s = c.pet->s;
  char line[48];
  snprintf(line, sizeof(line), "%s %s %lud", s.name[0] ? s.name : "?", pet::stageName(s.adultForm),
           (unsigned long)(s.totalLivedMin / 1440));
  save::appendPast(line);
  pet::Settings keep = s.settings;
  uint16_t head = c.pet->packMotifHead(), keepDew = s.dew, keepSouv = s.souvenirs;
  pet::Trait heir = c.pet->dominant();
  uint8_t keepBerry = s.riverBerry, keepTheme = s.roomTheme, keepOwned = s.ownedThemes;
  uint32_t e = nowEpoch();
  s = pet::PetState();
  s.settings = keep; s.dew = keepDew; s.souvenirs = keepSouv;
  s.riverBerry = keepBerry; s.roomTheme = keepTheme; s.ownedThemes = keepOwned;
  c.pet->seed((uint64_t(esp_random()) << 32) | esp_random(), (uint64_t(esp_random()) << 32) | esp_random());
  s.inheritedMotif = head; s.inheritedTrait = uint8_t(heir); s.lastSimEpoch = e;
  c.hatchPhase = 0; c.sendOffAsked = false; c.scene = Scene::Hatch;
  showToast(c, "a new Dewstone...", now, 3000);
  markDirty(true);
}

void drawCareScene(AppContext& c, uint32_t now) {
  switch (c.scene) {
    case Scene::Home: drawHome(c, now); break;
    case Scene::WakeAsk:
      drawHome(c, now);
      gfx::fillRect(30, 40, 100, 30, C_STRIP); gfx::frameRect(30, 40, 100, 30, C_BORDER);
      display::text(80, 50, "Wake it up?", C_TEXT, 1);
      softKeys(c, "No", "Yes", "No");
      break;
    case Scene::SendOff:
      drawHome(c, now);
      gfx::fillRect(14, 30, 132, 50, C_STRIP); gfx::frameRect(14, 30, 132, 50, C_BORDER);
      display::text(80, 38, "a long, good life...", C_TEXT, 1);
      display::text(80, 52, "graduate downriver?", C_DIM, 1);
      display::text(80, 66, "(its Dewstone keeps its heart)", C_DIM, 1);
      softKeys(c, "Not yet", "Graduate", "Not yet");
      break;
    case Scene::Carousel: drawCarousel(c, now); break;
    case Scene::Pantry: drawPantry(c, now); break;
    case Scene::Brush: drawBrush(c, now); break;
    case Scene::Shop: drawShop(c, now); break;
    default: break;
  }
}

void handleCareScene(AppContext& c, const Ev& e, uint32_t now) {
  switch (c.scene) {
    case Scene::Home: handleHome(c, e, now); break;
    case Scene::SendOff:
      if (e.k != Kind::Short) break;
      if (e.b == Btn::M) { c.scene = Scene::Home; startAnim(c, Anim::Farewell); }
      else { c.pet->sendOffLater(); markDirty(true); c.scene = Scene::Home; showToast(c, "not yet - stay a while", now); }
      break;
    case Scene::WakeAsk:
      if (e.k != Kind::Short) break;
      if (e.b == Btn::M) { react(c, c.pet->wake(), Anim::Wake, now); showToast(c, "*yawn*", now); }
      c.scene = Scene::Home;
      break;
    case Scene::Carousel:
      buildMenu(c);
      if (e.b == Btn::L && (e.k == Kind::Short || e.k == Kind::Repeat)) c.carouselIdx = (c.carouselIdx + kItemCount - 1) % kItemCount;
      if (e.b == Btn::R && (e.k == Kind::Short || e.k == Kind::Repeat)) c.carouselIdx = (c.carouselIdx + 1) % kItemCount;
      if (e.b == Btn::M && e.k == Kind::Short) openItem(c, menuIds[c.carouselIdx], now);
      if (e.b == Btn::M && e.k == Kind::Long) c.scene = Scene::Home;
      break;
    case Scene::Pantry: handlePantry(c, e, now); break;
    case Scene::Shop: handleShop(c, e, now); break;
    case Scene::Brush: handleBrush(c, e, now); break;
    default: break;
  }
}

}  // namespace app
