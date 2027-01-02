// Feature 7: the first supper with a new friend brings a keepsake. Each board counts once, one per supper.
#include <unity.h>

#include "at_ferns.h"
#include "keepsake.h"
#include "party_suites.h"

namespace {

using namespace scene;

constexpr uint16_t kFindable = (1u << rules::kFindableSouvenirs) - 1u;

int souvenirs(const Pet& pet) {
  int n = 0;
  for (uint16_t left = pet.s.souvenirs; left != 0; left &= uint16_t(left - 1)) ++n;
  return n;
}

// --- who is known

void test_a_friend_is_known_after_the_first_time() {
  KnownFriends known;
  TEST_ASSERT_FALSE(known.knows(bench::Mac(kFern).bytes));
  TEST_ASSERT_TRUE(known.add(bench::Mac(kFern).bytes));
  TEST_ASSERT_TRUE(known.knows(bench::Mac(kFern).bytes));
  TEST_ASSERT_FALSE(known.knows(bench::Mac(kPip).bytes));
  TEST_ASSERT_FALSE(known.add(bench::Mac(kFern).bytes));
  TEST_ASSERT_EQUAL_UINT8(1, known.count());
  const uint8_t nobody[6] = {};
  TEST_ASSERT_FALSE(known.knows(nobody));  // the free places are no friends
}

KnownFriends eightFriends() {
  KnownFriends known;
  for (uint8_t i = 0; i < kKnownMax; ++i) TEST_ASSERT_TRUE(known.add(bench::Mac(uint8_t(20 + i)).bytes));
  return known;
}

void test_nobody_gives_way_to_a_ninth_friend() {
  KnownFriends known = eightFriends();
  TEST_ASSERT_TRUE(known.full());
  TEST_ASSERT_FALSE(known.add(bench::Mac(kFern).bytes));
  TEST_ASSERT_TRUE(known.knows(bench::Mac(20).bytes));
}

void test_the_record_of_the_friends() {
  KnownFriends known, read;
  const uint8_t a[6] = {1, 2, 3, 4, 5, 6}, b[6] = {7, 8, 9, 10, 11, 12};
  known.add(a);
  known.add(b);
  uint8_t bytes[60] = {};
  TEST_ASSERT_EQUAL_UINT32(50, encodeKnown(known, bytes, sizeof(bytes)));
  const uint8_t start[14] = {1, 2, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12};
  TEST_ASSERT_EQUAL_HEX8_ARRAY(start, bytes, sizeof(start));
  for (size_t i = sizeof(start); i < 50; ++i) TEST_ASSERT_EQUAL_HEX8(0, bytes[i]);
  TEST_ASSERT_EQUAL_UINT32(0, encodeKnown(known, bytes, 49));
  for (size_t len : {50, 60}) {  // also a longer one, of a later firmware
    TEST_ASSERT_TRUE(decodeKnown(bytes, len, read));
    TEST_ASSERT_EQUAL_UINT8(2, read.count());
    TEST_ASSERT_TRUE(read.knows(a) && read.knows(b));
  }
  encodeKnown(eightFriends(), bytes, sizeof(bytes));
  TEST_ASSERT_TRUE(decodeKnown(bytes, 50, read) && read.full());
}

void test_a_damaged_record_knows_nobody() {
  uint8_t bytes[kKnownBytes];
  encodeKnown(eightFriends(), bytes, sizeof(bytes));
  const auto unreadable = [](const uint8_t* data, size_t len) {
    KnownFriends read = eightFriends();
    TEST_ASSERT_FALSE(decodeKnown(data, len, read));
    TEST_ASSERT_EQUAL_UINT8(0, read.count());
  };
  unreadable(nullptr, 0);
  unreadable(bytes, 0);
  unreadable(bytes, 49);
  bytes[1] = 9;
  unreadable(bytes, sizeof(bytes));
  bytes[1] = 8;
  bytes[0] = 2;
  unreadable(bytes, sizeof(bytes));
}

// --- what a new friend brings

struct Flash final : IKnownStore {
  bool storeKnown(const KnownFriends& known) override {
    ++writes;
    souvenirsThen = pet->s.souvenirs;
    if (works) stored = known;
    return works;
  }
  const Pet* pet = nullptr;
  bool works = true;
  int writes = 0;
  uint16_t souvenirsThen = 0;
  KnownFriends stored;
};

struct Table {
  Table() {
    th::freshPet(pet);
    flash.pet = &pet;
  }
  Keepsake meet(std::initializer_list<uint8_t> boards, uint32_t ms = 20000) {
    Company company;
    for (uint8_t board : boards) company.add(bench::recordOf(board), ms);
    return meetFriend(pet, known, company, flash);
  }
  Pet pet;
  Flash flash;
  KnownFriends known;
};

void expectKeepsake(const Keepsake& keepsake, const char* from, bool found) {
  TEST_ASSERT_EQUAL_STRING(from, keepsake.from);
  TEST_ASSERT_EQUAL(found, keepsake.found);
}

void test_a_new_friend_brings_one_keepsake_and_no_second() {
  Table t;
  expectKeepsake(t.meet({kFern}), "FERN", true);
  TEST_ASSERT_EQUAL_INT(1, souvenirs(t.pet));
  TEST_ASSERT_TRUE(t.pet.newSouvenir >= 0);  // Home tells it
  TEST_ASSERT_EQUAL_HEX16(0, t.flash.souvenirsThen);  // the friend was stored first
  TEST_ASSERT_TRUE(t.flash.stored.knows(bench::Mac(kFern).bytes));
  expectKeepsake(t.meet({kFern}), "", false);
  TEST_ASSERT_EQUAL_INT(1, souvenirs(t.pet));
  TEST_ASSERT_EQUAL_INT(1, t.flash.writes);
}

void test_of_several_new_friends_each_has_a_supper_of_its_own() {
  Table t;
  expectKeepsake(t.meet({kFern, kPip, kOlga}), "FERN", true);
  expectKeepsake(t.meet({kFern, kPip, kOlga}), "PIP", true);
  expectKeepsake(t.meet({kFern, kPip, kOlga}), "OLGA", true);
  expectKeepsake(t.meet({kFern, kPip, kOlga}), "", false);
  TEST_ASSERT_EQUAL_INT(3, souvenirs(t.pet));
}

void test_a_short_visit_makes_no_friend() {
  Table t;
  expectKeepsake(t.meet({kFern}, kNewFriendMs - 1), "", false);
  TEST_ASSERT_EQUAL_INT(0, t.flash.writes);
  expectKeepsake(t.meet({kFern}, kNewFriendMs), "FERN", true);
}

void test_who_has_them_all_still_meets_the_friend() {
  Table t;
  t.pet.s.souvenirs = kFindable;
  expectKeepsake(t.meet({kFern}), "FERN", false);
  TEST_ASSERT_EQUAL_HEX16(kFindable, t.pet.s.souvenirs);
  TEST_ASSERT_TRUE(t.flash.stored.knows(bench::Mac(kFern).bytes));
}

void test_a_friend_that_cannot_be_stored_stays_new() {
  Table t;
  t.flash.works = false;
  expectKeepsake(t.meet({kFern}), "", false);
  TEST_ASSERT_EQUAL_INT(0, souvenirs(t.pet));
  t.flash.works = true;
  expectKeepsake(t.meet({kFern}), "FERN", true);
}

void test_a_ninth_friend_brings_nothing() {
  Table t;
  t.known = eightFriends();
  expectKeepsake(t.meet({kFern}), "", false);
  TEST_ASSERT_EQUAL_INT(0, t.flash.writes);
}

void test_a_pet_that_earns_nothing_meets_its_friend_later() {
  Table t;
  t.pet.s.dormant = true;
  expectKeepsake(t.meet({kFern}), "", false);
  t.pet.s.dormant = false;
  const Stage stage = t.pet.s.stage;
  t.pet.s.stage = Stage::Dewstone;
  expectKeepsake(t.meet({kFern}), "", false);
  t.pet.s.stage = stage;
  expectKeepsake(t.meet({kFern}), "FERN", true);
}

void test_a_virtual_friend_is_named_and_brings_nothing() {
  Table t;
  Company company;
  SeatRecord moss = bench::recordOf(9);
  const uint8_t virtualMac[6] = {2, 'P', 'b', 'G', 0, 0};
  std::copy_n(virtualMac, 6, moss.mac);
  std::snprintf(moss.card.name, sizeof(moss.card.name), "MOSS");
  company.add(moss, 20000);
  for (int i = 0; i < 2; ++i) expectKeepsake(meetFriend(t.pet, t.known, company, t.flash), "MOSS", false);
  TEST_ASSERT_EQUAL_INT(0, t.flash.writes);
  TEST_ASSERT_EQUAL_INT(0, souvenirs(t.pet));
  company.add(bench::recordOf(kFern), 20000);  // `air`: a real friend goes first
  expectKeepsake(meetFriend(t.pet, t.known, company, t.flash), "FERN", true);
}

// --- a whole visit

struct Evening : AtFerns {
  Evening() {
    for (int i : {0, 2}) leaf.seats[i].live.supper = 1;
  }
  void eat() {
    for (int i : {0, 2}) leaf.seats[i].live.supper = uint8_t(leaf.supper + 1);
    supper(25000);
  }
  void backAtTheLeaf() {
    phase(PartyPhase::Gather, 0);
    go(8000);
  }
  bool reads(const char* line, uint32_t ms) {
    for (uint32_t t = 0; t < ms; t += 100, go(100))
      if (std::strcmp(visit.words(now).strip.text, line) == 0) return true;
    return false;
  }
};

void test_the_strip_names_the_new_friend_and_the_pet_is_saved() {
  Evening e;
  e.eat();
  TEST_ASSERT_TRUE(e.reads("new friend: FERN!", 3000));
  TEST_ASSERT_EQUAL_INT(1, souvenirs(e.board.own));
  TEST_ASSERT_EQUAL_INT(1, e.board.saves);  // supper and keepsake together
  TEST_ASSERT_EQUAL_UINT8(1, e.board.known.count());
}

void test_the_second_supper_of_the_day_can_bring_a_friend_too() {
  Evening e;
  e.eat();
  e.backAtTheLeaf();
  const uint8_t joy = e.board.own.s.joy;
  e.eat();
  TEST_ASSERT_TRUE(e.reads("new friend: PIP!", 3000));
  TEST_ASSERT_EQUAL_INT(2, souvenirs(e.board.own));
  TEST_ASSERT_EQUAL_UINT8(joy, e.board.own.s.joy);
  TEST_ASSERT_EQUAL_INT(2, e.board.saves);
  e.backAtTheLeaf();
  e.eat();
  TEST_ASSERT_FALSE(e.reads("new friend: FERN!", 3000));
  TEST_ASSERT_EQUAL_INT(2, souvenirs(e.board.own));
  TEST_ASSERT_EQUAL_INT(2, e.board.saves);
}

void test_who_goes_home_in_the_middle_keeps_the_keepsake() {
  Evening e;
  e.leaf.supper = 1;
  e.course(Course::Bring, 40000);
  e.go(22000);
  TEST_ASSERT_EQUAL_INT(0, souvenirs(e.board.own));
  TEST_ASSERT_TRUE(e.visit.key(e.now, Button::Mid, Press::Down) && e.visit.key(e.now, Button::Mid, Press::Long));
  e.press(T::KeyHome);
  TEST_ASSERT_EQUAL_INT(1, souvenirs(e.board.own));
  TEST_ASSERT_TRUE(e.board.own.newSouvenir >= 0);
}

// FERN is known already, and PIP sits down to eat for the last 10 s.
void test_ten_seconds_together_make_no_friend() {
  Evening e;
  e.eat();
  e.backAtTheLeaf();
  ++e.leaf.supper;
  e.leaf.seats[0].live.supper = e.leaf.supper;
  e.course(Course::Bring, 40000);
  e.go(12000);
  e.leaf.seats[2].live.supper = e.leaf.supper;
  e.go(10000);
  e.course(Course::Card, 6000);
  TEST_ASSERT_FALSE(e.reads("new friend: PIP!", 4000));
  TEST_ASSERT_EQUAL_INT(1, souvenirs(e.board.own));
}

void test_pay_off_brings_no_keepsake() {
  Evening e;
  e.visit.setPays(false);
  e.eat();
  TEST_ASSERT_EQUAL_INT(0, souvenirs(e.board.own));
  TEST_ASSERT_EQUAL_UINT8(0, e.board.known.count());
}

void test_the_console_can_forget_the_friends() {
  Evening e;
  e.eat();
  e.backAtTheLeaf();
  TEST_ASSERT_TRUE(e.visit.forgetSupper());
  TEST_ASSERT_EQUAL_UINT8(1, e.board.known.count());  // that is another matter
  TEST_ASSERT_TRUE(e.visit.forgetFriends());
  TEST_ASSERT_EQUAL_UINT8(0, e.board.known.count());
  e.eat();
  TEST_ASSERT_TRUE(e.reads("new friend: FERN!", 6000));
  e.board.storeWorks = false;
  TEST_ASSERT_FALSE(e.visit.forgetFriends());
}

void test_an_evening_with_virtual_friends_changes_no_collection() {
  FriendsScene s(1);
  s.play("party sim 3; party open; party set; wait 9; party supper; wait 70");
  TEST_ASSERT_TRUE(s.shown(T::NewFriend));
  TEST_ASSERT_TRUE(fedToday(s.board.own, s.board.stored));
  TEST_ASSERT_EQUAL_INT(0, souvenirs(s.board.own));
  TEST_ASSERT_EQUAL_UINT8(0, s.board.known.count());
}

}  // namespace

void run_keepsake_tests() {
  UnitySetTestFile(__FILE__);
  RUN_TEST(test_a_friend_is_known_after_the_first_time);
  RUN_TEST(test_nobody_gives_way_to_a_ninth_friend);
  RUN_TEST(test_the_record_of_the_friends);
  RUN_TEST(test_a_damaged_record_knows_nobody);
  RUN_TEST(test_a_new_friend_brings_one_keepsake_and_no_second);
  RUN_TEST(test_of_several_new_friends_each_has_a_supper_of_its_own);
  RUN_TEST(test_a_short_visit_makes_no_friend);
  RUN_TEST(test_who_has_them_all_still_meets_the_friend);
  RUN_TEST(test_a_friend_that_cannot_be_stored_stays_new);
  RUN_TEST(test_a_ninth_friend_brings_nothing);
  RUN_TEST(test_a_pet_that_earns_nothing_meets_its_friend_later);
  RUN_TEST(test_a_virtual_friend_is_named_and_brings_nothing);
  RUN_TEST(test_the_strip_names_the_new_friend_and_the_pet_is_saved);
  RUN_TEST(test_the_second_supper_of_the_day_can_bring_a_friend_too);
  RUN_TEST(test_who_goes_home_in_the_middle_keeps_the_keepsake);
  RUN_TEST(test_ten_seconds_together_make_no_friend);
  RUN_TEST(test_pay_off_brings_no_keepsake);
  RUN_TEST(test_the_console_can_forget_the_friends);
  RUN_TEST(test_an_evening_with_virtual_friends_changes_no_collection);
}
