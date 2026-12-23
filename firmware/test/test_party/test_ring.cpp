// Feature 7: the ring that carries radio frames from the WiFi task to the loop.
#include <unity.h>

#ifdef ARDUINO
#include <Arduino.h>
#else
#include <thread>
#endif

#include "party_suites.h"
#include "spsc_ring.h"

namespace {

#ifdef ARDUINO
void passTurn() { taskYIELD(); }
#else
void passTurn() { std::this_thread::yield(); }
#endif

void test_ring_gives_items_back_in_order() {
  pet::SpscRing<int, 4> ring;
  TEST_ASSERT_TRUE(ring.push(11));
  TEST_ASSERT_TRUE(ring.push(22));
  int got = 0;
  TEST_ASSERT_TRUE(ring.pop(got));
  TEST_ASSERT_EQUAL_INT(11, got);
  TEST_ASSERT_TRUE(ring.push(33));
  TEST_ASSERT_TRUE(ring.pop(got));
  TEST_ASSERT_EQUAL_INT(22, got);
  TEST_ASSERT_TRUE(ring.pop(got));
  TEST_ASSERT_EQUAL_INT(33, got);
}

void test_ring_empty_gives_nothing() {
  pet::SpscRing<int, 4> ring;
  int got = 7;
  TEST_ASSERT_FALSE(ring.pop(got));
  TEST_ASSERT_EQUAL_INT(7, got);  // left alone
  ring.push(1);
  ring.pop(got);
  TEST_ASSERT_FALSE(ring.pop(got));
}

void test_ring_full_drops_the_new_item() {
  pet::SpscRing<int, 4> ring;
  for (int i = 1; i <= 4; ++i) TEST_ASSERT_TRUE(ring.push(i));
  TEST_ASSERT_FALSE(ring.push(5));
  int got = 0;
  for (int i = 1; i <= 4; ++i) {
    TEST_ASSERT_TRUE(ring.pop(got));
    TEST_ASSERT_EQUAL_INT(i, got);
  }
  TEST_ASSERT_FALSE(ring.pop(got));
  TEST_ASSERT_TRUE(ring.push(6));  // room again
  TEST_ASSERT_TRUE(ring.pop(got));
  TEST_ASSERT_EQUAL_INT(6, got);
}

void test_ring_clear_forgets_what_waits() {
  pet::SpscRing<int, 4> ring;
  for (int i = 1; i <= 3; ++i) ring.push(i);
  ring.clear();
  int got = 0;
  TEST_ASSERT_FALSE(ring.pop(got));
  for (int i = 11; i <= 14; ++i) TEST_ASSERT_TRUE(ring.push(i));  // all four places are free again
  TEST_ASSERT_TRUE(ring.pop(got));
  TEST_ASSERT_EQUAL_INT(11, got);
}

// The counters have 16 bits: a visit of an hour takes them round several times.
void test_ring_survives_its_counters_wrapping() {
  pet::SpscRing<uint32_t, 4> ring;
  uint32_t got = 0;
  for (uint32_t i = 0; i < 0x10000u - 2u; ++i) {
    ring.push(i);
    ring.pop(got);
  }
  for (uint32_t i = 1; i <= 4; ++i) TEST_ASSERT_TRUE(ring.push(i));  // the wrap lies between them
  TEST_ASSERT_FALSE(ring.push(5));
  for (uint32_t i = 1; i <= 4; ++i) {
    TEST_ASSERT_TRUE(ring.pop(got));
    TEST_ASSERT_EQUAL_UINT32(i, got);
  }
  TEST_ASSERT_FALSE(ring.pop(got));
}

// All words of an item are alike, so a slot that is read before it was written in full gives itself away.
struct Load {
  uint32_t words[16];
};
using LoadRing = pet::SpscRing<Load, 16>;

#ifdef ARDUINO
constexpr uint32_t kLoads = 20000;
#else
constexpr uint32_t kLoads = 300000;
#endif

void produceLoads(LoadRing& ring) {
  for (uint32_t i = 1; i <= kLoads; ++i) {
    Load item = {};
    for (uint32_t& word : item.words) word = i;
    while (!ring.push(item)) passTurn();
  }
}

// How many items came out whole and in order.
uint32_t consumeLoads(LoadRing& ring) {
  uint32_t good = 0;
  for (uint32_t i = 1; i <= kLoads; ++i) {
    Load item = {};
    while (!ring.pop(item)) passTurn();
    bool whole = true;
    for (uint32_t word : item.words) whole = whole && word == i;
    if (whole) ++good;
  }
  return good;
}

LoadRing g_loads;  // static: the loop stack of the board is small

#ifdef ARDUINO
void producerTask(void*) {
  produceLoads(g_loads);
  vTaskDelete(nullptr);
}

void test_ring_between_two_threads() {
  TEST_ASSERT_EQUAL_INT(1, xPortGetCoreID());  // the consumer is the loop task, as in the firmware
  TEST_ASSERT_EQUAL_INT(pdPASS, xTaskCreatePinnedToCore(producerTask, "producer", 4096, nullptr, 1, nullptr, 0));
  TEST_ASSERT_EQUAL_UINT32(kLoads, consumeLoads(g_loads));
}
#else
void test_ring_between_two_threads() {
  std::thread producer([] { produceLoads(g_loads); });
  const uint32_t good = consumeLoads(g_loads);
  producer.join();
  TEST_ASSERT_EQUAL_UINT32(kLoads, good);
}
#endif

}  // namespace

void run_ring_tests() {
  UnitySetTestFile(__FILE__);
  RUN_TEST(test_ring_gives_items_back_in_order);
  RUN_TEST(test_ring_empty_gives_nothing);
  RUN_TEST(test_ring_full_drops_the_new_item);
  RUN_TEST(test_ring_clear_forgets_what_waits);
  RUN_TEST(test_ring_survives_its_counters_wrapping);
  RUN_TEST(test_ring_between_two_threads);
}
