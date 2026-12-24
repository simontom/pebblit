// Feature 7: what a board makes of the frames around it while its player looks for a leaf.
#include <unity.h>

#include "party_bench.h"
#include "party_suites.h"

namespace {

using namespace bench;

// Another board repeats what I said, or somebody replays it: from my own address, or with my nonce.
void test_my_own_echo_is_nobody() {
  Bench b;
  TableFrame t = tableOf({kMe});
  t.head.from = t.seats[0].nonce = 0x4FF;  // of my last visit
  b.hear(kMe, t);
  TEST_ASSERT_EQUAL_UINT8(0, b.party.leaves().size());
  t = tableOf({kFern});
  t.head.from = t.seats[0].nonce = kMyNonce;
  b.hear(kFern, t);
  TEST_ASSERT_EQUAL_UINT8(0, b.party.leaves().size());
  b.hear(kFern, tableOf({kFern}));
  TEST_ASSERT_EQUAL_UINT8(1, b.party.leaves().size());
}

// A table of another version, or one with more seats than this version has, cannot be joined. The player is told so.
void test_a_table_i_cannot_read_needs_the_same_version() {
  Bench b;
  uint8_t bytes[kFrameMax];
  TableFrame t = tableOf({kPip});
  t.head.seq = 1;
  const size_t len = encode(t, bytes, sizeof(bytes));
  bytes[3] = kWireVersion + 1;
  b.party.onFrame(b.now, b.now, Mac(kPip).bytes, -50, bytes, len);
  TEST_ASSERT_EQUAL_UINT8(1, b.party.leaves().size());
  TEST_ASSERT_TRUE(b.party.leaves().at(0)->otherVersion);
  TEST_ASSERT_FALSE(b.party.join(b.now, 0));

  t.head.seq = 2;
  t.goodbye = true;  // its header is the same in every version
  encode(t, bytes, sizeof(bytes));
  bytes[3] = kWireVersion + 1;
  b.party.onFrame(b.now, b.now, Mac(kPip).bytes, -50, bytes, len);
  TEST_ASSERT_EQUAL_UINT8(0, b.party.leaves().size());

  t = tableOf({kFern});
  t.seatCount = kPartyMax + 1;
  b.hear(kFern, t);
  TEST_ASSERT_EQUAL_UINT8(1, b.party.leaves().size());
  TEST_ASSERT_TRUE(b.party.leaves().at(0)->otherVersion);
}

void test_a_silent_leaf_leaves_the_list() {
  Bench b;
  b.hear(kFern, tableOf({kFern}));
  b.run(2990);
  TEST_ASSERT_EQUAL_UINT8(1, b.party.leaves().size());
  b.run(10);
  TEST_ASSERT_EQUAL_UINT8(0, b.party.leaves().size());
}

// Only a guest of somebody's leaf is in range so far: its host will be heard soon.
void test_a_guest_tells_that_a_leaf_is_near() {
  Bench b;
  TEST_ASSERT_FALSE(b.party.leafNear(b.now));
  b.hear(kPip, seatOf(kPip, SeatWant::Sit, nonceOf(kFern)));
  TEST_ASSERT_TRUE(b.party.leafNear(b.now));
  TEST_ASSERT_EQUAL_UINT8(0, b.party.leaves().size());
  b.run(2990);
  TEST_ASSERT_TRUE(b.party.leafNear(b.now));
  b.run(10);
  TEST_ASSERT_FALSE(b.party.leafNear(b.now));
  b.hear(kPip, seatOf(kPip, SeatWant::Leave, nonceOf(kFern)));
  TEST_ASSERT_FALSE(b.party.leafNear(b.now));
}

// Its goodbye is final, whatever still comes from that nonce.
void test_a_leaf_that_said_goodbye_is_not_listed_again() {
  Bench b;
  b.hear(kFern, tableOf({kFern}));
  b.hear(kFern, goodbye(tableOf({kFern})));
  TEST_ASSERT_EQUAL_UINT8(0, b.party.leaves().size());
  b.hear(kFern, tableOf({kFern}));
  TEST_ASSERT_EQUAL_UINT8(0, b.party.leaves().size());
}

}  // namespace

void run_looking_tests() {
  UnitySetTestFile(__FILE__);
  RUN_TEST(test_my_own_echo_is_nobody);
  RUN_TEST(test_a_table_i_cannot_read_needs_the_same_version);
  RUN_TEST(test_a_silent_leaf_leaves_the_list);
  RUN_TEST(test_a_guest_tells_that_a_leaf_is_near);
  RUN_TEST(test_a_leaf_that_said_goodbye_is_not_listed_again);
}
