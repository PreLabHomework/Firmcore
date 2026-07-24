#pragma once

#include <atomic>
#include <cstddef>
#include <type_traits>

namespace fc {

// Single-producer single-consumer lock-free ring buffer.
//
// The canonical firmware pattern: one ISR (or one thread) produces, the main
// loop (or one other thread) consumes, with no locks and no dynamic memory.
//
// Design notes:
//   * Capacity must be a power of two: index wrap becomes a single AND mask.
//   * Head and tail are monotonically increasing counters; `head - tail`
//     is the element count and is correct across unsigned wraparound.
//   * Producer publishes with release, consumer observes with acquire, so a
//     popped element is always fully written (correct on ARM's weak memory
//     model, not just x86).
//   * T must be trivially copyable: elements are moved with plain assignment,
//     safe to use from interrupt context.
template <typename T, size_t Capacity>
class SpscRingBuffer {
  static_assert(Capacity >= 2 && (Capacity & (Capacity - 1)) == 0,
                "Capacity must be a power of two >= 2");
  static_assert(std::is_trivially_copyable_v<T>,
                "SpscRingBuffer requires trivially copyable T (ISR safety)");

 public:
  // Producer side. Returns false if the buffer is full.
  bool try_push(const T& value) {
    const size_t head = head_.load(std::memory_order_relaxed);
    const size_t tail = tail_.load(std::memory_order_acquire);
    if (head - tail == Capacity) {
      return false;
    }
    buffer_[head & kMask] = value;
    head_.store(head + 1, std::memory_order_release);
    return true;
  }

  // Consumer side. Returns false if the buffer is empty.
  bool try_pop(T& out) {
    const size_t tail = tail_.load(std::memory_order_relaxed);
    const size_t head = head_.load(std::memory_order_acquire);
    if (head == tail) {
      return false;
    }
    out = buffer_[tail & kMask];
    tail_.store(tail + 1, std::memory_order_release);
    return true;
  }

  // Approximate under concurrency; exact when the other side is idle.
  [[nodiscard]] size_t size() const {
    return head_.load(std::memory_order_acquire) - tail_.load(std::memory_order_acquire);
  }

  [[nodiscard]] bool empty() const { return size() == 0; }
  [[nodiscard]] bool full() const { return size() == Capacity; }
  [[nodiscard]] static constexpr size_t capacity() { return Capacity; }

 private:
  static constexpr size_t kMask = Capacity - 1;

  T buffer_[Capacity]{};
  std::atomic<size_t> head_{0};
  std::atomic<size_t> tail_{0};
};

}  // namespace fc
