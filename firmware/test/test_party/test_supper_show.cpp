// Feature 7: what a supper looks like to the player: words, keys, who is served next, and what moves.
#include "../pet_test_helpers.h"
#include "party_suites.h"
#include "supper_bench.h"
#include "supper_show.h"

namespace {

using namespace pet;
using namespace bench;
using T = PartyText;

struct Theatre : Dinner {
  void go(uint32_t ms) {
    for (uint32_t left = ms; left > 0; left -= 10) {
      Dinner::go(10);
      show.step(now, party, supper);
    }
  }
  void reach(Course course) {
    for (int i = 0; i < 9000 && !in(course); ++i) go(10);
    TEST_ASSERT_TRUE_MESSAGE(in(course), "never reached that course");
  }
  void begin(std::initializer_list<uint8_t> boards) {
    invite(boards);
    show.step(now, party, supper);
    TEST_ASSERT_TRUE(supper.start(now));
    go(10);
  }
  void expectPage(T strip, T left, T middle, T right) {
    const PartyPage page = show.page(party, supper);
    char what[48];
    std::snprintf(what, sizeof(what), "course %d: %d | %d %d %d", int(party.table().course), int(page.strip),
                  int(page.keys[0]), int(page.keys[1]), int(page.keys[2]));
    TEST_ASSERT_TRUE_MESSAGE(page.strip == strip, what);
    TEST_ASSERT_TRUE_MESSAGE(page.keys[0] == left && page.keys[1] == middle && page.keys[2] == right, what);
  }
  void expectLine(const char* line) {
    char text[kStripChars + 1] = "";
    TEST_ASSERT_TRUE_MESSAGE(show.telling(now), line);
    show.text(now, text, sizeof(text));
    TEST_ASSERT_EQUAL_STRING(line, text);
  }
  bool cardShown() const { return show.on() && show.course() == Course::Card; }
  // `board` serves the pet on seat `guest` with what it brought.
  void serves(uint8_t board, uint8_t guest, Dish dish) {
    PartyLive& live = liveOf(board);
    live.setBrought(dish);
    live.servedMask |= uint8_t(1u << guest);
    live.setServes(uint8_t(live.serves() + 1));
    live.setServedSeat(guest);
    hear(board, friends[board]);
    go(10);
  }
  SupperShow show;
};

// I host on seat 0; FERN sits on 1, PIP on 2, OLGA on 3.
void test_every_course_has_its_words_and_keys() {
  Theatre t;
  t.begin({kFern, kPip});
  TEST_ASSERT_TRUE(t.show.on());
  t.expectPage(T::Hello, T::KeyWave, kNoText, T::KeyGlow);
  TEST_ASSERT_EQUAL_UINT8(3, t.show.page(t.party, t.supper).n);
  t.reach(Course::Bring);
  t.expectPage(T::Bring, T::KeyCracker, T::KeyDrop, T::KeyBerry);
  t.liveOf(kFern).setBrought(Dish::Cracker);
  t.liveOf(kPip).setBrought(Dish::Raindrop);
  TEST_ASSERT_TRUE(t.supper.bring(t.now, Dish::Berry));
  t.expectPage(T::Bring, T::KeyWave, kNoText, T::KeyGlow);  // it has picked
  t.reach(Course::Look);
  t.expectPage(T::LookThree, T::KeyWave, kNoText, T::KeyGlow);
  t.reach(Course::Serve);
  t.expectPage(T::Serve, T::KeyLeft, T::KeyServe, T::KeyRight);
  t.reach(Course::Thanks);
  t.expectPage(T::Thanks, T::KeySplash, T::KeyGlow, T::KeyHop);
  TEST_ASSERT_TRUE(t.supper.thank(t.now, ThankYou::Hop));
  t.expectPage(T::Thanks, T::KeyWave, kNoText, T::KeyGlow);
  t.reach(Course::Finale);
  t.expectPage(T::Finale, kNoText, kNoText, kNoText);
  t.reach(Course::Card);
  t.expectPage(T::CardTitle, kNoText, T::KeyOk, kNoText);
  TEST_ASSERT_TRUE(t.cardShown());
  t.show.closeCard();
  t.go(10);
  TEST_ASSERT_FALSE(t.show.on());
}

void test_the_leaf_shows_how_many_kinds_were_brought() {
  for (int kinds = 1; kinds <= 2; ++kinds) {
    Theatre t;
    t.begin({kFern});
    t.reach(Course::Bring);
    t.liveOf(kFern).setBrought(Dish::Berry);
    t.supper.bring(t.now, kinds == 1 ? Dish::Berry : Dish::Cracker);
    t.reach(Course::Look);
    t.expectPage(kinds == 1 ? T::LookAlike : T::LookTwo, T::KeyWave, kNoText, T::KeyGlow);
  }
}

void test_with_one_friend_there_is_nobody_to_choose() {
  Theatre t;
  t.begin({kFern});
  t.reach(Course::Serve);
  t.expectPage(T::Serve, kNoText, T::KeyServe, kNoText);
  TEST_ASSERT_EQUAL_UINT8(1, t.show.picked());
}

void test_whoever_came_too_late_watches() {
  Theatre t;
  TableFrame fern = tableOf({kFern, kMe});
  fern.phase = PartyPhase::Supper;
  fern.supper = 1;
  fern.course = Course::Serve;
  fern.left10ms = 500;
  t.visit(fern);
  t.go(10);
  t.expectPage(T::Serve, T::KeyWave, kNoText, T::KeyGlow);
  TEST_ASSERT_EQUAL_UINT8(kNoSeat, t.show.picked());
  t.fernSays(Course::Thanks, 5000);
  t.go(10);
  t.expectPage(T::Thanks, T::KeyWave, kNoText, T::KeyGlow);
}

// FERN and I eat, and PIP only watches. The host gives Serve the time of two pets, and I can serve one.
void test_whoever_watches_is_nobody_to_serve_and_takes_no_time() {
  Theatre t;
  t.watches[kPip] = true;
  t.begin({kFern, kPip});
  t.reach(Course::Serve);
  TEST_ASSERT_EQUAL_UINT8(3, t.show.page(t.party, t.supper).n);
  TEST_ASSERT_UINT16_WITHIN(5, 1000, t.show.timeLeft(t.now, t.party));
  t.expectPage(T::Serve, kNoText, T::KeyServe, kNoText);
  TEST_ASSERT_EQUAL_UINT8(1, t.show.picked());
}

void test_the_choice_goes_round_the_table() {
  Theatre t;
  t.begin({kFern, kPip, kOlga});
  t.reach(Course::Serve);
  TEST_ASSERT_EQUAL_UINT8(1, t.show.picked());
  t.show.pick(t.party, t.supper, 1);
  TEST_ASSERT_EQUAL_UINT8(2, t.show.picked());
  t.show.pick(t.party, t.supper, 1);
  t.show.pick(t.party, t.supper, 1);  // past my own seat
  TEST_ASSERT_EQUAL_UINT8(1, t.show.picked());
  t.show.pick(t.party, t.supper, -1);
  TEST_ASSERT_EQUAL_UINT8(3, t.show.picked());
}

void test_after_a_serve_the_choice_jumps_to_a_hungry_friend() {
  Theatre t;
  t.begin({kFern, kPip, kOlga});
  t.reach(Course::Serve);
  t.serves(kFern, 2, Dish::Cracker);
  TEST_ASSERT_TRUE(t.supper.serve(t.now, t.show.picked()));
  t.go(10);
  TEST_ASSERT_EQUAL_UINT8(3, t.show.picked());  // 1 has just been served by me, 2 by FERN
}

void test_the_choice_leaves_a_friend_that_goes() {
  Theatre t;
  t.begin({kFern, kPip});
  t.reach(Course::Serve);
  t.friends[kFern].want = SeatWant::Leave;
  t.guest(kFern, SeatWant::Leave);
  t.go(10);
  TEST_ASSERT_EQUAL_UINT8(2, t.show.picked());
}

void test_a_serve_is_told_and_then_how_it_tastes() {
  Theatre t;
  t.begin({kFern, kPip});
  t.reach(Course::Serve);
  t.serves(kFern, 2, Dish::Cracker);  // crackers are what they all like best
  t.expectLine("FERN feeds PIP!");
  TEST_ASSERT_EQUAL_UINT32(t.now, t.show.of(2).chewAt);
  TEST_ASSERT_EQUAL_UINT32(t.now, t.show.of(2).hopAt);
  t.go(1000);
  t.expectLine("PIP: a favourite!");
  t.go(1000);
  TEST_ASSERT_FALSE(t.show.telling(t.now));
}

// On my own screen a pet without a name is `Pebblit`, as on Home. To the others it is `a friend`.
void test_my_pet_without_a_name_is_no_stranger() {
  Theatre t;
  t.begin({kFern, kPip});
  PartyCard unnamed = cardOf(kMe);
  unnamed.name[0] = '\0';
  unnamed.stage = Stage::Brightstone;  // its form is too long for a name
  t.party.setCard(unnamed);
  t.reach(Course::Serve);
  t.serves(kFern, 0, Dish::Berry);
  t.expectLine("FERN feeds Pebblit!");
  t.go(1000);
  t.expectLine("Pebblit: ooh, a berry!");
}

// A new host knows only what it heard last, until the friend itself has spoken to it.
void test_an_older_copy_serves_and_thanks_nobody_again() {
  Theatre t;
  t.begin({kFern, kPip});
  t.reach(Course::Serve);
  t.go(500);
  const SeatFrame before = t.friends[kFern];
  t.serves(kFern, 0, Dish::Berry);
  const uint32_t served = t.show.of(0).chewAt;
  TEST_ASSERT_EQUAL_UINT32(t.now, served);
  const SeatFrame after = t.friends[kFern];
  for (const SeatFrame& copy : {before, after}) {
    t.hear(kFern, copy);
    t.go(10);
  }
  TEST_ASSERT_EQUAL_UINT32(served, t.show.of(0).chewAt);

  t.reach(Course::Thanks);
  const SeatFrame quiet = t.friends[kFern];
  t.liveOf(kFern).setThanks(ThankYou::Splash);
  t.hear(kFern, t.friends[kFern]);
  t.go(10);
  const uint32_t thanked = t.show.of(1).splashAt;
  TEST_ASSERT_EQUAL_UINT32(t.now, thanked);
  for (const SeatFrame& copy : {quiet, t.friends[kFern]}) {
    t.hear(kFern, copy);
    t.go(10);
  }
  TEST_ASSERT_EQUAL_UINT32(thanked, t.show.of(1).splashAt);
}

void test_a_berry_sparkles() {
  Theatre t;
  t.begin({kFern, kPip});
  t.reach(Course::Serve);
  t.serves(kFern, 2, Dish::Berry);
  TEST_ASSERT_EQUAL_UINT32(t.now, t.show.of(2).sparkleAt);
  TEST_ASSERT_EQUAL_UINT32(0, t.show.of(1).sparkleAt);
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
  t.go(1010);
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

void test_tea_for_a_sick_friend() {
  Theatre t;
  t.begin({kFern, kPip});
  t.friends[kPip].card.sick = true;
  t.reach(Course::Serve);
  t.serves(kFern, 2, Dish::Cracker);
  t.go(1000);
  t.expectLine("tea for PIP");
}

void test_the_river_serves_whoever_was_forgotten() {
  Theatre t;
  t.begin({kFern, kPip});
  t.reach(Course::Serve);
  t.serves(kFern, 2, Dish::Raindrop);
  t.serves(kPip, 1, Dish::Raindrop);
  TEST_ASSERT_TRUE(t.supper.serve(t.now, 2));
  t.reach(Course::Thanks);
  t.expectLine("the river serves MOSS");
  TEST_ASSERT_EQUAL_UINT32(t.show.courseAt(), t.show.of(0).chewAt);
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
  t.begin({kFern, kPip});
  TEST_ASSERT_EQUAL_UINT32(t.now, t.show.of(0).hopAt);
  TEST_ASSERT_EQUAL_UINT32(t.now, t.show.of(2).hopAt);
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

// PIP glows as a thank-you and goes home. In the next table that I hear, OLGA has his seat.
void test_a_new_pet_does_not_go_on_with_the_moves_of_the_last_one() {
  Theatre t;
  t.visit(supperOf(tableOf({kFern, kMe, kPip}), Course::Thanks));
  t.go(10);
  t.fern.seats[2].live.setThanks(ThankYou::Glow);
  t.fernSays(Course::Thanks, 9000);
  t.go(10);
  TEST_ASSERT_EQUAL_UINT32(t.now, t.show.of(2).glowAt);
  t.fern.seats[2] = recordOf(kOlga);
  t.fernSays(Course::Thanks, 8500);
  t.go(10);
  TEST_ASSERT_EQUAL_UINT32(0, t.show.of(2).glowAt);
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

void test_the_bar_runs_down_with_the_course() {
  Theatre t;
  t.begin({kFern});
  TEST_ASSERT_UINT16_WITHIN(5, 1000, t.show.timeLeft(t.now, t.party));
  t.go(2000);
  TEST_ASSERT_UINT16_WITHIN(10, 500, t.show.timeLeft(t.now, t.party));
  Theatre quiet;
  quiet.invite({kFern});
  TEST_ASSERT_EQUAL_UINT16(0xFFFF, quiet.show.timeLeft(quiet.now, quiet.party));
}

void test_the_leaf_is_back_after_the_card() {
  Theatre t;
  t.begin({kFern});
  t.reach(Course::Card);
  t.go(kCardMs + 100);
  TEST_ASSERT_FALSE(t.show.on() || t.cardShown());
  TEST_ASSERT_EQUAL_UINT16(0xFFFF, t.show.timeLeft(t.now, t.party));
}

}  // namespace

void run_supper_show_tests() {
  UnitySetTestFile(__FILE__);
  RUN_TEST(test_every_course_has_its_words_and_keys);
  RUN_TEST(test_the_leaf_shows_how_many_kinds_were_brought);
  RUN_TEST(test_with_one_friend_there_is_nobody_to_choose);
  RUN_TEST(test_whoever_came_too_late_watches);
  RUN_TEST(test_whoever_watches_is_nobody_to_serve_and_takes_no_time);
  RUN_TEST(test_the_choice_goes_round_the_table);
  RUN_TEST(test_after_a_serve_the_choice_jumps_to_a_hungry_friend);
  RUN_TEST(test_the_choice_leaves_a_friend_that_goes);
  RUN_TEST(test_a_serve_is_told_and_then_how_it_tastes);
  RUN_TEST(test_my_pet_without_a_name_is_no_stranger);
  RUN_TEST(test_an_older_copy_serves_and_thanks_nobody_again);
  RUN_TEST(test_a_berry_sparkles);
  RUN_TEST(test_a_dish_that_is_no_favourite_gets_no_second_line);
  RUN_TEST(test_the_newest_serve_is_told);
  RUN_TEST(test_the_same_two_are_told_once_but_seen_every_time);
  RUN_TEST(test_tea_for_a_sick_friend);
  RUN_TEST(test_the_river_serves_whoever_was_forgotten);
  RUN_TEST(test_the_river_serves_nobody_that_a_friend_has_served);
  RUN_TEST(test_the_words_of_a_course_end_with_it);
  RUN_TEST(test_pets_hop_at_hello_and_show_their_thanks);
  RUN_TEST(test_the_hop_of_hello_goes_on);
  RUN_TEST(test_a_new_pet_does_not_go_on_with_the_moves_of_the_last_one);
  RUN_TEST(test_what_begins_at_0_ms_is_shown_too);
  RUN_TEST(test_the_bar_runs_down_with_the_course);
  RUN_TEST(test_the_leaf_is_back_after_the_card);
}
