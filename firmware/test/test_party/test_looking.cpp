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

void test_a_flood_of_frames_does_not_hold_the_loop_up() {
  struct Frame {
    uint8_t mac[6], data[kFrameMax];
    uint32_t rxMs;
    size_t len;
    int8_t rssi;
  };
  Bench b;
  int taken = 0;
  const auto flood = [&](Frame& frame) {
    TableFrame t = tableOf({kFern});
    t.head.seq = uint16_t(++taken);
    std::memcpy(frame.mac, Mac(kFern).bytes, sizeof(frame.mac));
    frame.rxMs = b.now;
    frame.len = encode(t, frame.data, sizeof(frame.data));
    return taken < 1000;
  };
  Frame frame = {};
  takeFrames(b.now, b.party, frame, flood);
  TEST_ASSERT_EQUAL_INT(16, taken);
  TEST_ASSERT_EQUAL_UINT8(1, b.party.leaves().size());
}

// The next visit may be weeks later: nothing of the last one is near any more.
void test_after_the_visit_no_leaf_is_near() {
  Bench b;
  b.hear(kFern, tableOf({kFern}));
  b.hear(kPip, seatOf(kPip, SeatWant::Sit, nonceOf(kFern)));
  b.party.leave(b.now);
  b.run(300);
  TEST_ASSERT_TRUE(b.party.state() == PartyState::Off);
  TEST_ASSERT_FALSE(b.party.leafNear(b.now + 0x80000001u));
  TEST_ASSERT_EQUAL_UINT8(0, b.party.leaves().size());
}

// On the list, after the visit and while I knock there is no seat of mine, and no course that ends.
void test_without_a_table_there_is_no_seat_and_no_end() {
  TableFrame t = tableOf({kFern, kMe});
  t.phase = PartyPhase::Supper;
  t.left10ms = 6000;
  uint32_t end = 0;
  Bench b;
  b.sitWithFern(t);
  TEST_ASSERT_TRUE(b.party.deadline(end));
  t.seats[1] = recordOf(kPip);
  t.seats[2] = recordOf(kOlga);
  t.seats[3] = recordOf(9);
  b.hear(kFern, t);  // full without me
  TEST_ASSERT_TRUE(b.party.state() == PartyState::Looking);
  TEST_ASSERT_EQUAL_UINT8(kNoSeat, b.party.mySeat());
  TEST_ASSERT_FALSE(b.party.deadline(end));

  Bench c;
  c.host();
  TEST_ASSERT_TRUE(c.party.setPhase(c.now, PartyPhase::Supper, 60000));
  c.party.leave(c.now);
  c.run(300);
  TEST_ASSERT_TRUE(c.party.state() == PartyState::Off);
  TEST_ASSERT_FALSE(c.party.deadline(end));

  Bench d;
  d.host();
  TEST_ASSERT_TRUE(d.party.setPhase(d.now, PartyPhase::Supper, 60000));
  d.joinFern(tableOf({kFern}));
  TEST_ASSERT_FALSE(d.party.deadline(end));
}

}  // namespace

void run_looking_tests() {
  UnitySetTestFile(__FILE__);
  RUN_TEST(test_my_own_echo_is_nobody);
  RUN_TEST(test_a_table_i_cannot_read_needs_the_same_version);
  RUN_TEST(test_a_silent_leaf_leaves_the_list);
  RUN_TEST(test_a_guest_tells_that_a_leaf_is_near);
  RUN_TEST(test_a_leaf_that_said_goodbye_is_not_listed_again);
  RUN_TEST(test_a_flood_of_frames_does_not_hold_the_loop_up);
  RUN_TEST(test_after_the_visit_no_leaf_is_near);
  RUN_TEST(test_without_a_table_there_is_no_seat_and_no_end);
}
