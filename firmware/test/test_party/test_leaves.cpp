// Feature 7: the list of leaves that a player who looks for friends can walk through.
#include <unity.h>

#include <cstdio>

#include "party_lists.h"
#include "party_suites.h"

namespace {

constexpr uint8_t kMossMac[6] = {2, 0, 0, 0, 0, 1};

// A table that MOSS keeps with `guests` friends.
pet::TableFrame leafOf(uint32_t table, uint32_t host, uint8_t guests) {
  pet::TableFrame t;
  t.head.table = table;
  t.head.from = host;
  t.guestsHeard = guests;
  for (uint8_t i = 0; i <= guests; ++i) {
    t.seats[i].state = pet::SeatState::Here;
    t.seats[i].nonce = host + i;
  }
  std::snprintf(t.seats[0].card.name, sizeof(t.seats[0].card.name), "MOSS");
  return t;
}

struct Leaves {
  pet::LeafList list;
  uint32_t now = 1000, home = 0;  // home: the table I keep or sit at
  void hear(const pet::TableFrame& t, int8_t rssi = -50) { list.note(now, now, kMossMac, rssi, t, home); }
  void hearOtherVersion(int8_t rssi, bool goodbye = false) { list.noteOtherVersion(now, now, rssi, goodbye, home); }
};

void test_a_leaf_is_listed_while_its_host_is_heard() {
  Leaves l;
  TEST_ASSERT_EQUAL_UINT8(0, l.list.size());
  l.hear(leafOf(7, 70, 2));
  TEST_ASSERT_EQUAL_UINT8(1, l.list.size());
  const pet::Leaf* leaf = l.list.at(0);
  TEST_ASSERT_NOT_NULL(leaf);
  TEST_ASSERT_EQUAL_STRING("MOSS", leaf->card.name);
  TEST_ASSERT_EQUAL_UINT8(3, leaf->seating.here());
  TEST_ASSERT_EQUAL_UINT8(4, leaf->seats);
  TEST_ASSERT_FALSE(leaf->full());
  TEST_ASSERT_NULL(l.list.at(1));
  l.now += 2999;
  l.list.expire(l.now);
  TEST_ASSERT_EQUAL_UINT8(1, l.list.size());
  l.now += 1;
  l.list.expire(l.now);
  TEST_ASSERT_EQUAL_UINT8(0, l.list.size());
}

void test_a_goodbye_takes_the_leaf_off_the_list() {
  Leaves l;
  l.hear(leafOf(7, 70, 2));
  l.hear(leafOf(7, 80, 0));  // the same table under another host is another entry
  TEST_ASSERT_EQUAL_UINT8(2, l.list.size());
  pet::TableFrame bye = leafOf(7, 70, 2);
  bye.goodbye = true;
  l.hear(bye);
  TEST_ASSERT_EQUAL_UINT8(1, l.list.size());
  TEST_ASSERT_EQUAL_UINT32(80, l.list.at(0)->host);
}

void test_most_guests_come_first() {
  Leaves l;
  l.hear(leafOf(1, 10, 1));
  l.hear(leafOf(2, 20, 3));
  l.hear(leafOf(3, 30, 1));
  TEST_ASSERT_EQUAL_UINT32(2, l.list.at(0)->table);
  TEST_ASSERT_TRUE(l.list.at(0)->full());
  TEST_ASSERT_EQUAL_UINT32(1, l.list.at(1)->table);  // among equals the one listed first
  TEST_ASSERT_EQUAL_UINT32(3, l.list.at(2)->table);
  l.hear(leafOf(3, 30, 2));
  TEST_ASSERT_EQUAL_UINT32(3, l.list.at(1)->table);
}

void test_in_a_full_list_the_stronger_signal_wins() {
  Leaves l;
  l.hear(leafOf(1, 10, 3), -80);
  l.hear(leafOf(2, 20, 0), -60);
  l.hear(leafOf(3, 30, 0), -70);
  l.hear(leafOf(4, 40, 0), -50);
  l.hear(leafOf(5, 50, 0), -80);  // no stronger than the weakest
  TEST_ASSERT_EQUAL_UINT8(4, l.list.size());
  TEST_ASSERT_EQUAL_UINT32(1, l.list.at(0)->table);
  l.hear(leafOf(5, 50, 0), -79);
  TEST_ASSERT_EQUAL_UINT8(4, l.list.size());
  for (uint8_t i = 0; i < 4; ++i) TEST_ASSERT_EQUAL_UINT32(i + 2u, l.list.at(i)->table);
}

// Strangers with strong radios must not hide that my own table has two hosts, or it would never heal.
void test_a_host_of_my_table_is_never_pushed_out() {
  Leaves l;
  l.home = 9;
  l.hear(leafOf(9, 90, 0), -95);
  for (uint32_t i = 1; i <= 4; ++i) l.hear(leafOf(i, i * 10, 0), int8_t(-60 + int(i)));
  l.hear(leafOf(9, 95, 0), -99);  // nor kept out
  TEST_ASSERT_EQUAL_UINT8(4, l.list.size());
  TEST_ASSERT_NOT_NULL(l.list.otherHost(l.now, 9, 95));
  TEST_ASSERT_NOT_NULL(l.list.otherHost(l.now, 9, 90));
}

void test_the_other_host_of_a_table_must_be_audible() {
  Leaves l;
  l.hear(leafOf(9, 90, 0));
  TEST_ASSERT_NULL(l.list.otherHost(l.now, 9, 90));
  TEST_ASSERT_NULL(l.list.otherHost(l.now, 8, 91));
  l.now += 2499;
  const pet::Leaf* other = l.list.otherHost(l.now, 9, 91);
  TEST_ASSERT_NOT_NULL(other);
  TEST_ASSERT_EQUAL_UINT32(90, other->host);
  l.now += 1;
  TEST_ASSERT_NULL(l.list.otherHost(l.now, 9, 91));  // still listed, but in the mist
  TEST_ASSERT_EQUAL_UINT8(1, l.list.size());
}

void test_tables_of_other_versions_share_the_last_entry() {
  Leaves l;
  l.hearOtherVersion(-40);
  l.hearOtherVersion(-45);
  l.hear(leafOf(1, 10, 0));
  TEST_ASSERT_EQUAL_UINT8(2, l.list.size());
  TEST_ASSERT_FALSE(l.list.at(0)->otherVersion);
  TEST_ASSERT_TRUE(l.list.at(1)->otherVersion);
  l.hearOtherVersion(-45, true);
  TEST_ASSERT_EQUAL_UINT8(1, l.list.size());
  for (uint32_t i = 2; i <= 4; ++i) l.hear(leafOf(i, i * 10, 0), -60);
  l.hearOtherVersion(-61);  // the list is full: the rule of the stronger signal is the same
  TEST_ASSERT_FALSE(l.list.at(3)->otherVersion);
  l.hearOtherVersion(-59);
  TEST_ASSERT_TRUE(l.list.at(3)->otherVersion);
}

// The player reads the list while the table changes: the host has a new name, somebody is in the mist.
void test_a_listed_leaf_is_always_the_newest() {
  Leaves l;
  pet::TableFrame t = leafOf(7, 70, 2);
  l.hear(t);
  std::snprintf(t.seats[0].card.name, sizeof(t.seats[0].card.name), "MOSSY");
  t.seats[1].state = pet::SeatState::Away;
  t.epoch = 9;
  l.hear(t);
  const pet::Leaf* leaf = l.list.at(0);
  TEST_ASSERT_EQUAL_UINT8(1, l.list.size());
  TEST_ASSERT_EQUAL_STRING("MOSSY", leaf->card.name);
  TEST_ASSERT_EQUAL_UINT8(9, leaf->epoch);
  TEST_ASSERT_EQUAL_UINT8(2, leaf->seating.here());
  TEST_ASSERT_FALSE(leaf->full());
}

// Each board counts once, whatever became of it, and only an empty seat is free.
void test_the_seats_of_a_table_are_counted() {
  constexpr uint8_t kOther[6] = {2, 0, 0, 0, 0, 9};
  constexpr pet::SeatState kStates[] = {pet::SeatState::Here, pet::SeatState::Away, pet::SeatState::Held};
  pet::TableFrame t;
  for (uint8_t i = 0; i < 3; ++i) {
    t.seats[i].state = kStates[i];
    t.seats[i].mac[5] = uint8_t(i + 1);
  }
  const pet::Seating three(t);
  TEST_ASSERT_EQUAL_UINT8(1, three.free());
  TEST_ASSERT_EQUAL_UINT8(1, three.here());
  for (const pet::SeatRecord* seat = t.seats; seat < t.seats + 3; ++seat) {
    TEST_ASSERT_TRUE(three.has(seat->mac));
    TEST_ASSERT_EQUAL(seat == t.seats, three.isHere(seat->mac));
  }
  TEST_ASSERT_FALSE(three.has(kOther) || three.isHere(kOther) || three.fullFor(kOther));

  t.seatCount = 3;  // a smaller table has no fourth seat
  const pet::Seating small(t);
  TEST_ASSERT_EQUAL_UINT8(0, small.free());
  TEST_ASSERT_TRUE(small.fullFor(kOther));
  TEST_ASSERT_FALSE(small.fullFor(t.seats[2].mac));
  TEST_ASSERT_EQUAL_UINT8(0, small.missingFrom(three));
  TEST_ASSERT_EQUAL_UINT8(1, small.missingFrom(pet::Seating()));  // only who is here
}

}  // namespace

void run_leaf_tests() {
  UnitySetTestFile(__FILE__);
  RUN_TEST(test_a_leaf_is_listed_while_its_host_is_heard);
  RUN_TEST(test_a_goodbye_takes_the_leaf_off_the_list);
  RUN_TEST(test_most_guests_come_first);
  RUN_TEST(test_in_a_full_list_the_stronger_signal_wins);
  RUN_TEST(test_a_host_of_my_table_is_never_pushed_out);
  RUN_TEST(test_the_other_host_of_a_table_must_be_audible);
  RUN_TEST(test_tables_of_other_versions_share_the_last_entry);
  RUN_TEST(test_a_listed_leaf_is_always_the_newest);
  RUN_TEST(test_the_seats_of_a_table_are_counted);
}
