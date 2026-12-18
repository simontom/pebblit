#include "ui_internal.h"

#include <cstdio>
#include <cstring>

#include "hal/display.h"

namespace app {
namespace {

enum ShopRow : int {
  kShopBerry,
  kShopTheme0,
  kShopTheme1,
  kShopTheme2,
  kShopTheme3,
  kShopBed0,
  kShopBed1,
  kShopBed2,
  kShopMystery,
  kShopBack,
  kShopRowCount
};

static_assert(kShopTheme3 - kShopTheme0 + 1 == pet::rules::kThemeCount, "ShopRow themes out of step");
static_assert(kShopBed2 - kShopBed0 + 1 == pet::rules::kBedCount, "ShopRow beds out of step");

constexpr int kShopVisible = 5;

void formatShopRow(const AppContext& c, int rowIdx, char* left, size_t lcap, char* right, size_t rcap) {
  const auto& s = c.pet->s;
  right[0] = '\0';
  if (rowIdx == kShopBerry) {
    std::snprintf(left, lcap, "River Berry x%u", s.riverBerry);
    std::snprintf(right, rcap, "%u dew", pet::rules::kBerryCost);
  } else if (rowIdx >= kShopTheme0 && rowIdx <= kShopTheme3) {
    uint8_t th = uint8_t(rowIdx - kShopTheme0);
    std::snprintf(left, lcap, "%s", pet::themeName(th));
    if (s.roomTheme == th) std::snprintf(right, rcap, "active");
    else if (s.ownedThemes & (1u << th)) std::snprintf(right, rcap, "use");
    else std::snprintf(right, rcap, "%u dew", pet::themeCost(th));
  } else if (rowIdx >= kShopBed0 && rowIdx <= kShopBed2) {
    uint8_t id = uint8_t(rowIdx - kShopBed0);
    if (id == 0) std::snprintf(left, lcap, "%s", pet::bedName(id));
    else std::snprintf(left, lcap, "%s Bed", pet::bedName(id));
    if (s.bedStyle == id) std::snprintf(right, rcap, "active");
    else if (s.ownedBeds & (1u << id)) std::snprintf(right, rcap, "use");
    else std::snprintf(right, rcap, "%u dew", pet::bedCost(id));
  } else if (rowIdx == kShopMystery) {
    std::snprintf(left, lcap, "Mystery Pebble");
    if (c.pet->souvenirCount() >= pet::rules::kSouvenirCount) std::snprintf(right, rcap, "all found");
    else std::snprintf(right, rcap, "%u dew", pet::rules::kMysteryCost);
  } else {
    std::snprintf(left, lcap, "< Back");
  }
}

const char* shopMidLabel(const AppContext& c) {
  const auto& s = c.pet->s;
  if (c.shopIdx == kShopBack) return "Back";
  if (c.shopIdx >= kShopTheme0 && c.shopIdx <= kShopTheme3) {
    uint8_t th = uint8_t(c.shopIdx - kShopTheme0);
    return s.roomTheme == th ? "OK" : (s.ownedThemes & (1u << th)) ? "Use" : "Buy";
  }
  if (c.shopIdx >= kShopBed0 && c.shopIdx <= kShopBed2) {
    uint8_t id = uint8_t(c.shopIdx - kShopBed0);
    return s.bedStyle == id ? "OK" : (s.ownedBeds & (1u << id)) ? "Use" : "Buy";
  }
  if (c.shopIdx == kShopMystery && c.pet->souvenirCount() >= pet::rules::kSouvenirCount) return "Done";
  return "Buy";
}

void drawShopScrollbar(int top) {
  constexpr int kTrackY = 26, kTrackH = 74;  // y = 26..99
  gfx::fillRect(156, kTrackY, 2, kTrackH, C_CELL);
  int maxTop = kShopRowCount - kShopVisible;
  int thumbH = (kTrackH * kShopVisible) / kShopRowCount;
  if (thumbH < 8) thumbH = 8;
  int thumbY = kTrackY + (maxTop > 0 ? ((kTrackH - thumbH) * top) / maxTop : 0);
  gfx::fillRect(156, thumbY, 2, thumbH, C_ACCENT);
}

void activateShopRow(AppContext& c, uint32_t now) {
  if (c.shopIdx == kShopBack) {
    c.scene = Scene::Home;
  } else if (c.shopIdx == kShopBerry) {
    if (c.pet->buyBerry()) {
      showToast(c, "bought River Berry!", now);
      markDirty(true);
    } else {
      showToast(c, c.pet->s.riverBerry >= pet::rules::kBerryMax ? "pantry full (max 9)" : "not enough dew", now);
    }
  } else if (c.shopIdx >= kShopTheme0 && c.shopIdx <= kShopTheme3) {
    uint8_t th = uint8_t(c.shopIdx - kShopTheme0);
    bool had = (c.pet->s.ownedThemes & (1u << th)) != 0;
    if (c.pet->buyOrSelectTheme(th)) {
      showToast(c, had ? "theme applied!" : "new theme unlocked!", now);
      markDirty(true);
    } else {
      showToast(c, "not enough dew", now);
    }
  } else if (c.shopIdx >= kShopBed0 && c.shopIdx <= kShopBed2) {
    uint8_t id = uint8_t(c.shopIdx - kShopBed0);
    bool had = (c.pet->s.ownedBeds & (1u << id)) != 0;
    if (c.pet->buyOrSelectBed(id)) {
      showToast(c, had ? "bed equipped!" : "new bed unlocked!", now);
      markDirty(true);
    } else {
      showToast(c, "not enough dew", now);
    }
  } else {
    int sv = c.pet->buyMysteryPebble();
    if (sv >= 0) {
      c.pet->takeSouvenir();
      char msg[36];
      std::snprintf(msg, sizeof(msg), "found: %s!", pet::souvenirName(sv));
      showFindToast(c, sv, msg, now, 3000);
      markDirty(true);
    } else {
      showToast(c, c.pet->souvenirCount() >= pet::rules::kSouvenirCount ? "all found!" : "not enough dew", now);
    }
  }
}

}  // namespace

void drawShop(AppContext& c, uint32_t now) {
  std::memset(display::fb, C_STRIP, sizeof(display::fb));
  statusStrip(c);
  char hdr[28];
  std::snprintf(hdr, sizeof(hdr), "Dew Shop  %u dew", c.pet->s.dew);
  display::text(80, 15, hdr, C_ACCENT, 1);
  if (c.shopIdx >= kShopRowCount) c.shopIdx = 0;
  int top = c.shopIdx > 3 ? c.shopIdx - 3 : 0;
  if (top > kShopRowCount - kShopVisible) top = kShopRowCount - kShopVisible;
  for (int row = 0; row < kShopVisible && top + row < kShopRowCount; ++row) {
    int i = top + row, y = 27 + row * 15;
    if (i == c.shopIdx) gfx::fillRect(6, y - 1, 146, 13, C_CELL);
    char left[22], right[14];
    formatShopRow(c, i, left, sizeof(left), right, sizeof(right));
    display::text(10, y + 2, left, i == c.shopIdx ? C_TEXT : C_DIM);
    if (right[0]) display::text(148, y + 2, right, i == c.shopIdx ? C_ACCENT : C_DIM, 2);
  }
  drawShopScrollbar(top);
  drawToast(c, now);
  softKeys(c, "^", shopMidLabel(c), "v");
}

void handleShop(AppContext& c, const Ev& e, uint32_t now) {
  if (e.b == Btn::M && e.k == Kind::Long) {
    c.scene = Scene::Home;
    return;
  }
  if (e.k != Kind::Short && e.k != Kind::Repeat) return;
  if (e.b == Btn::L) c.shopIdx = (c.shopIdx + kShopRowCount - 1) % kShopRowCount;
  else if (e.b == Btn::R) c.shopIdx = (c.shopIdx + 1) % kShopRowCount;
  else if (e.b == Btn::M) activateShopRow(c, now);
}

}  // namespace app
