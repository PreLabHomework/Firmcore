#include <cstdint>

#include "firmcore/memory_pool.hpp"
#include "microtest.hpp"

namespace {

struct Widget {
  int a;
  int b;
  static int alive;
  Widget(int x, int y) : a(x), b(y) { ++alive; }
  ~Widget() { --alive; }
};
int Widget::alive = 0;

MT_TEST(pool_alloc_exhaust_free_cycle) {
  fc::FixedBlockPool<16, 4> pool;
  MT_CHECK(pool.available() == 4);

  void* p[4] = {};
  for (auto& q : p) {
    q = pool.allocate();
    MT_CHECK(q != nullptr);
    MT_CHECK(pool.owns(q));
  }
  MT_CHECK(pool.in_use() == 4);
  MT_CHECK(pool.allocate() == nullptr);  // exhausted, no UB, no wraparound

  pool.deallocate(p[2]);
  MT_CHECK(pool.available() == 1);
  void* r = pool.allocate();
  MT_CHECK(r == p[2]);  // LIFO reuse of the freed block
}

MT_TEST(pool_blocks_are_distinct_and_writable) {
  fc::FixedBlockPool<8, 8> pool;
  uint8_t* blocks[8] = {};
  for (size_t i = 0; i < 8; ++i) {
    blocks[i] = static_cast<uint8_t*>(pool.allocate());
    for (size_t b = 0; b < 8; ++b) blocks[i][b] = static_cast<uint8_t>(i);
  }
  // No block overlaps another: every byte still holds its owner's pattern.
  for (size_t i = 0; i < 8; ++i) {
    for (size_t b = 0; b < 8; ++b) MT_CHECK(blocks[i][b] == static_cast<uint8_t>(i));
  }
}

MT_TEST(pool_alignment_honored) {
  fc::FixedBlockPool<12, 3, 16> pool;
  for (int i = 0; i < 3; ++i) {
    void* p = pool.allocate();
    MT_CHECK(reinterpret_cast<uintptr_t>(p) % 16 == 0);
  }
}

MT_TEST(pool_typed_create_destroy) {
  fc::FixedBlockPool<sizeof(Widget), 2> pool;
  Widget::alive = 0;
  Widget* w1 = pool.create<Widget>(1, 2);
  Widget* w2 = pool.create<Widget>(3, 4);
  MT_CHECK(w1 != nullptr && w2 != nullptr);
  MT_CHECK(Widget::alive == 2);
  MT_CHECK(w1->a == 1 && w2->b == 4);
  MT_CHECK(pool.create<Widget>(5, 6) == nullptr);  // exhausted returns null
  pool.destroy(w1);
  MT_CHECK(Widget::alive == 1);
  pool.destroy(w2);
  MT_CHECK(Widget::alive == 0);
  MT_CHECK(pool.available() == 2);
}

MT_TEST(pool_owns_rejects_foreign_pointers) {
  fc::FixedBlockPool<16, 2> pool;
  int local = 0;
  MT_CHECK(!pool.owns(&local));
  MT_CHECK(!pool.owns(nullptr));
}

}  // namespace
