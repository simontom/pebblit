// Feature 7: what a pet does at a supper, by a key or by itself, and who fed whom. Exact rules on one board.
#include <unity.h>

#include "party_suites.h"
#include "supper_bench.h"

namespace {

using namespace bench;

constexpr uint8_t bit(uint8_t seat) { return uint8_t(1u << seat); }

void expectPlate(const Dinner& d, uint8_t seat, Dish dish, bool withTea = false) {
  bool tea = !withTea;
  TEST_ASSERT_EQUAL_UINT8(uint8_t(dish), uint8_t(d.supper.plateOf(seat, tea)));
  TEST_ASSERT_EQUAL(withTea, tea);
}

// --- the keys

void test_one_dish_and_one_thank_you() {
  Dinner d;
  d.invite({kFern});
  const PartyLive& mine = d.party.live();
  TEST_ASSERT_FALSE(d.supper.bring(d.now, Dish::Cracker));
  d.supper.start(d.now);
  d.go(100);
  TEST_ASSERT_FALSE(d.supper.bring(d.now, Dish::Cracker));
  d.reach(Course::Bring);
  TEST_ASSERT_FALSE(d.supper.bring(d.now, Dish::None));
  TEST_ASSERT_TRUE(d.supper.bring(d.now, Dish::Raindrop));
  TEST_ASSERT_FALSE(d.supper.bring(d.now, Dish::Berry));
  TEST_ASSERT_TRUE(mine.brought() == Dish::Raindrop);
  d.go(70);  // the others see it at once
  TEST_ASSERT_TRUE(d.table.seats[0].live.brought() == Dish::Raindrop);
  TEST_ASSERT_FALSE(d.supper.thank(d.now, ThankYou::Hop));
  d.reach(Course::Look);
  TEST_ASSERT_FALSE(d.supper.bring(d.now, Dish::Berry));
  d.reach(Course::Thanks);
  TEST_ASSERT_FALSE(d.supper.thank(d.now, ThankYou::None));
  TEST_ASSERT_TRUE(d.supper.thank(d.now, ThankYou::Splash));
  TEST_ASSERT_FALSE(d.supper.thank(d.now, ThankYou::Hop));
  d.go(70);
  TEST_ASSERT_TRUE(d.table.seats[0].live.thanks() == ThankYou::Splash);
  d.reach(Course::Finale);
  TEST_ASSERT_FALSE(d.supper.thank(d.now, ThankYou::Hop));
}

void test_one_serve_in_900_ms_and_never_myself() {
  Dinner d;
  d.watches[kPip] = true;
  d.invite({kFern, kPip, kOlga});
  const PartyLive& mine = d.party.live();
  d.supper.start(d.now);
  d.reach(Course::Look);
  TEST_ASSERT_FALSE(d.supper.serve(d.now, 1));
  d.reach(Course::Serve);
  TEST_ASSERT_FALSE(d.supper.serve(d.now, 0));  // that is me
  TEST_ASSERT_FALSE(d.supper.serve(d.now, 2));  // came too late and only watches
  TEST_ASSERT_FALSE(d.supper.serve(d.now, kPartyMax));
  TEST_ASSERT_FALSE(d.supper.serve(d.now, kNoSeat));
  TEST_ASSERT_TRUE(d.supper.serve(d.now, 1));
  TEST_ASSERT_EQUAL_UINT8(1, mine.serves());
  TEST_ASSERT_EQUAL_UINT8(1, mine.servedSeat());
  d.go(70);
  TEST_ASSERT_EQUAL_HEX8(bit(1), d.table.seats[0].live.servedMask);
  d.go(820);
  TEST_ASSERT_FALSE(d.supper.serve(d.now, 3));
  d.go(10);
  TEST_ASSERT_TRUE(d.supper.serve(d.now, 3));
  d.go(900);
  TEST_ASSERT_TRUE(d.supper.serve(d.now, 1));  // a second helping
  TEST_ASSERT_EQUAL_UINT8(3, mine.serves());
  TEST_ASSERT_EQUAL_UINT8(1, mine.servedSeat());
  TEST_ASSERT_EQUAL_HEX8(bit(1) | bit(3), mine.servedMask);
}

void test_who_only_watches_presses_in_vain() {
  Dinner d;
  d.visit(supperOf(tableOf({kFern, kMe}), Course::Bring));
  TEST_ASSERT_TRUE(d.supper.bring(d.now, Dish::Berry));
  d.fern.supper = d.fern.seats[0].live.supper = 2;  // I heard nothing of the beginning of this one
  d.fernSays(Course::Serve, 12000);
  TEST_ASSERT_FALSE(d.supper.serve(d.now, 0));
  d.fernSays(Course::Thanks, 10000);
  TEST_ASSERT_FALSE(d.supper.thank(d.now, ThankYou::Hop));
  TEST_ASSERT_TRUE(d.party.live().thanks() == ThankYou::None);

  Dinner standing;  // without a seat
  standing.visit(tableOf({kFern, kMe, kPip}));
  standing.fern = supperOf(tableOf({kFern, kPip}), Course::Bring);
  standing.fernSays(Course::Bring, 12000);
  TEST_ASSERT_TRUE(standing.party.state() == PartyState::Rejoining);
  TEST_ASSERT_FALSE(standing.supper.bring(standing.now, Dish::Berry));
}

// I missed Look, and press Serve before the next step has brought my dish.
void test_nobody_serves_an_empty_dish() {
  Dinner d;
  d.visit(supperOf(tableOf({kFern, kMe}), Course::Bring));
  d.fern.course = Course::Serve;
  d.hear(kFern, d.fern);
  TEST_ASSERT_FALSE(d.supper.serve(d.now, 0));
  d.go(10);
  TEST_ASSERT_TRUE(d.supper.serve(d.now, 0));
}

void test_the_highlight_goes_round_the_table() {
  Dinner d;
  d.visit(supperOf(tableOf({kFern, kPip, kMe, kOlga}), Course::Look));  // FERN 0, PIP 1, I 2, OLGA 3
  d.fernSays(Course::Serve, 20000);
  TEST_ASSERT_EQUAL_UINT8(3, d.supper.nextUnserved(2));
  TEST_ASSERT_EQUAL_UINT8(0, d.supper.nextUnserved(3));
  TEST_ASSERT_EQUAL_UINT8(1, d.supper.nextUnserved(0));
  TEST_ASSERT_EQUAL_UINT8(3, d.supper.nextUnserved(1));  // over me
  TEST_ASSERT_EQUAL_UINT8(0, d.supper.nextUnserved(kNoSeat));
  TEST_ASSERT_TRUE(d.supper.serve(d.now, 3));
  TEST_ASSERT_EQUAL_UINT8(0, d.supper.nextUnserved(1));  // knows it in the same loop
  d.fern.seats[0].live.servedMask = bit(1);              // FERN feeds PIP
  d.fernSays(Course::Serve, 19000);
  TEST_ASSERT_EQUAL_UINT8(0, d.supper.nextUnserved(0));  // the last one is where it stands
  d.fern.seats[3].live.servedMask = bit(0);
  d.fernSays(Course::Serve, 18000);
  TEST_ASSERT_EQUAL_UINT8(kNoSeat, d.supper.nextUnserved(0));
  d.fern.seats[3] = {};  // OLGA goes, and her plate with her
  d.fernSays(Course::Serve, 17000);
  TEST_ASSERT_EQUAL_UINT8(kNoSeat, d.supper.nextUnserved(0));

  Dinner mist;  // nobody serves into the mist
  TableFrame t = supperOf(tableOf({kFern, kMe, kPip}), Course::Look);
  t.seats[2].state = SeatState::Away;
  mist.visit(t);
  mist.fernSays(Course::Serve, 18000);
  TEST_ASSERT_EQUAL_UINT8(0, mist.supper.nextUnserved(1));
  TEST_ASSERT_FALSE(mist.supper.serve(mist.now, 2));
}

// --- without a press

void test_after_7_s_the_pet_acts_as_it_likes() {
  Dinner d;
  PartyCard card = cardOf(kMe);
  card.favourite = Food::Raindrop;
  d.party.setCard(card);
  const PartyLive& mine = d.party.live();
  TableFrame t = supperOf(tableOf({kFern, kPip, kMe, kOlga}), Course::Hello);
  t.seats[2].card = card;
  d.visit(t);
  d.fernSays(Course::Bring, 12000);
  d.go(6990);
  TEST_ASSERT_TRUE(mine.brought() == Dish::None);
  d.go(10);
  TEST_ASSERT_TRUE(mine.brought() == Dish::Raindrop);
  d.fernSays(Course::Serve, 24000);
  d.go(6990);
  TEST_ASSERT_EQUAL_HEX8(0, mine.servedMask);
  d.go(10);
  TEST_ASSERT_EQUAL_HEX8(bit(3), mine.servedMask);  // its neighbour
  d.go(6990);
  TEST_ASSERT_EQUAL_HEX8(bit(3), mine.servedMask);
  d.go(10);
  TEST_ASSERT_EQUAL_HEX8(bit(3) | bit(0), mine.servedMask);  // somebody still has nothing
  d.fernSays(Course::Thanks, 10000);
  d.go(6990);
  TEST_ASSERT_TRUE(mine.thanks() == ThankYou::None);
  d.go(10);
  TEST_ASSERT_TRUE(mine.thanks() == ThankYou::Glow);
}

void test_every_press_gives_me_7_s_more() {
  Dinner d;
  const PartyLive& mine = d.party.live();
  d.visit(supperOf(tableOf({kFern, kPip, kMe, kOlga}), Course::Bring));
  d.go(6000);
  d.supper.pressed(d.now);  // moves something, but decides nothing
  d.go(6990);
  TEST_ASSERT_TRUE(mine.brought() == Dish::None);
  d.fernSays(Course::Look, 2500);  // time is up: it takes its favourite along
  TEST_ASSERT_TRUE(mine.brought() == Dish::Cracker);
  d.fernSays(Course::Serve, 24000);
  d.go(5000);
  TEST_ASSERT_TRUE(d.supper.serve(d.now, 0));
  d.go(6990);
  TEST_ASSERT_EQUAL_HEX8(bit(0), mine.servedMask);
  d.go(10);
  TEST_ASSERT_EQUAL_HEX8(bit(0) | bit(3), mine.servedMask);
}

// --- plates

void test_a_plate_shows_the_first_dish_it_got() {
  Dinner d;
  TableFrame t = supperOf(tableOf({kFern, kPip, kMe, kOlga}), Course::Look);
  t.seats[0].live.setBrought(Dish::Berry);
  t.seats[1].live.setBrought(Dish::Raindrop);
  d.visit(t);
  d.fernSays(Course::Serve, 20000);
  for (uint8_t i = 0; i < kPartyMax; ++i) expectPlate(d, i, Dish::None);
  d.fern.seats[1].live.servedMask = bit(3);  // PIP first, then FERN and I
  d.fernSays(Course::Serve, 19000);
  expectPlate(d, 3, Dish::Raindrop);
  d.fern.seats[0].live.servedMask = bit(3) | bit(2);
  d.fernSays(Course::Serve, 18000);
  TEST_ASSERT_TRUE(d.supper.serve(d.now, 3));
  d.go(10);
  expectPlate(d, 3, Dish::Raindrop);
  expectPlate(d, 2, Dish::Berry);
  d.fern.seats[1] = {};  // PIP goes home; his dish stays
  d.fernSays(Course::Serve, 17000);
  expectPlate(d, 3, Dish::Raindrop);
  expectPlate(d, 1, Dish::None);
  expectPlate(d, kPartyMax, Dish::None);
  expectPlate(d, kNoSeat, Dish::None);
}

void test_the_river_serves_who_got_nothing() {
  Dinner d;
  TableFrame t = supperOf(tableOf({kFern, kMe, kPip, kOlga}), Course::Look);
  t.seats[2].card.sick = true;
  t.seats[3].live.supper = 0;  // OLGA came too late
  d.visit(t);
  d.fernSays(Course::Serve, 20000);
  expectPlate(d, 2, Dish::None);
  d.fernSays(Course::Thanks, 10000);
  expectPlate(d, 0, Dish::Berry);
  expectPlate(d, 1, Dish::Berry);
  expectPlate(d, 2, Dish::Berry);  // tea comes from friends only
  expectPlate(d, 3, Dish::None);
  TEST_ASSERT_FALSE(d.supper.takeTea());
  d.fern.seats[0].live.servedMask = bit(1);  // served in time, but the frame was late: all boards show the same dish
  d.fernSays(Course::Thanks, 9000);
  expectPlate(d, 1, Dish::Cracker);
}

void test_a_sick_pet_gets_tea() {
  Dinner d;
  PartyCard card = cardOf(kMe);
  card.sick = true;
  d.party.setCard(card);
  TableFrame t = supperOf(tableOf({kFern, kMe, kPip}), Course::Look);
  t.seats[1].card = card;
  d.visit(t);
  d.fernSays(Course::Serve, 18000);
  TEST_ASSERT_FALSE(d.supper.takeTea());
  d.fern.seats[0].live.servedMask = bit(2);
  d.fernSays(Course::Serve, 17000);
  TEST_ASSERT_FALSE(d.supper.takeTea());  // that was PIP, and he is well
  expectPlate(d, 2, Dish::Cracker);
  d.fern.seats[0].live.servedMask = bit(1) | bit(2);
  d.fernSays(Course::Serve, 16000);
  expectPlate(d, 1, Dish::Cracker, true);
  TEST_ASSERT_TRUE(d.supper.takeTea());
  TEST_ASSERT_FALSE(d.supper.takeTea());
  d.fern.seats[2].live.servedMask = bit(1);
  d.fernSays(Course::Serve, 15000);
  TEST_ASSERT_FALSE(d.supper.takeTea());  // one cup per supper, whoever brings it

  d.fern.supper = 2;
  for (SeatRecord& record : d.fern.seats) record.live = {};
  for (uint8_t seat : {0, 2}) d.fern.seats[seat].live.supper = 2;
  d.fernSays(Course::Look, 2500);
  d.fern.seats[0].live.setBrought(Dish::Berry);
  d.fern.seats[0].live.servedMask = bit(1);
  d.fernSays(Course::Serve, 18000);
  TEST_ASSERT_TRUE(d.supper.takeTea());  // and one at the next supper
}

// Somebody was served on this seat and went home. My sick pet gets the seat and only watches: that was not its tea,
// though FERN still says that she served me, until she has heard who I am.
void test_a_late_sick_pet_gets_no_tea_of_the_one_before_it() {
  for (Course course : {Course::Serve, Course::Thanks, Course::Finale, Course::Card}) {
    Dinner d;
    PartyCard card = cardOf(kMe);
    card.sick = true;
    d.party.setCard(card);
    TableFrame t = supperOf(tableOf({kFern, kMe, kPip}), course);
    t.seats[1].card = card;
    t.seats[0].live.servedMask = bit(1);
    d.visit(t);
    d.go(1000);
    TEST_ASSERT_FALSE(d.supper.eating());
    TEST_ASSERT_FALSE(d.supper.takeTea());
  }
}

// A new host may hear that FERN has served PIP before it hears that he eats.
void test_a_serve_counts_as_soon_as_its_guest_eats() {
  Dinner d;
  TableFrame t = supperOf(tableOf({kFern, kMe, kPip}), Course::Serve);
  t.seats[0].live.servedMask = bit(2);
  t.seats[2].live.supper = 0;
  d.visit(t);
  expectPlate(d, 2, Dish::None);
  d.fern.seats[2].live.supper = 1;
  d.fernSays(Course::Serve, 15000);
  expectPlate(d, 2, Dish::Cracker);
}

// PIP served OLGA. Then both seats change hands between two frames, and the new pet serves the new one: that is news.
void test_the_serves_of_a_new_friend_are_its_own() {
  Dinner d;
  TableFrame t = supperOf(tableOf({kFern, kMe, kPip, kOlga}), Course::Serve);
  t.seats[2].live.servedMask = bit(3);
  d.visit(t);
  d.fern.seats[2].nonce = nonceOf(6);
  d.fern.seats[2].live.setBrought(Dish::Berry);
  d.fern.seats[3].nonce = nonceOf(7);
  d.fernSays(Course::Serve, 15000);
  expectPlate(d, 3, Dish::Berry);
}

// PIP served OLGA, vanished for a while, and still says so when he is back. Meanwhile another pet sits on her seat.
void test_who_comes_back_has_not_served_the_new_friend() {
  Dinner d;
  TableFrame t = supperOf(tableOf({kFern, kMe, kPip, kOlga}), Course::Serve);
  t.seats[2].live.servedMask = bit(3);
  d.visit(t);
  expectPlate(d, 3, Dish::Cracker);
  const SeatRecord pip = d.fern.seats[2];
  d.fern.seats[2] = {};
  d.fern.seats[3].nonce = nonceOf(6);  // she eats along: only her board has started again
  d.fernSays(Course::Serve, 15000);
  expectPlate(d, 3, Dish::None);
  d.fern.seats[2] = pip;
  d.fernSays(Course::Serve, 14000);
  expectPlate(d, 3, Dish::None);
  d.fern.seats[2].live.servedMask = 0;  // he has heard of her now, and really serves her
  d.fernSays(Course::Serve, 13000);
  d.fern.seats[2].live.servedMask = bit(3);
  d.fernSays(Course::Serve, 12000);
  expectPlate(d, 3, Dish::Cracker);
}

// PIP leaves and OLGA gets his seat. She has her supper from another table of the same leaf.
void test_a_new_friend_on_an_old_seat_gets_its_own_plate() {
  Dinner d;
  TableFrame t = supperOf(tableOf({kFern, kMe, kPip}), Course::Look);
  t.seats[0].live.setBrought(Dish::Raindrop);
  d.visit(t);
  d.fern.seats[0].live.servedMask = bit(2);
  d.fernSays(Course::Serve, 18000);
  TEST_ASSERT_TRUE(d.supper.serve(d.now, 2));
  d.go(1000);
  expectPlate(d, 2, Dish::Raindrop);
  d.fern.seats[2] = {};
  d.fernSays(Course::Serve, 17000);
  TEST_ASSERT_EQUAL_HEX8(bit(2), d.party.live().servedMask);  // he may come back
  d.fern.seats[2] = recordOf(kOlga);
  d.fern.seats[2].live.supper = 1;
  d.fernSays(Course::Serve, 16000);
  expectPlate(d, 2, Dish::None);
  TEST_ASSERT_EQUAL_HEX8(0, d.party.live().servedMask);
  d.go(70);
  TEST_ASSERT_EQUAL_HEX8(0, d.seat.live.servedMask);  // and the others hear of it
  TEST_ASSERT_EQUAL_UINT8(2, d.supper.nextUnserved(0));
  d.fern.seats[0].live.servedMask = 0;
  d.fernSays(Course::Serve, 15000);
  expectPlate(d, 2, Dish::None);
  d.fern.seats[0].live.servedMask = bit(2);
  d.fernSays(Course::Serve, 14000);
  expectPlate(d, 2, Dish::Raindrop);
}

// After a handover I may sit where a friend sat that I had served. Nobody can use a frame in which I fed myself.
void test_i_never_sit_on_a_seat_that_i_served() {
  Dinner d;
  d.visit(supperOf(tableOf({kFern, kMe, kPip}), Course::Look));
  d.fernSays(Course::Serve, 18000);
  TEST_ASSERT_TRUE(d.supper.serve(d.now, 2));
  d.fern.seats[1] = {};
  d.fern.seats[2] = recordOf(kMe);
  d.fernSays(Course::Serve, 17000);
  TEST_ASSERT_EQUAL_UINT8(2, d.party.mySeat());
  TEST_ASSERT_TRUE(liveFits(d.party.live(), 2, kPartyMax));
}

// The same at another table, and there already in my first word.
void test_what_i_served_elsewhere_does_not_count_here() {
  Dinner d;
  d.visit(supperOf(tableOf({kFern, kMe, kPip}), Course::Look));
  d.fernSays(Course::Serve, 18000);
  TEST_ASSERT_TRUE(d.supper.serve(d.now, 2));
  d.fern = tableOf({kFern, kPip, 6, 7});  // full without me
  d.go(200);
  TEST_ASSERT_TRUE(d.party.state() == PartyState::Looking);
  d.visiting = false;
  d.go(3100);
  TableFrame t = tableOf({kOlga, kPip});
  t.head.table = kTable + 1;
  d.hear(kOlga, t);
  TEST_ASSERT_TRUE(d.party.join(d.now, 0));
  d.go(80);
  t.seats[2] = recordOf(kMe);
  t.seats[2].nonce = d.seat.head.from;
  d.hear(kOlga, t);
  d.go(10);
  TEST_ASSERT_EQUAL_UINT8(2, d.party.mySeat());
  TEST_ASSERT_TRUE(d.sentAt == d.now && d.seat.want == SeatWant::Sit);
  TEST_ASSERT_EQUAL_HEX8(0, d.seat.live.servedMask);
}

void test_a_new_supper_starts_with_empty_plates() {
  Dinner d;
  TableFrame t = supperOf(tableOf({kFern, kMe, kPip}), Course::Look);
  t.seats[0].live.setBrought(Dish::Raindrop);
  d.visit(t);
  d.fern.seats[0].live.servedMask = bit(2);
  d.fernSays(Course::Serve, 18000);
  expectPlate(d, 2, Dish::Raindrop);
  d.fern.supper = 2;
  for (SeatRecord& record : d.fern.seats) record.live.supper = 2;
  d.fern.seats[0].live.servedMask = 0;
  d.fernSays(Course::Serve, 18000);
  expectPlate(d, 2, Dish::None);

  d.fern.seats[0].live.servedMask = bit(2);
  d.fernSays(Course::Serve, 17000);
  expectPlate(d, 2, Dish::Raindrop);
  d.fern.supper = 3;  // I heard nothing in between, and she serves the same seat again
  for (SeatRecord& record : d.fern.seats) record.live.supper = 3;
  d.fernSays(Course::Serve, 17000);
  expectPlate(d, 2, Dish::Raindrop);
}

}  // namespace

void run_supper_serving_tests() {
  UnitySetTestFile(__FILE__);
  RUN_TEST(test_one_dish_and_one_thank_you);
  RUN_TEST(test_one_serve_in_900_ms_and_never_myself);
  RUN_TEST(test_who_only_watches_presses_in_vain);
  RUN_TEST(test_nobody_serves_an_empty_dish);
  RUN_TEST(test_the_highlight_goes_round_the_table);
  RUN_TEST(test_after_7_s_the_pet_acts_as_it_likes);
  RUN_TEST(test_every_press_gives_me_7_s_more);
  RUN_TEST(test_a_plate_shows_the_first_dish_it_got);
  RUN_TEST(test_the_river_serves_who_got_nothing);
  RUN_TEST(test_a_sick_pet_gets_tea);
  RUN_TEST(test_a_late_sick_pet_gets_no_tea_of_the_one_before_it);
  RUN_TEST(test_a_serve_counts_as_soon_as_its_guest_eats);
  RUN_TEST(test_the_serves_of_a_new_friend_are_its_own);
  RUN_TEST(test_who_comes_back_has_not_served_the_new_friend);
  RUN_TEST(test_a_new_friend_on_an_old_seat_gets_its_own_plate);
  RUN_TEST(test_i_never_sit_on_a_seat_that_i_served);
  RUN_TEST(test_what_i_served_elsewhere_does_not_count_here);
  RUN_TEST(test_a_new_supper_starts_with_empty_plates);
}
