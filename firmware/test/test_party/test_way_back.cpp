// Feature 7: on my way to the other half of our table something goes wrong there. My friends and our own table must
// still be there for me, as they were.
#include "../pet_test_helpers.h"
#include "party_bench.h"
#include "party_suites.h"

namespace {

using namespace pet;
using namespace bench;

const TableFrame kMyHalf = tableOf({kFern, kMe, kPip}, 0, 5);

TableFrame full() { return tableOf({kOlga, 6, 7, 8}, 0, 5); }
TableFrame roomy() { return tableOf({kOlga, 6}, 0, 5); }

void pipSpeaksTo(Bench& b, uint8_t host) { b.hear(kPip, seatOf(kPip, SeatWant::Sit, nonceOf(host))); }

// FERN is gone, and I knock at OLGA. PIP will follow.
void goToOlga(Bench& b, const TableFrame& mine = kMyHalf) {
  b.sitWithFern(mine);
  b.hear(kOlga, roomy());
  pipSpeaksTo(b, kFern);
  b.hear(kFern, goodbye(mine));
  b.run(110);
  TEST_ASSERT_TRUE(b.party.state() == PartyState::Rejoining);
}

void expectHostWithPip(const Bench& b) {
  TEST_ASSERT_TRUE(b.party.hosting());
  TEST_ASSERT_EQUAL_UINT8(2, b.party.hereCount());
  TEST_ASSERT_TRUE(Seating(b.party.table()).isHere(Mac(kPip).bytes));
}

// The first frame after my knock still shows room, and only the next one is full.
void test_a_seat_that_is_gone_a_moment_later_loses_no_friend() {
  Bench b;
  goToOlga(b);
  b.hear(kOlga, roomy());
  b.run(200);
  pipSpeaksTo(b, kFern);
  b.hear(kOlga, full());
  b.run(10);
  expectHostWithPip(b);
}

// Our round has its own end, whatever OLGA plays at her table.
void test_our_round_keeps_its_end_when_we_stay() {
  TableFrame mine = kMyHalf;
  mine.phase = PartyPhase::Playing;
  mine.round = 3;
  mine.players = 0b111;
  mine.left10ms = 6000;
  for (const bool timed : {false, true}) {
    Bench b;
    goToOlga(b, mine);
    uint32_t before = 0, after = 0;
    TEST_ASSERT_TRUE(b.party.deadline(before));
    TableFrame hers = full();
    if (timed) hers.phase = PartyPhase::Supper;
    if (timed) hers.left10ms = 100;
    b.hear(kOlga, hers);
    TEST_ASSERT_TRUE(b.party.hosting());
    TEST_ASSERT_TRUE(b.party.table().phase == PartyPhase::Playing);
    TEST_ASSERT_TRUE(b.party.deadline(after));
    TEST_ASSERT_EQUAL_UINT32(before, after);
  }
}

// And hers counts once I sit there, although it is the same course of the same supper.
void test_her_end_counts_once_i_sit_with_her() {
  TableFrame mine = kMyHalf, hers = tableOf({kOlga, 6, kMe}, 0, 5);
  for (TableFrame* t : {&mine, &hers}) {
    t->phase = PartyPhase::Supper;
    t->supper = 2;
  }
  mine.left10ms = 200;
  hers.left10ms = 900;
  Bench b;
  goToOlga(b, mine);
  b.hear(kOlga, hers);
  uint32_t end = 0;
  TEST_ASSERT_TRUE(b.party.state() == PartyState::Seated && b.party.deadline(end));
  TEST_ASSERT_EQUAL_UINT32(b.now + 9000, end);
}

// OLGA falls silent before I have a seat.
void test_a_silent_half_sends_me_back_to_my_friend() {
  Bench b;
  goToOlga(b);
  for (int i = 0; i < 60 && !b.party.hosting(); ++i) {
    pipSpeaksTo(b, kFern);
    b.run(200);
  }
  expectHostWithPip(b);
}

// I keep the half and go over with PIP. He is still behind me when it turns out full.
void test_a_host_on_its_way_can_go_back_too() {
  Bench b;
  b.host({kPip});
  const uint32_t table = b.party.table().head.table;
  TableFrame hers = tableOf({kOlga, 6}, 0, 2);
  hers.head.table = table;
  b.hear(kOlga, hers);
  b.run(150);
  b.hear(kOlga, hers);
  TEST_ASSERT_TRUE(b.party.state() == PartyState::Rejoining);
  TableFrame now = tableOf({kOlga, 6, 7, 8}, 0, 2);
  now.head.table = table;
  b.hear(kOlga, now);
  expectHostWithPip(b);
  TEST_ASSERT_EQUAL_UINT8(3, b.party.table().epoch);  // newer than both, so he finds me
}

// OLGA speaks, but she does not hear me.
void test_a_half_that_does_not_hear_me_sends_me_back_to_my_friend() {
  Bench b;
  goToOlga(b);
  for (int i = 0; i < 45 && !b.party.hosting(); ++i) {
    pipSpeaksTo(b, kFern);
    b.hear(kOlga, roomy());
    b.run(200);
  }
  expectHostWithPip(b);
}

// I kept our table until now, so the seat of its host is mine. It is OLGA who is silent, or goes home.
void test_a_host_on_its_way_stays_on_its_own_seat() {
  for (const bool goes : {false, true}) {
    Bench b;
    b.host({kPip});
    TableFrame hers = tableOf({kOlga, 6}, 0, 2);
    hers.head.table = b.party.table().head.table;
    b.hear(kOlga, hers);
    b.run(150);
    b.hear(kOlga, hers);
    TEST_ASSERT_TRUE(b.party.state() == PartyState::Rejoining);
    if (goes) b.hear(kOlga, goodbye(hers));
    for (uint32_t t = 0; t < (goes ? 50u : 3000u); t += 50) {
      b.hear(kPip, seatOf(kPip, SeatWant::Sit, kMyNonce, hers.head.table));
      b.run(50);
      TEST_ASSERT_EQUAL_UINT8(2, b.party.hereCount());
    }
    TEST_ASSERT_TRUE(b.party.state() == PartyState::Rejoining);
  }
}

// PIP keeps the half that I go to. He is not one of those whom I would leave behind, so I see his table at once.
void test_the_host_that_i_go_to_is_nobody_to_wait_for() {
  Bench b;
  b.sitWithFern(kMyHalf);
  b.hear(kFern, goodbye(kMyHalf));
  b.hear(kPip, tableOf({kPip, 6, 7}, 0, 6));
  TEST_ASSERT_TRUE(b.party.state() == PartyState::Rejoining);
  TEST_ASSERT_EQUAL_UINT8(3, b.party.hereCount());
}

// 9 kept a half alone, and has gone to OLGA without a word. Its leaf is still listed.
void test_nobody_knocks_at_a_leaf_that_is_deserted() {
  Bench b;
  const TableFrame two = tableOf({kFern, kMe}, 0, 5);
  b.sitWithFern(two);
  b.hear(9, tableOf({9}, 0, 5));
  b.run(20);
  b.hear(9, seatOf(9, SeatWant::Knock, nonceOf(kOlga)));
  b.hear(kOlga, tableOf({kOlga, 6, 7, 9}, 0, 5));
  b.hear(kFern, goodbye(two));
  b.run(110);
  b.hear(kOlga, tableOf({kOlga, 6, 7, 9}, 0, 5));
  TEST_ASSERT_TRUE(b.party.state() == PartyState::Looking);
}

// 9 was a guest of OLGA until a moment ago. Her list still says so, but 9 keeps a leaf now.
void test_a_list_that_is_old_makes_no_leaf_deserted() {
  for (const bool listLast : {true, false}) {
    Bench b;
    const TableFrame two = tableOf({kFern, kMe}, 0, 5), old = tableOf({kOlga, 6, 7, 9}, 0, 5);
    b.sitWithFern(two);
    b.hear(9, seatOf(9, SeatWant::Sit, nonceOf(kOlga)));
    if (!listLast) b.hear(kOlga, old);
    b.run(20);
    b.hear(9, tableOf({9}, 0, 5));
    b.run(20);
    if (listLast) b.hear(kOlga, old);
    b.hear(kFern, goodbye(two));
    b.run(110);
    TEST_ASSERT_TRUE(b.party.state() == PartyState::Rejoining);
    TEST_ASSERT_EQUAL_HEX32(nonceOf(9), b.party.hostKey().host);
  }
}

// FERN gave my seat away: it is not mine any more, on the way to OLGA neither.
void test_a_seat_that_is_given_away_is_not_shown_as_mine() {
  Bench b;
  b.sitWithFern(kMyHalf);
  b.hear(kOlga, tableOf({kOlga, 6, 7}, 0, 5));
  b.hear(kFern, tableOf({kFern, 8, kPip, 9}, 0, 5));
  TEST_ASSERT_TRUE(b.party.state() == PartyState::Rejoining);
  TEST_ASSERT_EQUAL_UINT8(kNoSeat, b.party.mySeat());
  TEST_ASSERT_EQUAL_UINT8(kNoSeat, b.party.seatOfMine());
  TEST_ASSERT_EQUAL_UINT8(4, b.party.hereCount());
}

// A player who joins has chosen one leaf. When that is full nobody chooses another one for it.
void test_a_newcomer_does_not_go_on_to_another_half() {
  Bench b;
  b.hear(kOlga, tableOf({kOlga, 6, 7}, 0, 5));
  TEST_ASSERT_TRUE(b.party.join(b.now, 0));
  b.hear(9, tableOf({9}, 0, 5));
  b.hear(kOlga, full());
  TEST_ASSERT_TRUE(b.party.state() == PartyState::Looking);
}

// --- who is still a friend here

// The list of OLGA is from before PIP came to us. He says himself where he sits.
void test_a_friend_that_speaks_to_my_host_is_with_us() {
  const TableFrame old = tableOf({kOlga, 6, 7, kPip}, 0, 5);
  Bench b;
  b.sitWithFern(kMyHalf);
  b.hear(kOlga, old);
  pipSpeaksTo(b, kFern);
  b.hear(kFern, goodbye(kMyHalf));
  b.run(110);
  expectHostWithPip(b);
}

// 8 keeps our half since FERN is gone, and goes as well. PIP has not spoken to 8 yet, and OLGA still keeps the seat
// that he had with her.
void test_a_friend_with_a_seat_in_the_mist_elsewhere_is_with_us() {
  const TableFrame before = tableOf({kFern, kMe, kPip, 8}, 0, 5), mine = tableOf({8, kMe, kPip}, 3, 6);
  TableFrame old = tableOf({kOlga, 6, 7, kPip}, 0, 5);
  old.seats[3].state = SeatState::Away;
  Bench b;
  b.sitWithFern(before);
  pipSpeaksTo(b, kFern);
  b.hear(kFern, goodbye(before));
  b.hear(8, mine);
  b.hear(kOlga, old);
  b.hear(8, goodbye(mine));
  b.run(110);
  expectHostWithPip(b);
}

// FERN is gone, and PIP and I have both taken over. He will come to me. OLGA has a seat for one of us only.
void test_a_friend_that_keeps_a_half_by_mistake_is_not_left() {
  Bench b;
  b.sitWithFern(kMyHalf);
  pipSpeaksTo(b, kFern);
  b.hear(kFern, goodbye(kMyHalf));
  b.run(110);
  TEST_ASSERT_TRUE(b.party.hosting());
  const TableFrame his = tableOf({kPip, kMe}, 2, 6);
  TableFrame hers = tableOf({kOlga, 6, 7}, 0, 9);
  for (int i = 0; i < 20; ++i) {
    b.hear(kPip, his);
    b.hear(kOlga, hers);
    b.run(200);
    TEST_ASSERT_TRUE(b.party.hosting());
  }
}

// FERN was my host, and now she is my guest.
void test_my_former_host_is_a_guest_like_any_other() {
  const TableFrame mine = tableOf({kFern, kMe}, 0, 5);
  Bench b;
  b.sitWithFern(mine);
  b.run(8200);
  TEST_ASSERT_TRUE(b.party.hosting());
  for (int i = 0; i < 20; ++i) {
    b.hear(kFern, seatOf(kFern, SeatWant::Sit, kMyNonce));
    b.hear(kOlga, tableOf({kOlga, 6, 7}, 0, 9));
    b.run(200);
    TEST_ASSERT_TRUE(b.party.hosting());
  }
  TEST_ASSERT_EQUAL_UINT8(2, b.party.hereCount());
}

// 9 is a friend of my own leaf. I visit FERN meanwhile, come home, and it is still one.
void test_a_friend_of_my_leaf_stays_one_while_i_visit_another() {
  Bench b;
  b.host({9});
  const uint32_t home = b.party.table().head.table;
  b.run(8200);  // 9 is lost
  const TableFrame two = tableOf({kFern, kMe}, 0, 5);
  b.sitWithFern(two);
  b.hear(kFern, goodbye(two));
  b.hear(kOlga, tableOf({kOlga, 6, 7, 8}, 0, 6));
  TEST_ASSERT_TRUE(b.party.state() == PartyState::Looking);
  b.party.setLeaf(b.now);
  b.run(400);  // first the three Leaves, then my table with my new nonce
  TEST_ASSERT_EQUAL_HEX32(home, b.party.table().head.table);
  TableFrame other = tableOf({kPip, 6, 7}, 0, 1);
  other.head.table = home;
  b.hear(kPip, other);
  for (const uint8_t board : {8, 9}) {
    b.hear(board, seatOf(board, SeatWant::Knock, b.party.table().head.from, home));
    TEST_ASSERT_EQUAL(board == 9, Seating(b.party.table()).has(Mac(board).bytes));
  }
}

}  // namespace

void run_way_back_tests() {
  UnitySetTestFile(__FILE__);
  RUN_TEST(test_a_seat_that_is_gone_a_moment_later_loses_no_friend);
  RUN_TEST(test_our_round_keeps_its_end_when_we_stay);
  RUN_TEST(test_her_end_counts_once_i_sit_with_her);
  RUN_TEST(test_a_silent_half_sends_me_back_to_my_friend);
  RUN_TEST(test_a_host_on_its_way_can_go_back_too);
  RUN_TEST(test_a_half_that_does_not_hear_me_sends_me_back_to_my_friend);
  RUN_TEST(test_a_host_on_its_way_stays_on_its_own_seat);
  RUN_TEST(test_the_host_that_i_go_to_is_nobody_to_wait_for);
  RUN_TEST(test_a_list_that_is_old_makes_no_leaf_deserted);
  RUN_TEST(test_nobody_knocks_at_a_leaf_that_is_deserted);
  RUN_TEST(test_a_seat_that_is_given_away_is_not_shown_as_mine);
  RUN_TEST(test_a_newcomer_does_not_go_on_to_another_half);
  RUN_TEST(test_a_friend_that_speaks_to_my_host_is_with_us);
  RUN_TEST(test_a_friend_with_a_seat_in_the_mist_elsewhere_is_with_us);
  RUN_TEST(test_a_friend_that_keeps_a_half_by_mistake_is_not_left);
  RUN_TEST(test_a_friend_of_my_leaf_stays_one_while_i_visit_another);
  RUN_TEST(test_my_former_host_is_a_guest_like_any_other);
}
