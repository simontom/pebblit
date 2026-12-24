// Feature 7: which frames count. Every sender is known by MAC and nonce, and only its newer frames are used.
#include <unity.h>

#include <initializer_list>

#include "party_lists.h"
#include "party_suites.h"

namespace {

constexpr uint8_t kMoss[6] = {2, 0, 0, 0, 0, 1}, kFern[6] = {2, 0, 0, 0, 0, 2};
constexpr uint32_t kMossNonce = 0x1111, kFernNonce = 0x2222, kTable = 0x7AB1E;
constexpr pet::SeatRecord kNoTable[pet::kWireSeats] = {};

struct Senders {
  pet::SenderList list;
  uint32_t now = 1000;
  bool hear(const uint8_t (&mac)[6], uint32_t nonce, uint16_t seq) {
    return list.accept(now, now, mac, {seq, kTable, nonce}, kNoTable);
  }
};

void test_a_frame_counts_once() {
  Senders s;
  TEST_ASSERT_TRUE(s.hear(kMoss, kMossNonce, 10));
  TEST_ASSERT_FALSE(s.hear(kMoss, kMossNonce, 10));  // a duplicate
  TEST_ASSERT_TRUE(s.hear(kMoss, kMossNonce, 12));
  TEST_ASSERT_FALSE(s.hear(kMoss, kMossNonce, 11));  // overtaken on the way
  TEST_ASSERT_TRUE(s.hear(kFern, kFernNonce, 11));   // everybody counts for itself
}

void test_the_frame_counter_wraps() {
  Senders s;
  TEST_ASSERT_TRUE(s.hear(kMoss, kMossNonce, 0xFFFF));
  TEST_ASSERT_TRUE(s.hear(kMoss, kMossNonce, 0));
  TEST_ASSERT_FALSE(s.hear(kMoss, kMossNonce, 0xFFFE));
}

void test_a_nonce_belongs_to_one_board() {
  Senders s;
  TEST_ASSERT_TRUE(s.hear(kMoss, kMossNonce, 10));
  TEST_ASSERT_FALSE(s.hear(kFern, kMossNonce, 11));
  TEST_ASSERT_TRUE(s.hear(kMoss, kMossNonce, 11));  // and stays with it
}

void test_a_nonce_that_left_is_never_heard_again() {
  Senders s;
  s.hear(kMoss, kMossNonce, 10);
  TEST_ASSERT_FALSE(s.list.gone(kMossNonce));
  s.list.markGone(kMossNonce);
  TEST_ASSERT_TRUE(s.list.gone(kMossNonce));
  TEST_ASSERT_FALSE(s.hear(kMoss, kMossNonce, 11));
  TEST_ASSERT_TRUE(s.hear(kMoss, kMossNonce + 1, 0));  // the board is back at once with a new one
  TEST_ASSERT_FALSE(s.list.gone(kFernNonce));          // never heard of
}

// A board that lost its power draws a new nonce. Its old one must be quiet first, or a replay could unseat it.
void test_a_restarted_board_waits_until_its_old_nonce_is_quiet() {
  Senders s;
  s.hear(kMoss, kMossNonce, 10);
  s.now += 2499;
  TEST_ASSERT_FALSE(s.hear(kMoss, kMossNonce + 1, 0));
  TEST_ASSERT_FALSE(s.list.gone(kMossNonce));
  s.now += 1;
  TEST_ASSERT_TRUE(s.hear(kMoss, kMossNonce + 1, 0));
  TEST_ASSERT_TRUE(s.list.gone(kMossNonce));
  TEST_ASSERT_FALSE(s.hear(kMoss, kMossNonce, 11));
}

// Eight senders are remembered. A ninth takes the place of the one heard longest ago, but nobody who sits at my
// table is ever forgotten: a flood of strangers must not wipe out what is known about a friend.
void test_a_full_list_forgets_the_stranger_heard_longest_ago() {
  Senders s;
  pet::SeatRecord seats[pet::kWireSeats] = {};
  seats[1].state = pet::SeatState::Here;
  seats[1].nonce = kMossNonce;
  s.hear(kMoss, kMossNonce, 10);  // the oldest of all
  for (uint8_t i = 1; i <= 7; ++i) {
    s.now += 10;
    const uint8_t mac[6] = {2, 0, 0, 0, 1, i};
    TEST_ASSERT_TRUE(s.hear(mac, i, 10));
  }
  s.now += 10;
  TEST_ASSERT_TRUE(s.list.accept(s.now, s.now, kFern, {10, kTable, kFernNonce}, seats));
  TEST_ASSERT_FALSE(s.hear(kMoss, kMossNonce, 10));  // still known
  const uint8_t second[6] = {2, 0, 0, 0, 1, 2}, first[6] = {2, 0, 0, 0, 1, 1};
  TEST_ASSERT_FALSE(s.hear(second, 2, 10));
  TEST_ASSERT_TRUE(s.hear(first, 1, 10));  // forgotten, so its old number counts again
}

void test_loss_is_counted_from_the_gaps() {
  Senders s;
  s.hear(kMoss, kMossNonce, 0xFFFE);
  TEST_ASSERT_EQUAL_UINT8(0, s.list.lossPercent(kMossNonce));
  s.hear(kMoss, kMossNonce, 0xFFFF);
  s.hear(kMoss, kMossNonce, 1);  // 0 is missing
  TEST_ASSERT_EQUAL_UINT8(25, s.list.lossPercent(kMossNonce));  // 1 of 4
  s.hear(kMoss, kMossNonce, 1);  // a duplicate counts for nothing
  s.hear(kMoss, kMossNonce, 6);  // 2 to 5 are missing
  TEST_ASSERT_EQUAL_UINT8(55, s.list.lossPercent(kMossNonce));  // 5 of 9
  TEST_ASSERT_EQUAL_UINT8(0, s.list.lossPercent(kFernNonce));   // never heard of
}

// Ten minutes of silence are up to 10,000 frames. Long before the counter could lap itself it starts afresh, or a
// board back from a long walk would be taken for its own past.
void test_after_a_long_silence_any_number_counts() {
  Senders s;
  s.hear(kMoss, kMossNonce, 1000);
  s.now += 599999;
  TEST_ASSERT_FALSE(s.hear(kMoss, kMossNonce, 1000 + 40000));  // reads as older
  s.now += 1;
  TEST_ASSERT_TRUE(s.hear(kMoss, kMossNonce, 1000 + 40000));
  TEST_ASSERT_EQUAL_UINT8(0, s.list.lossPercent(kMossNonce));  // the walk is no loss
}

// I heard nobody for 4 s because I was busy myself: nobody else fell silent.
void test_my_own_deafness_is_not_their_silence() {
  Senders s;
  s.hear(kMoss, kMossNonce, 10);
  s.now += 5000;
  s.list.moveUp(s.now, 4000);
  TEST_ASSERT_FALSE(s.hear(kMoss, kMossNonce + 1, 0));  // heard 1 s ago, so to say
  s.now += 1500;
  TEST_ASSERT_TRUE(s.hear(kMoss, kMossNonce + 1, 0));
}

void test_the_signal_is_that_of_the_last_frame() {
  Senders s;
  s.hear(kMoss, kMossNonce, 10);
  s.list.noteSignal(kMossNonce, -70);
  s.hear(kFern, kFernNonce, 10);
  s.list.noteSignal(kFernNonce, -40);
  TEST_ASSERT_EQUAL_INT8(-70, s.list.rssi(kMossNonce));
  s.list.noteSignal(kMossNonce, -90);
  TEST_ASSERT_EQUAL_INT8(-90, s.list.rssi(kMossNonce));
  TEST_ASSERT_EQUAL_INT8(-40, s.list.rssi(kFernNonce));
  TEST_ASSERT_EQUAL_INT8(0, s.list.rssi(0x3333));  // never heard of
}

}  // namespace

void run_sender_tests() {
  UnitySetTestFile(__FILE__);
  RUN_TEST(test_a_frame_counts_once);
  RUN_TEST(test_the_frame_counter_wraps);
  RUN_TEST(test_a_nonce_belongs_to_one_board);
  RUN_TEST(test_a_nonce_that_left_is_never_heard_again);
  RUN_TEST(test_a_restarted_board_waits_until_its_old_nonce_is_quiet);
  RUN_TEST(test_a_full_list_forgets_the_stranger_heard_longest_ago);
  RUN_TEST(test_loss_is_counted_from_the_gaps);
  RUN_TEST(test_after_a_long_silence_any_number_counts);
  RUN_TEST(test_my_own_deafness_is_not_their_silence);
  RUN_TEST(test_the_signal_is_that_of_the_last_frame);
}
