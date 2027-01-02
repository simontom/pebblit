// Feature 7: a table in two halves, each with a host of its own. The other half is full. When the host of my half goes,
// its friends stay together, and do not knock one after the other where there is no room for them.
#include "../pet_test_helpers.h"
#include "party_bench.h"
#include "party_page.h"
#include "party_suites.h"

namespace {

using namespace pet;
using namespace bench;

const TableFrame kMyHalf = tableOf({kFern, kMe, kPip}, 0, 5);

TableFrame otherHalf(uint8_t epoch) { return tableOf({kOlga, 6, 7, 8}, 0, epoch); }

enum class Fern : uint8_t { Silent, Speaks };
enum class Pip : uint8_t { Silent, Speaks };

// While `ms` pass, OLGA speaks five times a second, and so do PIP, a guest of FERN, and FERN herself.
void listen(Bench& b, uint8_t epoch, uint32_t ms, Fern fern = Fern::Silent, Pip pip = Pip::Speaks) {
  for (uint32_t t = 0; t < ms; t += 200) {
    b.hear(kOlga, otherHalf(epoch));
    if (pip == Pip::Speaks) b.hear(kPip, seatOf(kPip, SeatWant::Sit, nonceOf(kFern)));
    if (fern == Fern::Speaks) b.hear(kFern, kMyHalf);
    b.run(200);
  }
}

void test_the_first_in_line_takes_over_beside_a_full_half() {
  for (uint8_t epoch : {4, 5, 6}) {
    Bench b;
    b.sitWithFern(kMyHalf);
    listen(b, epoch, 1000, Fern::Speaks);
    b.hear(kFern, goodbye(kMyHalf));
    listen(b, epoch, 1000);
    TEST_ASSERT_TRUE_MESSAGE(b.party.hosting(), "not the host");
    TEST_ASSERT_EQUAL_UINT8(6, b.party.table().epoch);
    TEST_ASSERT_EQUAL_UINT8(2, b.party.hereCount());  // PIP is still here
    TEST_ASSERT_EQUAL_HEX32(kTable, b.party.table().head.table);
  }
}

void test_a_silent_host_is_replaced_beside_a_full_half() {
  for (uint8_t epoch : {4, 6}) {
    Bench b;
    b.sitWithFern(kMyHalf);
    listen(b, epoch, 7600);
    TEST_ASSERT_TRUE(b.party.state() == PartyState::Seated);
    listen(b, epoch, 1000);
    TEST_ASSERT_TRUE(b.party.hosting());
  }
}

// PIP sits before me: it is his turn, and I follow him.
void test_the_second_in_line_follows_the_first() {
  const TableFrame mine = tableOf({kFern, kPip, kMe}, 0, 5);
  Bench b;
  b.sitWithFern(mine);
  listen(b, 6, 600);
  b.hear(kFern, goodbye(mine));
  listen(b, 6, 200);
  TEST_ASSERT_TRUE(b.party.state() == PartyState::Seated);
  TableFrame next = tableOf({kPip, kMe}, 1, 6);
  std::swap(next.seats[0], next.seats[2]);
  b.hear(kPip, next);
  listen(b, 6, 1000);
  TEST_ASSERT_TRUE(b.party.state() == PartyState::Seated);
  TEST_ASSERT_EQUAL_UINT8(1, b.party.table().hostSeat);
}

void test_a_half_with_room_is_still_followed() {
  Bench b;
  b.sitWithFern(kMyHalf);
  b.hear(kPip, seatOf(kPip, SeatWant::Sit, nonceOf(kFern)));
  b.hear(kOlga, tableOf({kOlga, 6}, 0, 5));
  b.hear(kFern, goodbye(kMyHalf));
  b.run(100);
  TEST_ASSERT_TRUE(b.party.state() == PartyState::Rejoining);
}

void test_a_third_half_with_room_is_found_behind_the_full_one() {
  Bench b;
  b.sitWithFern(kMyHalf);
  listen(b, 5, 200);
  b.hear(9, tableOf({9}, 0, 5));
  b.hear(kFern, goodbye(kMyHalf));
  b.run(100);
  TEST_ASSERT_TRUE(b.party.state() == PartyState::Rejoining);
  TEST_ASSERT_EQUAL_HEX32(nonceOf(9), b.party.hostKey().host);
}

// With nobody to stay for, the list of leaves is a better place than an empty leaf.
void test_who_would_be_alone_reads_that_the_leaf_is_full() {
  const TableFrame two = tableOf({kFern, kMe}, 0, 5);
  Bench b;
  b.sitWithFern(two);
  b.hear(kOlga, otherHalf(6));
  b.hear(kFern, goodbye(two));
  listen(b, 6, 600);
  TEST_ASSERT_TRUE(b.party.state() == PartyState::Looking);
}

// The table still shows PIP, but he is as silent as FERN, or has gone home before her.
void test_who_is_left_by_all_reads_that_the_leaf_is_full() {
  for (bool saysSo : {false, true}) {
    Bench b;
    b.sitWithFern(kMyHalf);
    listen(b, 6, 1000, Fern::Speaks);
    if (saysSo) b.hear(kPip, seatOf(kPip, SeatWant::Leave, nonceOf(kFern)));
    else listen(b, 6, 3000, Fern::Speaks, Pip::Silent);
    b.hear(kFern, goodbye(kMyHalf));
    listen(b, 6, 600, Fern::Silent, Pip::Silent);
    TEST_ASSERT_TRUE(b.party.state() == PartyState::Looking);
  }
}

// Nobody can have gone to a full half, so nothing has to be waited for.
void test_the_goodbye_of_the_host_is_told_at_once() {
  Bench b;
  b.sitWithFern(kMyHalf);
  listen(b, 6, 600, Fern::Speaks);
  b.hear(kFern, goodbye(kMyHalf));
  listen(b, 6, 400);
  TEST_ASSERT_TRUE(b.party.hosting());
  b.expect(PartyEventKind::Left, "FERN");
}

void test_who_has_no_seat_reads_that_the_leaf_is_full() {
  Bench b;
  b.sitWithFern(kMyHalf);
  b.hear(kFern, tableOf({kFern, kPip}, 0, 5));
  TEST_ASSERT_TRUE(b.party.state() == PartyState::Rejoining);
  b.hear(kFern, goodbye(tableOf({kFern, kPip}, 0, 5)));
  listen(b, 6, 600);
  TEST_ASSERT_TRUE(b.party.state() == PartyState::Looking);
}

// Two halves are no state to stay in: as soon as there is room, one host goes to the other.
void test_the_halves_meet_once_there_is_room() {
  Bench b;
  b.sitWithFern(kMyHalf);
  listen(b, 9, 200);
  b.hear(kFern, goodbye(kMyHalf));
  listen(b, 9, 4000);
  TEST_ASSERT_TRUE(b.party.hosting());
  for (int i = 0; i < 30; ++i) {
    b.hear(kOlga, tableOf({kOlga, 6, 7}, 0, 9));
    b.run(200);
  }
  TEST_ASSERT_TRUE(b.party.state() == PartyState::Rejoining);
}

// On the way to another host my seat is not sure, and no game can begin.
void test_no_game_is_offered_on_the_way_to_another_host() {
  Bench b;
  PartyLobby lobby{b.now};
  b.sitWithFern(kMyHalf);
  b.hear(9, tableOf({9}, 0, 5));
  TEST_ASSERT_TRUE(lobby.page(b.now, RadioState::Ready, b.party).keys[2] == PartyText::KeyPlay);
  b.hear(kFern, goodbye(kMyHalf));
  b.run(100);
  TEST_ASSERT_TRUE(b.party.state() == PartyState::Rejoining);
  TEST_ASSERT_TRUE(b.party.hereCount() > 1);
  const PartyPage page = lobby.page(b.now, RadioState::Ready, b.party);
  TEST_ASSERT_TRUE(page.keys[1] == kNoText && page.keys[2] == PartyText::KeyGlow);
  TEST_ASSERT_FALSE(b.party.seatIsSure());
}

}  // namespace

void run_full_half_tests() {
  UnitySetTestFile(__FILE__);
  RUN_TEST(test_the_first_in_line_takes_over_beside_a_full_half);
  RUN_TEST(test_a_silent_host_is_replaced_beside_a_full_half);
  RUN_TEST(test_the_second_in_line_follows_the_first);
  RUN_TEST(test_a_half_with_room_is_still_followed);
  RUN_TEST(test_a_third_half_with_room_is_found_behind_the_full_one);
  RUN_TEST(test_who_would_be_alone_reads_that_the_leaf_is_full);
  RUN_TEST(test_who_is_left_by_all_reads_that_the_leaf_is_full);
  RUN_TEST(test_the_goodbye_of_the_host_is_told_at_once);
  RUN_TEST(test_who_has_no_seat_reads_that_the_leaf_is_full);
  RUN_TEST(test_the_halves_meet_once_there_is_room);
  RUN_TEST(test_no_game_is_offered_on_the_way_to_another_host);
}
