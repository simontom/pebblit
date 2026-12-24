// Feature 7: where pets, plates and dishes stand around the leaf, how they glide there, and the lights of the finale.
#include <unity.h>

#include "glow_motif.h"
#include "party_layout.h"
#include "party_suites.h"

namespace {

using namespace pet;

constexpr int kScreenW = 160, kStageTop = 12, kStageBottom = 107;
constexpr int kNameW = kCardNameLen * 6 + 1;  // the widest name plate

void checkPlace(int x, int y, int scale, bool mirrored, const PetPlace& place) {
  TEST_ASSERT_EQUAL_INT(x, place.x);
  TEST_ASSERT_EQUAL_INT(y, place.y);
  TEST_ASSERT_EQUAL_INT(scale, place.scale);
  TEST_ASSERT_EQUAL_INT(mirrored, place.mirrored);
}

void checkPoint(int x, int y, const Point& point) {
  TEST_ASSERT_EQUAL_INT(x, point.x);
  TEST_ASSERT_EQUAL_INT(y, point.y);
}

void checkLeaf(int x, int y, int rx, int ry, const LeafShape& leaf) {
  TEST_ASSERT_EQUAL_INT(x, leaf.x);
  TEST_ASSERT_EQUAL_INT(y, leaf.y);
  TEST_ASSERT_EQUAL_INT(rx, leaf.rx);
  TEST_ASSERT_EQUAL_INT(ry, leaf.ry);
}

void test_the_pets_stand_where_the_spec_puts_them() {
  checkPlace(40, 44, 2, false, ownPlace(1));  // as on Home
  checkPlace(0, 40, 2, false, ownPlace(2));
  checkPlace(80, 40, 2, true, friendPlace(2, 0));
  checkPlace(40, 56, 2, false, ownPlace(3));
  checkPlace(20, 22, 1, false, friendPlace(3, 0));
  checkPlace(100, 22, 1, true, friendPlace(3, 1));
  checkPlace(40, 56, 2, false, ownPlace(4));
  checkPlace(6, 22, 1, false, friendPlace(4, 0));
  checkPlace(60, 22, 1, true, friendPlace(4, 1));
  checkPlace(114, 22, 1, true, friendPlace(4, 2));
}

void test_the_leaf_grows_with_the_table() {
  checkLeaf(80, 96, 46, 10, leafShape(1));
  checkLeaf(80, 96, 46, 10, leafShape(2));
  checkLeaf(80, 53, 58, 8, leafShape(3));
  checkLeaf(80, 53, 68, 8, leafShape(4));
}

void test_a_name_stands_over_its_friend() {
  checkPoint(120, 28, nameSpot(2, 0));
  checkPoint(40, 13, nameSpot(3, 0));
  checkPoint(120, 13, nameSpot(3, 1));
  checkPoint(26, 13, nameSpot(4, 0));
  checkPoint(80, 13, nameSpot(4, 1));
  checkPoint(134, 13, nameSpot(4, 2));
}

void test_the_widest_names_fit_side_by_side() {
  for (int pets = 2; pets <= kPartyMax; ++pets) {
    int right = 0;
    for (int k = 0; k < pets - 1; ++k) {
      const int left = nameSpot(pets, k).x - kNameW / 2;
      TEST_ASSERT_GREATER_OR_EQUAL_INT(right + 1, left - 1);  // 1 px of highlight frame on both sides
      right = left + kNameW;
    }
    TEST_ASSERT_LESS_OR_EQUAL_INT(kScreenW - 1, right);
  }
}

void test_every_plate_and_dish_has_its_place() {
  checkPoint(60, 97, ownPlate(2));
  checkPoint(100, 97, friendPlate(2, 0));
  checkPoint(80, 103, ownPlate(3));
  checkPoint(120, 55, friendPlate(3, 1));
  checkPoint(80, 103, ownPlate(4));
  checkPoint(26, 55, friendPlate(4, 0));
  checkPoint(134, 55, friendPlate(4, 2));
  checkPoint(68, 96, dishSpot(2, 0, 2));
  checkPoint(92, 96, dishSpot(2, 1, 2));
  checkPoint(80, 54, dishSpot(4, 0, 1));
  checkPoint(44, 54, dishSpot(4, 0, 4));
  checkPoint(116, 54, dishSpot(4, 3, 4));
}

void test_the_need_icon_is_beside_the_own_pet_and_covers_nothing() {
  for (int pets = 1; pets <= kPartyMax; ++pets) {
    const Point need = needSpot(pets);
    const PetPlace own = ownPlace(pets);
    const LeafShape leaf = leafShape(pets);
    const int left = need.x - kNeedRadius, right = need.x + kNeedRadius, top = need.y - kNeedRadius,
              bottom = need.y + kNeedRadius;
    TEST_ASSERT_TRUE(left >= 0 && top >= kStageTop && bottom <= kStageBottom);
    TEST_ASSERT_TRUE(right < own.x || bottom < own.y);
    TEST_ASSERT_TRUE(top > leaf.y + leaf.ry || bottom < leaf.y - leaf.ry);
    if (pets > 1) TEST_ASSERT_TRUE(top > nameSpot(pets, 0).y + 10 || right < nameSpot(pets, 0).x - kNameW / 2 - 1);
  }
}

void test_a_table_of_any_size_stays_on_the_screen() {
  for (int pets = -3; pets <= 9; ++pets) {
    for (int k = -3; k <= 9; ++k) {
      const PetPlace who[] = {ownPlace(pets), friendPlace(pets, k)};
      for (const PetPlace& place : who) {
        TEST_ASSERT_TRUE(place.x >= 0 && place.x + kPetW * place.scale <= kScreenW);
        TEST_ASSERT_TRUE(place.y >= kStageTop && place.y + kPetH * place.scale <= kStageBottom + 1);
      }
      const Point dish = dishSpot(pets, k, pets);
      TEST_ASSERT_TRUE(dish.x >= 40 && dish.x <= 120);
    }
  }
}

void test_a_glide_takes_400_ms_and_never_jumps() {
  Glide glide;
  glide.to(1000, {120, 90});
  checkPoint(0, 0, glide.offset(1000));  // the first place is taken at once
  glide.to(1062, {40, 48});
  checkPoint(80, 42, glide.offset(1062));
  checkPoint(40, 21, glide.offset(1262));
  checkPoint(0, 0, glide.offset(1462));
  int last = 80;
  for (uint32_t now = 1062; now <= 1500; now += 10) {
    glide.to(now, {40, 48});  // every frame, as the scene does it
    const int left = glide.offset(now).x;
    TEST_ASSERT_TRUE(left <= last && last - left <= 4);
    last = left;
  }
}

// The leaf goes straight up when a third pet comes.
void test_a_glide_can_go_in_one_direction_only() {
  Glide up, aside;
  up.to(1000, {80, 96});
  up.to(1100, {80, 53});
  aside.to(1000, {80, 96});
  aside.to(1100, {90, 96});
  checkPoint(0, 43, up.offset(1100));
  checkPoint(-10, 0, aside.offset(1100));
}

void test_the_first_place_is_taken_at_once_when_the_clock_has_just_begun() {
  Glide glide;
  glide.to(100, {120, 90});
  checkPoint(0, 0, glide.offset(100));
}

void test_a_new_goal_on_the_way_starts_from_where_it_is() {
  Glide glide;
  glide.to(1000, {0, 0});
  glide.to(1062, {100, 40});
  glide.to(1262, {0, 50});  // half way, at (50, 20)
  checkPoint(50, -30, glide.offset(1262));
  checkPoint(0, 0, glide.offset(1662));
}

void test_a_glide_across_the_clock_wrap() {
  Glide glide;
  glide.to(0xFFFFFF00u, {0, 0});
  glide.to(0xFFFFFF9Cu, {100, 0});  // 100 ms before the wrap
  checkPoint(-50, 0, glide.offset(100));
  checkPoint(0, 0, glide.offset(300));
}

void test_what_was_not_drawn_for_a_while_does_not_glide() {
  Glide glide;
  glide.to(1000, {0, 0});
  glide.to(1000 + kGlideForgetMs + 1, {100, 0});
  checkPoint(0, 0, glide.offset(1000 + kGlideForgetMs + 1));
  for (uint32_t now = 10000; now < 3000000000u; now += 100000000u) {  // weeks later
    glide.to(now, {int(now % 7), 0});
    checkPoint(0, 0, glide.offset(now));
  }
}

void test_each_light_belongs_to_a_member_in_turn() {
  const int kFour[kLights][2] = {{0, 0}, {1, 0}, {2, 0}, {3, 0}, {0, 1}, {1, 1}};
  for (int light = 0; light < kLights; ++light) {
    TEST_ASSERT_EQUAL_INT(kFour[light][0], lightSource(light, 4).member);
    TEST_ASSERT_EQUAL_INT(kFour[light][1], lightSource(light, 4).step);
  }
  TEST_ASSERT_EQUAL_INT(1, lightSource(5, 2).member);
  TEST_ASSERT_EQUAL_INT(2, lightSource(5, 2).step);
  TEST_ASSERT_EQUAL_INT(0, lightSource(5, 1).step);  // the motif has five steps and begins again
  for (int light = -2; light < kLights + 2; ++light) {
    for (int pets = -1; pets <= 9; ++pets) {
      const LightSource from = lightSource(light, pets);
      TEST_ASSERT_TRUE(from.member >= 0 && from.member < kPartyMax && from.member < (pets < 1 ? 1 : pets));
      TEST_ASSERT_TRUE(from.step >= 0 && from.step < kMotifSteps);
    }
  }
}

void test_the_lights_rise_as_an_arch_and_do_it_twice() {
  const int kArch[kLights] = {64, 52, 44, 44, 52, 64};
  for (int light = 0; light < kLights; ++light) {
    checkPoint(45 + 14 * light, kArch[light], lightSpot(light, 0));
    checkPoint(45 + 14 * light, kArch[light] - 10, lightSpot(light, 10 * kLightStepMs));
    TEST_ASSERT_LESS_THAN_INT(kStageTop - 3, lightSpot(light, kLightFlightMs - 1).y);  // all of it is out of sight
    checkPoint(45 + 14 * light, kArch[light], lightSpot(light, kLightFlightMs));
  }
  TEST_ASSERT_EQUAL_UINT32(8000, 2 * kLightFlightMs);  // the whole course
}

constexpr Pet::MotifStep kMotif[kMotifSteps] = {{0, 2}, {1, 3}, {2, 4}, {3, 5}, {0, 2}};

void checkGlow(bool on, uint8_t colour, bool dip, uint32_t ms) {
  const MotifGlow glow = motifAt(kMotif, ms);
  TEST_ASSERT_EQUAL_MESSAGE(on, glow.on, "on");
  TEST_ASSERT_EQUAL_UINT8(colour, glow.colour);
  TEST_ASSERT_EQUAL_MESSAGE(dip, glow.dip, "dip");
}

void test_the_glow_motif_plays_its_five_steps_once() {
  checkGlow(true, 0, false, 0);
  checkGlow(true, 0, false, 139);
  checkGlow(true, 0, true, 140);  // a short dip parts the steps
  checkGlow(true, 1, false, 200);
  checkGlow(true, 2, false, 500);
  checkGlow(true, 3, false, 900);
  checkGlow(true, 0, false, 1400);
  checkGlow(true, 0, true, 1599);
  checkGlow(false, 0, false, 1600);
  checkGlow(false, 0, false, 0xFFFFFFFFu);
}

}  // namespace

void run_layout_tests() {
  UnitySetTestFile(__FILE__);
  RUN_TEST(test_the_pets_stand_where_the_spec_puts_them);
  RUN_TEST(test_the_leaf_grows_with_the_table);
  RUN_TEST(test_a_name_stands_over_its_friend);
  RUN_TEST(test_the_widest_names_fit_side_by_side);
  RUN_TEST(test_every_plate_and_dish_has_its_place);
  RUN_TEST(test_the_need_icon_is_beside_the_own_pet_and_covers_nothing);
  RUN_TEST(test_a_table_of_any_size_stays_on_the_screen);
  RUN_TEST(test_a_glide_takes_400_ms_and_never_jumps);
  RUN_TEST(test_a_glide_can_go_in_one_direction_only);
  RUN_TEST(test_the_first_place_is_taken_at_once_when_the_clock_has_just_begun);
  RUN_TEST(test_a_new_goal_on_the_way_starts_from_where_it_is);
  RUN_TEST(test_a_glide_across_the_clock_wrap);
  RUN_TEST(test_what_was_not_drawn_for_a_while_does_not_glide);
  RUN_TEST(test_each_light_belongs_to_a_member_in_turn);
  RUN_TEST(test_the_lights_rise_as_an_arch_and_do_it_twice);
  RUN_TEST(test_the_glow_motif_plays_its_five_steps_once);
}
