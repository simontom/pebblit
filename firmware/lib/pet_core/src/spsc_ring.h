// Fixed queue from one producer thread to one consumer thread, without a lock. Pure C++17.
// Friend visits: the radio callback (WiFi task, core 0) pushes frames, the loop (core 1) takes them out.
#pragma once
#include <atomic>
#include <cstddef>
#include <cstdint>

namespace pet {

template <class T, size_t N>
class SpscRing {
  static_assert(N > 0 && N <= 0x8000 && (N & (N - 1)) == 0, "a power of two, or the slots jump at the counters' wrap");

 public:
  // Producer only. False: the ring is full and the new item is dropped.
  bool push(const T& item) {
    const uint16_t head = head_.load(std::memory_order_relaxed);
    if (uint16_t(head - tail_.load(std::memory_order_acquire)) == N) return false;
    slots_[head % N] = item;
    head_.store(uint16_t(head + 1), std::memory_order_release);  // only now may the consumer read the slot
    return true;
  }

  // Consumer only. False: nothing is waiting and `out` is left alone.
  bool pop(T& out) {
    const uint16_t tail = tail_.load(std::memory_order_relaxed);
    if (tail == head_.load(std::memory_order_acquire)) return false;
    out = slots_[tail % N];
    tail_.store(uint16_t(tail + 1), std::memory_order_release);  // only now may the producer reuse the slot
    return true;
  }

  // Consumer only: forgets what is waiting. The producer's counter is never reset, so a push that is still
  // running at that moment leaves at most one stale item behind.
  void clear() { tail_.store(head_.load(std::memory_order_acquire), std::memory_order_release); }

 private:
  std::atomic<uint16_t> head_{0}, tail_{0};  // items ever pushed and popped, mod 65536
  T slots_[N] = {};
};

}  // namespace pet
