// Feature 7: what a supper tells the player and what moves: serves, thank-yous, and what the river does.
#include "../pet_test_helpers.h"
#include "party_suites.h"
#include "theatre.h"

namespace {

using namespace pet;
using namespace bench;

// Mostly I host on seat 0; FERN sits on 1, PIP on 2, OLGA on 3.
void test_a_serve_is_told_and_then_how_it_tastes() {
  Theatre t;
  t.begin({kFern, kPip});
  t.reach(Course::Serve);
  t.serves(kFern, 2, Dish::Cracker);  // crackers are what they all like best
  t.expectLine("FERN feeds PIP!");
  TEST_ASSERT_EQUAL_UINT32(t.now, t.show.of(2).chewAt);
  TEST_ASSERT_EQUAL_UINT32(t.now, t.show.of(2).hopAt);
  TEST_ASSERT_EQUAL_UINT32(0, t.show.of(2).sparkleAt);
  t.go(1000);
  t.expectLine("PIP: a favourite!");
  t.go(1000);
  TEST_ASSERT_FALSE(t.show.telling(t.now));
}

// On my own screen a pet without a name is `Pebblit`, as on Home. To the others it is `a friend`.
void test_my_pet_without_a_name_is_no_stranger() {
  PartyCard unnamed = cardOf(kMe);
  unnamed.name[0] = '\0';
  unnamed.stage = Stage::Brightstone;  // its form is too long for a name
  for (const bool fed : {true, false}) {
    Theatre t;
    t.begin({kFern});
    t.party.setCard(unnamed);
    t.reach(Course::Serve);
    TEST_ASSERT_TRUE(t.supper.serve(t.now, 1));
    t.go(10);
    t.expectLine("Pebblit feeds FERN!");
    if (fed) {
      t.serves(kFern, 0, Dish::Berry);
      t.expectLine("FERN feeds Pebblit!");
      t.go(1000);
      t.expectLine("Pebblit: ooh, a berry!");
    }
    t.reach(Course::Thanks);
    if (fed) TEST_ASSERT_FALSE(t.show.telling(t.now));
    else t.expectLine("the river serves Pebblit");
  }
}

// The board of the host does not know yet what I do. I see it at once, and each time.
void test_what_i_do_is_seen_at_once() {
  Theatre t;
  t.visit(supperOf(tableOf({kFern, kMe, kPip}), Course::Bring));
  TEST_ASSERT_TRUE(t.supper.bring(t.now, Dish::Raindrop));
  t.fernSays(Course::Serve, 12000);
  t.go(10);
  for (int serve = 0; serve < 2; ++serve) {
    TEST_ASSERT_TRUE(t.supper.serve(t.now, 0));
    t.go(10);
    TEST_ASSERT_EQUAL_UINT32(t.now, t.show.of(0).chewAt);
    t.expectLine("MOSS feeds FERN!");
    t.go(1500);
    TEST_ASSERT_FALSE(t.show.telling(t.now));
  }
  t.fernSays(Course::Thanks, 10000);
  t.go(10);
  TEST_ASSERT_TRUE(t.supper.thank(t.now, ThankYou::Hop));
  t.go(10);
  TEST_ASSERT_EQUAL_UINT32(t.now, t.show.of(1).hopAt);
}

// I sit down late. FERN has served PIP three times and has said thank you.
void test_what_was_done_before_i_came_is_no_news() {
  Theatre t;
  TableFrame fern = supperOf(tableOf({kFern, kMe, kPip}), Course::Thanks);
  PartyLive& live = fern.seats[0].live;
  live.servedMask = 0b100;
  live.setServes(3);
  live.setServedSeat(2);
  live.setThanks(ThankYou::Splash);
  t.visit(fern);
  t.go(500);
  TEST_ASSERT_EQUAL_UINT32(0, t.show.of(2).chewAt);
  TEST_ASSERT_EQUAL_UINT32(0, t.show.of(0).splashAt);
}

// OLGA gets the seat of PIP. She served somebody at her last supper, and he never did.
void test_a_new_pet_brings_no_old_serves() {
  Theatre t;
  t.visit(supperOf(tableOf({kFern, kMe, kPip}), Course::Hello));
  t.go(10);
  SeatRecord olga = recordOf(kOlga);
  olga.live.supper = 1;
  olga.live.setServes(3);
  olga.live.setServedSeat(1);
  t.fern.seats[2] = olga;
  t.fernSays(Course::Hello, 3000);
  t.go(10);
  TEST_ASSERT_EQUAL_UINT32(0, t.show.of(1).chewAt);
  TEST_ASSERT_FALSE(t.show.telling(t.now));
}

// PIP came too late. What his board says about serves and thanks belongs to another supper.
void test_whoever_watches_does_nothing() {
  Theatre t;
  TableFrame fern = supperOf(tableOf({kFern, kMe, kPip}), Course::Serve);
  fern.seats[2].live.supper = 0;
  t.visit(fern);
  t.go(10);
  t.fern.seats[2].live.servedMask = 0b001;
  t.fern.seats[2].live.setServes(1);
  t.fern.seats[2].live.setThanks(ThankYou::Splash);
  t.fernSays(Course::Serve, 9000);
  t.go(10);
  TEST_ASSERT_EQUAL_UINT32(0, t.show.of(0).chewAt);
  TEST_ASSERT_EQUAL_UINT32(0, t.show.of(2).splashAt);
  TEST_ASSERT_FALSE(t.show.telling(t.now));
}

// FERN serves PIP and he goes, and I hear of both in the same frame.
void test_a_serve_for_a_pet_that_is_gone() {
  Theatre t;
  t.visit(supperOf(tableOf({kFern, kMe, kPip}), Course::Serve));
  t.go(10);
  t.fern.seats[0].live.servedMask = 0b100;
  t.fern.seats[0].live.setServes(1);
  t.fern.seats[0].live.setServedSeat(2);
  t.fern.seats[2] = {};
  t.fernSays(Course::Serve, 9000);
  t.go(10);
  TEST_ASSERT_FALSE(t.show.telling(t.now));
}

// A new host knows only what it heard last, until the friend itself has spoken to it.
void test_an_older_copy_serves_and_thanks_nobody_again() {
  Theatre t;
  t.begin({kFern, kPip});
  t.reach(Course::Serve);
  t.go(500);
  const SeatFrame before = t.friends[kFern];
  for (int serve = 0; serve < 10; ++serve) t.serves(kFern, 0, Dish::Berry);
  const uint32_t served = t.show.of(0).chewAt;
  TEST_ASSERT_EQUAL_UINT32(t.now, served);
  const SeatFrame after = t.friends[kFern];
  const auto says = [&t](const SeatFrame& copy) {  // and nothing newer: the bench lets her repeat it
    t.friends[kFern] = copy;
    t.hear(kFern, copy);
    t.go(10);
  };
  says(before);
  TEST_ASSERT_EQUAL_UINT8(0, t.at(1).live.serves());
  says(after);
  TEST_ASSERT_EQUAL_UINT32(served, t.show.of(0).chewAt);

  t.reach(Course::Thanks);
  const SeatFrame quiet = t.friends[kFern];
  t.liveOf(kFern).setThanks(ThankYou::Splash);
  t.hear(kFern, t.friends[kFern]);
  t.go(10);
  const uint32_t thanked = t.show.of(1).splashAt;
  TEST_ASSERT_EQUAL_UINT32(t.now, thanked);
  const SeatFrame thankful = t.friends[kFern];
  says(quiet);
  TEST_ASSERT_TRUE(t.at(1).live.thanks() == ThankYou::None);
  says(thankful);
  TEST_ASSERT_EQUAL_UINT32(thanked, t.show.of(1).splashAt);
}

void test_a_berry_sparkles() {
  Theatre t;
  t.begin({kFern, kPip});
  t.reach(Course::Serve);
  t.serves(kFern, 2, Dish::Berry);
  TEST_ASSERT_EQUAL_UINT32(t.now, t.show.of(2).sparkleAt);
  TEST_ASSERT_EQUAL_UINT32(0, t.show.of(1).sparkleAt);
  TEST_ASSERT_NOT_EQUAL(t.now, t.show.of(2).hopAt);
  t.go(1000);
  t.expectLine("PIP: ooh, a berry!");
}

void test_a_dish_that_is_no_favourite_gets_no_second_line() {
  Theatre t;
  t.begin({kFern, kPip});
  t.reach(Course::Serve);
  t.serves(kFern, 2, Dish::Raindrop);
  const uint32_t hopped = t.show.of(2).hopAt;
  TEST_ASSERT_NOT_EQUAL(t.now, hopped);
  TEST_ASSERT_EQUAL_UINT32(0, t.show.of(2).sparkleAt);
  t.go(1010);
  TEST_ASSERT_FALSE(t.show.telling(t.now));
}

void test_some_like_raindrops_best() {
  Theatre t;
  t.begin({kFern, kPip});
  for (uint8_t board : {kFern, kPip}) t.friends[board].card.favourite = Food::Raindrop;
  t.reach(Course::Serve);
  t.serves(kFern, 2, Dish::Raindrop);
  TEST_ASSERT_EQUAL_UINT32(t.now, t.show.of(2).hopAt);
  t.go(1000);
  t.expectLine("PIP: a favourite!");
  t.serves(kPip, 1, Dish::Cracker);
  t.go(1000);
  TEST_ASSERT_FALSE(t.show.telling(t.now));
}

void test_the_newest_serve_is_told() {
  Theatre t;
  t.begin({kFern, kPip});
  t.reach(Course::Serve);
  t.serves(kFern, 2, Dish::Cracker);
  t.serves(kPip, 1, Dish::Cracker);
  t.expectLine("PIP feeds FERN!");
}

void test_the_same_two_are_told_once_but_seen_every_time() {
  Theatre t;
  t.begin({kFern, kPip});
  t.reach(Course::Serve);
  t.serves(kFern, 2, Dish::Raindrop);
  t.go(1500);
  t.serves(kFern, 2, Dish::Raindrop);
  TEST_ASSERT_FALSE(t.show.telling(t.now));
  TEST_ASSERT_EQUAL_UINT32(t.now, t.show.of(2).chewAt);
  t.serves(kFern, 0, Dish::Raindrop);
  t.go(1500);
  t.serves(kFern, 0, Dish::Raindrop);  // but it is my own plate
  t.expectLine("FERN feeds MOSS!");
}

// A friend counts its serves up to 31, and then from 0 on.
void test_every_serve_is_seen_also_when_the_count_starts_again() {
  Theatre t;
  t.begin({kFern});
  t.reach(Course::Serve);
  for (int serve = 1; serve <= 40; ++serve) {
    t.serves(kFern, 0, Dish::Cracker);
    TEST_ASSERT_EQUAL_UINT32(t.now, t.show.of(0).chewAt);
  }
}

void test_tea_for_a_sick_friend() {
  for (const Dish dish : {Dish::Cracker, Dish::Berry}) {
    Theatre t;
    t.begin({kFern, kPip});
    t.friends[kPip].card.sick = true;
    t.reach(Course::Serve);
    t.serves(kFern, 2, dish);
    TEST_ASSERT_NOT_EQUAL(t.now, t.show.of(2).hopAt);  // it is tea, and neither its favourite nor a berry
    TEST_ASSERT_EQUAL_UINT32(0, t.show.of(2).sparkleAt);
    t.go(1000);
    t.expectLine("tea for PIP");
  }
}

void test_the_river_serves_whoever_was_forgotten() {
  Theatre t;
  t.begin({kFern, kPip});
  t.reach(Course::Serve);
  TEST_ASSERT_TRUE(t.supper.serve(t.now, 2));
  t.serves(kFern, 2, Dish::Raindrop);
  t.serves(kPip, 1, Dish::Cracker);
  t.reach(Course::Thanks);
  t.expectLine("the river serves MOSS");
  TEST_ASSERT_EQUAL_UINT32(t.show.courseAt(), t.show.of(0).chewAt);
  TEST_ASSERT_EQUAL_UINT32(t.show.courseAt(), t.show.of(0).sparkleAt);
  t.go(1000);
  TEST_ASSERT_FALSE(t.show.telling(t.now));  // that FERN liked hers is old
}

// FERN and PIP have served each other before I look: when I come late, and when PIP's seat was gone for a moment.
void test_the_river_serves_nobody_that_a_friend_has_served() {
  for (int look = 0; look < 3; ++look) {
    Theatre t;
    TableFrame fern = supperOf(tableOf({kFern, kPip, kMe}), look == 0 ? Course::Thanks : Course::Serve);
    fern.seats[0].live.servedMask = 0b010;
    fern.seats[1].live.servedMask = 0b001;
    t.visit(fern);
    t.go(10);
    if (look == 2) {
      t.fern.seats[1] = {};
      t.fernSays(Course::Serve, 9000);
      t.go(10);
      t.fern.seats[1] = fern.seats[1];
      t.fernSays(Course::Serve, 8900);
      t.go(10);
    }
    t.fernSays(Course::Thanks, 9000);
    t.go(10);
    TEST_ASSERT_TRUE(t.show.course() == Course::Thanks);
    TEST_ASSERT_FALSE_MESSAGE(t.show.telling(t.now), "somebody has served all of them");
    for (uint8_t seat : {0, 1}) TEST_ASSERT_EQUAL_UINT32(0, t.show.of(seat).chewAt);
  }
}

void test_the_words_of_a_course_end_with_it() {
  Theatre t;
  t.begin({kFern});
  t.reach(Course::Serve);
  t.go(4000);
  t.serves(kFern, 0, Dish::Cracker);
  TEST_ASSERT_TRUE(t.supper.serve(t.now, 1));
  t.reach(Course::Thanks);
  TEST_ASSERT_FALSE(t.show.telling(t.now));
}

void test_pets_hop_at_hello_and_show_their_thanks() {
  Theatre t;
  t.begin({kFern, kPip, kOlga});
  for (uint8_t seat = 0; seat < kPartyMax; ++seat) TEST_ASSERT_EQUAL_UINT32(t.now, t.show.of(seat).hopAt);
  t.reach(Course::Bring);
  TEST_ASSERT_NOT_EQUAL(t.now, t.show.of(0).hopAt);  // once
  t.reach(Course::Thanks);
  t.liveOf(kFern).setThanks(ThankYou::Splash);
  t.liveOf(kPip).setThanks(ThankYou::Glow);
  t.go(400);
  TEST_ASSERT_TRUE(t.supper.thank(t.now, ThankYou::Hop));
  t.go(10);
  TEST_ASSERT_EQUAL_UINT32(t.now, t.show.of(0).hopAt);
  TEST_ASSERT_TRUE(t.show.of(1).splashAt >= t.show.courseAt() && t.show.of(1).glowAt == 0);
  TEST_ASSERT_TRUE(t.show.of(2).glowAt >= t.show.courseAt() && t.show.of(2).splashAt == 0);
}

// I sit down in Hello, so I hear of the supper and of the pets at once.
void test_whoever_comes_in_hello_sees_the_hops() {
  Theatre t;
  t.visit(supperOf(tableOf({kFern, kMe, kPip}), Course::Hello));
  t.go(10);
  for (uint8_t seat : {0, 1, 2}) TEST_ASSERT_EQUAL_UINT32(t.now, t.show.of(seat).hopAt);
}

// A board hears that the supper begins, and only then that a friend eats along: that is still the same pet.
void test_the_hop_of_hello_goes_on() {
  Theatre t;
  t.visit(tableOf({kFern, kMe, kPip}));
  t.go(10);
  t.fern.supper = 1;
  t.fernSays(Course::Hello, 4000);
  t.go(10);
  const uint32_t hopped = t.now;
  TEST_ASSERT_EQUAL_UINT32(hopped, t.show.of(2).hopAt);
  t.fern.seats[0].live.supper = t.fern.seats[2].live.supper = 1;
  t.fernSays(Course::Hello, 3900);
  t.go(10);
  for (uint8_t seat : {0, 2}) TEST_ASSERT_EQUAL_UINT32(hopped, t.show.of(seat).hopAt);
}

// PIP glows as a thank-you and goes home. In the next table that I hear, OLGA has his seat. FERN's splash goes on.
void test_a_new_pet_does_not_go_on_with_the_moves_of_the_last_one() {
  Theatre t;
  t.visit(supperOf(tableOf({kFern, kMe, kPip}), Course::Thanks));
  t.go(10);
  t.fern.seats[2].live.setThanks(ThankYou::Glow);
  t.fern.seats[0].live.setThanks(ThankYou::Splash);
  t.fernSays(Course::Thanks, 9000);
  t.go(10);
  const uint32_t thanked = t.now;
  TEST_ASSERT_EQUAL_UINT32(thanked, t.show.of(2).glowAt);
  t.fern.seats[2] = recordOf(kOlga);
  t.fernSays(Course::Thanks, 8500);
  t.go(10);
  TEST_ASSERT_EQUAL_UINT32(0, t.show.of(2).glowAt);
  TEST_ASSERT_EQUAL_UINT32(thanked, t.show.of(0).splashAt);
}

// millis() is 0 again after 49.7 days, and 0 means "not yet". What begins in that millisecond has begun too.
void test_what_begins_at_0_ms_is_shown_too() {
  Theatre t;
  t.invite({kFern, kPip});
  const auto atZero = [&t] { t.show.step(0, t.party, t.supper); };
  atZero();
  TEST_ASSERT_TRUE(t.supper.start(t.now));
  atZero();
  TEST_ASSERT_NOT_EQUAL(0, t.show.courseAt());
  TEST_ASSERT_NOT_EQUAL(0, t.show.of(1).hopAt);
  t.reach(Course::Serve);
  t.liveOf(kFern).setBrought(Dish::Berry);
  t.liveOf(kFern).servedMask = 0b100;
  t.hear(kFern, t.friends[kFern]);
  atZero();
  TEST_ASSERT_NOT_EQUAL(0, t.show.of(2).chewAt);
  TEST_ASSERT_NOT_EQUAL(0, t.show.of(2).sparkleAt);
  t.reach(Course::Thanks);
  t.liveOf(kFern).setThanks(ThankYou::Splash);
  t.hear(kFern, t.friends[kFern]);
  atZero();
  TEST_ASSERT_NOT_EQUAL(0, t.show.of(1).splashAt);
}

}  // namespace

void run_supper_told_tests() {
  UnitySetTestFile(__FILE__);
  RUN_TEST(test_a_serve_is_told_and_then_how_it_tastes);
  RUN_TEST(test_my_pet_without_a_name_is_no_stranger);
  RUN_TEST(test_what_i_do_is_seen_at_once);
  RUN_TEST(test_what_was_done_before_i_came_is_no_news);
  RUN_TEST(test_a_new_pet_brings_no_old_serves);
  RUN_TEST(test_whoever_watches_does_nothing);
  RUN_TEST(test_a_serve_for_a_pet_that_is_gone);
  RUN_TEST(test_an_older_copy_serves_and_thanks_nobody_again);
  RUN_TEST(test_a_berry_sparkles);
  RUN_TEST(test_a_dish_that_is_no_favourite_gets_no_second_line);
  RUN_TEST(test_some_like_raindrops_best);
  RUN_TEST(test_the_newest_serve_is_told);
  RUN_TEST(test_the_same_two_are_told_once_but_seen_every_time);
  RUN_TEST(test_every_serve_is_seen_also_when_the_count_starts_again);
  RUN_TEST(test_tea_for_a_sick_friend);
  RUN_TEST(test_the_river_serves_whoever_was_forgotten);
  RUN_TEST(test_the_river_serves_nobody_that_a_friend_has_served);
  RUN_TEST(test_the_words_of_a_course_end_with_it);
  RUN_TEST(test_pets_hop_at_hello_and_show_their_thanks);
  RUN_TEST(test_whoever_comes_in_hello_sees_the_hops);
  RUN_TEST(test_the_hop_of_hello_goes_on);
  RUN_TEST(test_a_new_pet_does_not_go_on_with_the_moves_of_the_last_one);
  RUN_TEST(test_what_begins_at_0_ms_is_shown_too);
}
