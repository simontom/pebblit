// Feature 7: the ring that carries radio frames from the WiFi task to the loop.
#include <unity.h>

#include <atomic>

#ifdef ARDUINO
#include <Arduino.h>
#else
#include <chrono>
#include <thread>
#endif

#include "party_suites.h"
#include "spsc_ring.h"

namespace {

#ifdef ARDUINO
void passTurn() { taskYIELD(); }
uint32_t nowMs() { return millis(); }
#else
void passTurn() { std::this_thread::yield(); }
uint32_t nowMs() {
  const auto sinceBoot = std::chrono::steady_clock::now().time_since_epoch();
  return uint32_t(std::chrono::duration_cast<std::chrono::milliseconds>(sinceBoot).count());
}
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

// --- a producer beside the test: a thread on the PC, a task on the other core of the board

std::atomic<bool> g_producing{false};
std::atomic<bool> g_giveUp{false};  // ends a producer that waits for room

#ifdef ARDUINO
void producerTask(void* work) {
  reinterpret_cast<void (*)()>(work)();
  g_producing = false;
  vTaskDelete(nullptr);
}

void startProducer(void (*work)()) {
  TEST_ASSERT_EQUAL_INT(1, xPortGetCoreID());  // the consumer is the loop task, as in the firmware
  g_giveUp = false;
  g_producing = true;
  void* const arg = reinterpret_cast<void*>(work);
  TEST_ASSERT_EQUAL_INT(pdPASS, xTaskCreatePinnedToCore(producerTask, "producer", 4096, arg, 1, nullptr, 0));
}

void joinProducer() {
  g_giveUp = true;
  while (g_producing) passTurn();
}
#else
std::thread g_producer;

void startProducer(void (*work)()) {
  g_giveUp = false;
  g_producing = true;
  g_producer = std::thread([work] {
    work();
    g_producing = false;
  });
}

void joinProducer() {
  g_giveUp = true;
  g_producer.join();
}
#endif

// All words of an item are alike, so a slot that is read before it was written in full gives itself away.
struct Load {
  uint32_t words[16];
};
constexpr size_t kPlaces = 16;
using LoadRing = pet::SpscRing<Load, kPlaces>;

Load loadOf(uint32_t number) {
  Load item = {};
  for (uint32_t& word : item.words) word = number;
  return item;
}

// 0 when the item is not whole.
uint32_t numberOf(const Load& item) {
  for (uint32_t word : item.words) {
    if (word != item.words[0]) return 0;
  }
  return item.words[0];
}

#ifdef ARDUINO
constexpr uint32_t kLoads = 20000;
#else
constexpr uint32_t kLoads = 300000;
#endif
constexpr uint32_t kPatienceMs = 3000;  // an item that is not there by then is lost

LoadRing g_loads, g_clearedLoads;  // static: the loop stack of the board is small

void produceLoads() {
  for (uint32_t i = 1; i <= kLoads; ++i) {
    while (!g_loads.push(loadOf(i))) {
      if (g_giveUp) return;
      passTurn();
    }
  }
}

bool popSoon(LoadRing& ring, Load& item) {
  const uint32_t start = nowMs();
  while (!ring.pop(item)) {
    if (nowMs() - start > kPatienceMs) return false;
    passTurn();
  }
  return true;
}

// Every item arrives whole and in order. The answers wait until the producer has ended, or it would run on.
void test_ring_between_two_threads() {
  startProducer(produceLoads);
  Load item = {};
  uint32_t good = 0;
  while (good < kLoads && popSoon(g_loads, item) && numberOf(item) == good + 1) ++good;
  joinProducer();
  TEST_ASSERT_EQUAL_UINT32(kLoads, good);
}

// The radio does not wait while the loop clears the ring: even then nothing old or half written may come out.
void test_ring_clear_while_the_producer_runs() {
  startProducer([] {
    for (uint32_t i = 1; i <= kLoads; ++i) g_clearedLoads.push(loadOf(i));  // a full ring drops some
  });
  Load item = {};
  uint32_t last = 0, wrong = 0;
  for (uint32_t turn = 0; g_producing; ++turn) {
    if (turn % 4 == 0) g_clearedLoads.clear();
    if (!g_clearedLoads.pop(item)) continue;
    if (numberOf(item) <= last) ++wrong;
    last = numberOf(item);
  }
  joinProducer();
  size_t left = 0;
  while (left <= kPlaces && g_clearedLoads.pop(item)) ++left;
  TEST_ASSERT_EQUAL_UINT32(0u, wrong);
  TEST_ASSERT_LESS_OR_EQUAL_UINT32(uint32_t(kPlaces), uint32_t(left));
}

}  // namespace

void run_ring_tests() {
  UnitySetTestFile(__FILE__);
  RUN_TEST(test_ring_gives_items_back_in_order);
  RUN_TEST(test_ring_empty_gives_nothing);
  RUN_TEST(test_ring_full_drops_the_new_item);
  RUN_TEST(test_ring_clear_forgets_what_waits);
  RUN_TEST(test_ring_survives_its_counters_wrapping);
  RUN_TEST(test_ring_between_two_threads);
  RUN_TEST(test_ring_clear_while_the_producer_runs);
}
