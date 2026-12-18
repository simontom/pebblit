// Dew Shop: a short top list (things to buy right away, then the Riverbank themes and the Beds as their
// own lists) so nothing needs scrolling. LEFT/RIGHT move, MIDDLE buys / uses / opens, hold MIDDLE = Home.
#include "ui_internal.h"

#include <cstdio>
#include <cstring>

#include "hal/display.h"

namespace app {
namespace {

enum class RowType : uint8_t { Berry, Mystery, OpenThemes, OpenBeds, Theme, Bed, Back };
struct Row {
  RowType type;
  uint8_t id;
};

enum ShopList : int { kListTop = 0, kListThemes = 1, kListBeds = 2 };
constexpr int kRowH = 15, kRowY = 27;

int rowCount(int list) {
  if (list == kListThemes) return pet::rules::kThemeCount + 1;
  if (list == kListBeds) return pet::rules::kBedCount + 1;
  return 5;  // berry, mystery, themes, beds, back
}

Row rowAt(int list, int i) {
  if (i >= rowCount(list) - 1) return {RowType::Back, 0};
  if (list == kListThemes) return {RowType::Theme, uint8_t(i)};
  if (list == kListBeds) return {RowType::Bed, uint8_t(i)};
  static const RowType kTop[4] = {RowType::Berry, RowType::Mystery, RowType::OpenThemes, RowType::OpenBeds};
  return {kTop[i], 0};
}

int popcount(uint32_t m) {
  int n = 0;
  for (; m; m &= m - 1) ++n;
  return n;
}

void formatRow(const AppContext& c, Row r, char* left, size_t lcap, char* right, size_t rcap) {
  const auto& s = c.pet->s;
  right[0] = '\0';
  switch (r.type) {
    case RowType::Berry:
      std::snprintf(left, lcap, "River Berry x%u", s.riverBerry);
      std::snprintf(right, rcap, "%u dew", pet::rules::kBerryCost);
      break;
    case RowType::Mystery:
      std::snprintf(left, lcap, "Mystery Pebble");
      if (c.pet->souvenirCount() >= pet::rules::kSouvenirCount) std::snprintf(right, rcap, "all found");
      else std::snprintf(right, rcap, "%u dew", pet::rules::kMysteryCost);
      break;
    case RowType::OpenThemes:
      std::snprintf(left, lcap, "Riverbank themes >");
      std::snprintf(right, rcap, "%d/%d", popcount(s.ownedThemes), pet::rules::kThemeCount);
      break;
    case RowType::OpenBeds:
      std::snprintf(left, lcap, "Beds >");
      std::snprintf(right, rcap, "%d/%d", popcount(s.ownedBeds), pet::rules::kBedCount);
      break;
    case RowType::Theme:
      std::snprintf(left, lcap, "%s", pet::themeName(r.id));
      if (s.roomTheme == r.id) std::snprintf(right, rcap, "active");
      else if (s.ownedThemes & (1u << r.id)) std::snprintf(right, rcap, "use");
      else std::snprintf(right, rcap, "%u dew", pet::themeCost(r.id));
      break;
    case RowType::Bed:
      std::snprintf(left, lcap, r.id == 0 ? "%s" : "%s Bed", pet::bedName(r.id));
      if (s.bedStyle == r.id) std::snprintf(right, rcap, "active");
      else if (s.ownedBeds & (1u << r.id)) std::snprintf(right, rcap, "use");
      else std::snprintf(right, rcap, "%u dew", pet::bedCost(r.id));
      break;
    case RowType::Back: std::snprintf(left, lcap, "< Back"); break;
  }
}

const char* midLabel(const AppContext& c, Row r) {
  const auto& s = c.pet->s;
  switch (r.type) {
    case RowType::Back: return "Back";
    case RowType::OpenThemes:
    case RowType::OpenBeds: return "Open";
    case RowType::Theme: return s.roomTheme == r.id ? "OK" : (s.ownedThemes & (1u << r.id)) ? "Use" : "Buy";
    case RowType::Bed: return s.bedStyle == r.id ? "OK" : (s.ownedBeds & (1u << r.id)) ? "Use" : "Buy";
    case RowType::Mystery: return c.pet->souvenirCount() >= pet::rules::kSouvenirCount ? "Done" : "Buy";
    default: return "Buy";
  }
}

void buyMystery(AppContext& c, uint32_t now) {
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

void openList(AppContext& c, int list) {
  c.shopList = list;
  c.shopIdx = 0;
}

void activate(AppContext& c, Row r, uint32_t now) {
  const auto& s = c.pet->s;
  switch (r.type) {
    case RowType::Back:
      if (c.shopList == kListTop) {
        c.scene = Scene::Home;
      } else {  // back to the top list, on the row that opened this one
        int from = c.shopList;
        openList(c, kListTop);
        c.shopIdx = from == kListThemes ? 2 : 3;
      }
      break;
    case RowType::OpenThemes: openList(c, kListThemes); break;
    case RowType::OpenBeds: openList(c, kListBeds); break;
    case RowType::Berry:
      if (c.pet->buyBerry()) {
        showToast(c, "bought River Berry!", now);
        markDirty(true);
      } else {
        showToast(c, s.riverBerry >= pet::rules::kBerryMax ? "pantry full (max 9)" : "not enough dew", now);
      }
      break;
    case RowType::Mystery: buyMystery(c, now); break;
    case RowType::Theme: {
      bool had = (s.ownedThemes & (1u << r.id)) != 0;
      bool ok = c.pet->buyOrSelectTheme(r.id);
      showToast(c, !ok ? "not enough dew" : had ? "theme applied!" : "new theme unlocked!", now);
      if (ok) markDirty(true);
      break;
    }
    case RowType::Bed: {
      bool had = (s.ownedBeds & (1u << r.id)) != 0;
      bool ok = c.pet->buyOrSelectBed(r.id);
      showToast(c, !ok ? "not enough dew" : had ? "bed equipped!" : "new bed unlocked!", now);
      if (ok) markDirty(true);
      break;
    }
  }
}

}  // namespace

void enterShop(AppContext& c) {
  c.shopList = kListTop;
  c.shopIdx = 0;
  c.scene = Scene::Shop;
}

void drawShop(AppContext& c, uint32_t now) {
  std::memset(display::fb, C_STRIP, sizeof(display::fb));
  statusStrip(c);
  static const char* kTitle[3] = {"Dew Shop", "Themes", "Beds"};
  char hdr[28];
  std::snprintf(hdr, sizeof(hdr), "%s  %u dew", kTitle[c.shopList % 3], c.pet->s.dew);
  display::text(80, 15, hdr, C_ACCENT, 1);
  const int n = rowCount(c.shopList);
  if (c.shopIdx >= n) c.shopIdx = 0;
  for (int i = 0; i < n; ++i) {
    int y = kRowY + i * kRowH;
    if (i == c.shopIdx) gfx::fillRect(6, y - 1, 148, 13, C_CELL);
    char left[22], right[14];
    formatRow(c, rowAt(c.shopList, i), left, sizeof(left), right, sizeof(right));
    display::text(10, y + 2, left, i == c.shopIdx ? C_TEXT : C_DIM);
    if (right[0]) display::text(150, y + 2, right, i == c.shopIdx ? C_ACCENT : C_DIM, 2);
  }
  drawToast(c, now);
  softKeys(c, "^", midLabel(c, rowAt(c.shopList, c.shopIdx)), "v");
}

void handleShop(AppContext& c, const Ev& e, uint32_t now) {
  if (e.b == Btn::M && e.k == Kind::Long) {
    c.scene = Scene::Home;
    return;
  }
  if (e.k != Kind::Short && e.k != Kind::Repeat) return;
  const int n = rowCount(c.shopList);
  if (e.b == Btn::L) c.shopIdx = (c.shopIdx + n - 1) % n;
  else if (e.b == Btn::R) c.shopIdx = (c.shopIdx + 1) % n;
  else if (e.b == Btn::M && e.k == Kind::Short) activate(c, rowAt(c.shopList, c.shopIdx), now);
}

}  // namespace app
