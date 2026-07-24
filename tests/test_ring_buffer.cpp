#include <cstdint>
#include <thread>

#include "firmcore/ring_buffer.hpp"
#include "microtest.hpp"

MT_TEST(ring_basic_fifo_order) {
  fc::SpscRingBuffer<int, 8> rb;
  MT_CHECK(rb.empty());
  MT_CHECK(rb.capacity() == 8);
  for (int i = 0; i < 5; ++i) MT_CHECK(rb.try_push(i));
  MT_CHECK(rb.size() == 5);
  int v = -1;
  for (int i = 0; i < 5; ++i) {
    MT_CHECK(rb.try_pop(v));
    MT_CHECK(v == i);
  }
  MT_CHECK(rb.empty());
  MT_CHECK(!rb.try_pop(v));
}

MT_TEST(ring_full_rejects_push) {
  fc::SpscRingBuffer<uint8_t, 4> rb;
  for (int i = 0; i < 4; ++i) MT_CHECK(rb.try_push(static_cast<uint8_t>(i)));
  MT_CHECK(rb.full());
  MT_CHECK(!rb.try_push(99));
  uint8_t v = 0;
  MT_CHECK(rb.try_pop(v));
  MT_CHECK(rb.try_push(99));  // slot freed, push succeeds again
}

MT_TEST(ring_index_wraparound) {
  fc::SpscRingBuffer<int, 4> rb;
  int v = 0;
  // Push/pop far more than capacity so head and tail wrap the mask many times.
  for (int i = 0; i < 1000; ++i) {
    MT_CHECK(rb.try_push(i));
    MT_CHECK(rb.try_pop(v));
    MT_CHECK(v == i);
  }
  MT_CHECK(rb.empty());
}

MT_TEST(ring_spsc_thread_stress) {
  // One producer thread, one consumer thread, 200k items. Verifies ordering
  // and completeness under real concurrency (run under ASan/UBSan in CI).
  constexpr int kItems = 200000;
  fc::SpscRingBuffer<int, 1024> rb;

  std::thread producer([&rb] {
    for (int i = 0; i < kItems; ++i) {
      while (!rb.try_push(i)) {
      }
    }
  });

  int64_t sum = 0;
  int expected_next = 0;
  bool ordered = true;
  std::thread consumer([&rb, &sum, &expected_next, &ordered] {
    int received = 0;
    int v = 0;
    while (received < kItems) {
      if (rb.try_pop(v)) {
        if (v != expected_next) ordered = false;
        ++expected_next;
        sum += v;
        ++received;
      }
    }
  });

  producer.join();
  consumer.join();

  MT_CHECK(ordered);
  MT_CHECK(expected_next == kItems);
  MT_CHECK(sum == static_cast<int64_t>(kItems) * (kItems - 1) / 2);
  MT_CHECK(rb.empty());
}
