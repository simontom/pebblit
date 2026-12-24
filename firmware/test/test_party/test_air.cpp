// Feature 7: the simulated radio is a tool, so it has to be as bad as it says, and no worse.
#include <unity.h>

#include <algorithm>

#include "party_air.h"
#include "party_suites.h"

namespace {

pet::AirPacket g_packets[64];  // static: the loop stack of the board is small

struct Air : pet::FakeAir {
  explicit Air(size_t packets = 64) : FakeAir(g_packets, packets, 1) {
    for (uint8_t i = 0; i < pet::kAirBoards; ++i) {
      const uint8_t mac[6] = {2, 0, 0, 0, 0, uint8_t(i + 1)};
      setBoard(i, mac);
    }
  }
  void say(uint8_t board, uint8_t word) { port(board).send(&word, 1); }
  // Takes everything that board has received.
  uint32_t count(uint8_t board) {
    uint32_t n = 0;
    while (receive(board, last)) ++n;
    return n;
  }
  pet::AirFrame last = {};
};

void test_air_carries_a_frame_to_everybody_else() {
  Air air;
  air.advance(500);
  air.say(1, 42);
  air.advance(520);
  TEST_ASSERT_EQUAL_UINT32(0, air.count(1));  // not to itself
  TEST_ASSERT_EQUAL_UINT32(1, air.count(0));
  TEST_ASSERT_EQUAL_UINT8(42, air.last.data[0]);
  TEST_ASSERT_EQUAL_UINT8(1, air.last.len);
  TEST_ASSERT_EQUAL_UINT8(2, air.last.mac[5]);
  TEST_ASSERT_EQUAL_UINT32(520, air.last.rxMs);
  TEST_ASSERT_EQUAL_UINT32(1, air.count(4));
}

void test_air_can_cut_one_direction() {
  Air air;
  air.cut(0, 1, true);
  air.say(0, 1);
  air.say(1, 1);
  air.advance(20);
  TEST_ASSERT_EQUAL_UINT32(0, air.count(1));
  TEST_ASSERT_EQUAL_UINT32(1, air.count(0));
  TEST_ASSERT_EQUAL_UINT32(2, air.count(2));
  air.cut(0, 1, false);
  air.say(0, 1);
  air.advance(40);
  TEST_ASSERT_EQUAL_UINT32(1, air.count(1));
}

void test_air_loses_and_doubles_as_often_as_told() {
  Air air;
  air.setQuality({30, 0, 0, 0});
  uint32_t heard = 0;
  for (uint32_t now = 1; now <= 2000; ++now) {
    air.say(0, 1);
    air.advance(now);
    heard += air.count(1);
  }
  TEST_ASSERT_UINT32_WITHIN(100, 1400, heard);
  air.setQuality({0, 20, 0, 0});
  heard = 0;
  for (uint32_t now = 2001; now <= 4000; ++now) {
    air.say(0, 1);
    air.advance(now);
    heard += air.count(1);
  }
  TEST_ASSERT_UINT32_WITHIN(100, 2400, heard);
}

void test_air_delays_and_stamps_ahead_within_the_limits() {
  Air air;
  air.setQuality({0, 0, 400, 100});
  uint32_t heard = 0, longest = 0, ahead = 0, overtaken = 0;
  uint8_t newest = 0;
  for (uint32_t i = 0; i < 100; ++i) {
    const uint32_t sentAt = i * 1000;
    air.advance(sentAt);
    air.say(0, 0);
    air.advance(sentAt + 20);
    air.say(0, 1);
    newest = 0;
    for (uint32_t now = sentAt + 20; now <= sentAt + 500; now += 20) {
      air.advance(now);
      while (air.receive(1, air.last)) {
        ++heard;
        longest = std::max(longest, now - sentAt);
        ahead = std::max(ahead, air.last.rxMs - now);
        if (air.last.data[0] < newest) ++overtaken;
        newest = std::max(newest, air.last.data[0]);
      }
    }
  }
  TEST_ASSERT_EQUAL_UINT32(200, heard);
  TEST_ASSERT_UINT32_WITHIN(60, 380, longest);  // 420 at most, and close to it once in a hundred
  TEST_ASSERT_UINT32_WITHIN(10, 90, ahead);
  TEST_ASSERT_GREATER_THAN_UINT32(20, overtaken);
}

// The receiver of a board that is busy holds 16 frames and drops the newest, like the ring behind the real radio.
void test_a_stalled_board_keeps_the_oldest_frames() {
  Air air;
  for (uint8_t i = 1; i <= 20; ++i) {
    air.say(0, i);
    air.advance(i * 20u);
    TEST_ASSERT_EQUAL_UINT32(1, air.count(2));  // the others are not held up
  }
  TEST_ASSERT_EQUAL_UINT32(16, air.count(1));
  TEST_ASSERT_EQUAL_UINT8(16, air.last.data[0]);
  TEST_ASSERT_EQUAL_UINT32(0, air.overrun());
}

void test_air_without_a_free_packet_counts_what_it_drops() {
  Air air(3);
  for (uint8_t i = 1; i <= 5; ++i) air.say(0, i);
  TEST_ASSERT_EQUAL_UINT32(2, air.overrun());
  air.advance(20);
  for (uint8_t board = 1; board < pet::kAirBoards; ++board) TEST_ASSERT_EQUAL_UINT32(3, air.count(board));
  air.say(0, 6);  // the packets are free again
  TEST_ASSERT_EQUAL_UINT32(2, air.overrun());
}

}  // namespace

void run_air_tests() {
  UnitySetTestFile(__FILE__);
  RUN_TEST(test_air_carries_a_frame_to_everybody_else);
  RUN_TEST(test_air_can_cut_one_direction);
  RUN_TEST(test_air_loses_and_doubles_as_often_as_told);
  RUN_TEST(test_air_delays_and_stamps_ahead_within_the_limits);
  RUN_TEST(test_a_stalled_board_keeps_the_oldest_frames);
  RUN_TEST(test_air_without_a_free_packet_counts_what_it_drops);
}
