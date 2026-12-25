// Feature 7: a visit at the leaf of a friend, frame by frame: the game that all play, and what the cards say when the
// table of the friend changes under them.
#include "at_ferns.h"
#include "party_suites.h"

namespace {

using namespace pet;
using T = PartyText;
using scene::AtFerns;

struct Pets {
  explicit Pets(const AtFerns& f) : count(f.visit.pets(f.now, pets)) {}
  void expect(std::initializer_list<uint8_t> seats, int own) const {
    TEST_ASSERT_EQUAL_INT(int(seats.size()), count);
    int i = 0;
    for (const uint8_t seat : seats) {
      TEST_ASSERT_EQUAL_UINT8(seat, pets[i].seat);
      TEST_ASSERT_EQUAL(i == own, pets[i].own);
      ++i;
    }
  }
  ShownPet pets[kShownPets];
  int count;
};
constexpr int kNobody = -1;

// --- my game

void test_my_game_is_the_one_that_all_play() {
  AtFerns f;
  f.leaf.slowDance = true;
  f.countdown(Game::Dance);
  const uint32_t start = f.end;
  f.go(kCountdownMs - 100);
  TEST_ASSERT_FALSE(f.visit.playing());
  f.now += 200;  // my loop stands still over the start
  const int before = f.board.letGo;
  f.go(scene::kLoopMs);
  TEST_ASSERT_TRUE(f.visit.playing());
  const MyGame& mine = f.board.mine;
  TEST_ASSERT_TRUE(mine.game == Game::Dance);
  TEST_ASSERT_EQUAL_UINT32(f.leaf.seed, mine.seed);
  TEST_ASSERT_EQUAL_UINT8(1, mine.seat);
  TEST_ASSERT_TRUE(mine.slowDance);
  TEST_ASSERT_UINT32_WITHIN(20, start, mine.startMs);
  TEST_ASSERT_EQUAL_INT(before + 1, f.board.letGo);  // a held MIDDLE would leave the game at once
}

// --- the pets

// FERN gives my seat away, first only its place at the leaf, then all she knew of me.
void test_the_card_never_shows_my_name_on_the_row_of_a_friend() {
  AtFerns f;
  f.playing();
  f.visit.gameEnded(f.now, 3, false);
  f.go(100);
  TEST_ASSERT_TRUE(f.visit.screen() == PartyScreen::Round);
  Pets(f).expect({0, 1, 2}, 1);
  f.leaf.seats[1].state = SeatState::Held;
  f.hear();
  TEST_ASSERT_EQUAL_UINT8(kNoSeat, f.visit.party().mySeat());
  Pets(f).expect({0, 1, 2}, 1);
  f.leaf.seats[1] = {};
  f.hear();
  TEST_ASSERT_TRUE(f.visit.screen() == PartyScreen::Round);
  Pets(f).expect({0, 2}, kNobody);
}

void test_my_pet_without_a_seat_stands_before_the_others() {
  AtFerns f;
  f.leaf.seats[1] = {};
  f.hear();
  const Pets pets(f);
  pets.expect({0, 0, 2}, 0);
  TEST_ASSERT_FALSE(pets.pets[0].seated);
  TEST_ASSERT_TRUE(pets.pets[1].seated);
}

void test_a_held_seat_is_empty_at_the_leaf() {
  AtFerns f;
  f.playing();
  f.visit.gameLeft(f.now);
  f.leaf.seats[2].state = SeatState::Held;
  f.hear();
  TEST_ASSERT_TRUE(f.visit.screen() == PartyScreen::Table);
  Pets(f).expect({0, 1}, 1);
}

// --- the card of the supper

void expectCard(const AtFerns& f, T what, const char* text = nullptr) {
  TEST_ASSERT_TRUE(f.visit.screen() == PartyScreen::Supper);
  const ShownLine line = f.visit.words(f.now).cardLine;
  TEST_ASSERT_EQUAL_INT(int(what), int(line.what));
  if (text != nullptr) TEST_ASSERT_EQUAL_STRING(text, line.text);
}

// After a split the table may come back to the same card.
void test_the_card_still_knows_what_this_supper_gave() {
  AtFerns f;
  f.supper(kSharedSupperMs + 1000);
  char gain[kStripChars + 1];
  std::snprintf(gain, sizeof(gain), "%s", f.visit.words(f.now).cardLine.text);
  TEST_ASSERT_EQUAL_CHAR('+', gain[0]);
  expectCard(f, kNoText, gain);
  f.phase(PartyPhase::Gather, 0);
  f.go(100);
  TEST_ASSERT_TRUE(f.visit.screen() == PartyScreen::Table);
  f.course(Course::Card, 6000);
  expectCard(f, kNoText, gain);
}

// The second supper is too short to count.
void test_the_card_forgets_what_the_last_supper_gave() {
  AtFerns f;
  f.supper(kSharedSupperMs + 1000);
  f.phase(PartyPhase::Gather, 0);
  f.go(1000);
  f.supper(2000);
  expectCard(f, T::HappyAgain);
}

}  // namespace

void run_visit_guest_tests() {
  UnitySetTestFile(__FILE__);
  RUN_TEST(test_my_game_is_the_one_that_all_play);
  RUN_TEST(test_the_card_never_shows_my_name_on_the_row_of_a_friend);
  RUN_TEST(test_my_pet_without_a_seat_stands_before_the_others);
  RUN_TEST(test_a_held_seat_is_empty_at_the_leaf);
  RUN_TEST(test_the_card_still_knows_what_this_supper_gave);
  RUN_TEST(test_the_card_forgets_what_the_last_supper_gave);
}
