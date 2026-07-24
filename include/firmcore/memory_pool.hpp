// firmcore/memory_pool.hpp
// Fixed-block memory pool: the embedded answer to "we need dynamic allocation
// but malloc is banned." O(1) allocate and free, zero fragmentation by
// construction, storage lives inside the object.
//
// The free list is stored as uint16_t indices inside the free blocks
// themselves (no extra memory, no pointers to corrupt across overflows).
#pragma once

#include <cstddef>
#include <cstdint>
#include <new>

#include "firmcore/assert.hpp"

namespace fc {

template <size_t BlockSize, size_t NumBlocks, size_t Alignment = alignof(std::max_align_t)>
class FixedBlockPool {
  static_assert(BlockSize >= sizeof(uint16_t), "block must hold a free-list index");
  static_assert(NumBlocks >= 1 && NumBlocks < 0xFFFF, "index space is uint16_t");
  static_assert((Alignment & (Alignment - 1)) == 0, "alignment must be a power of two");

 public:
  FixedBlockPool() {
    for (uint16_t i = 0; i < NumBlocks; ++i) {
      next_index(i) = static_cast<uint16_t>(i + 1);
    }
    next_index(NumBlocks - 1) = kEnd;
    head_ = 0;
  }

  FixedBlockPool(const FixedBlockPool&) = delete;
  FixedBlockPool& operator=(const FixedBlockPool&) = delete;

  // Returns nullptr when exhausted. Never blocks, never fragments.
  void* allocate() {
    if (head_ == kEnd) return nullptr;
    const uint16_t idx = head_;
    head_ = next_index(idx);
    ++in_use_;
    return block_ptr(idx);
  }

  void deallocate(void* p) {
    if (p == nullptr) return;
    FIRMCORE_ASSERT(owns(p));
    const auto idx = index_of(p);
    next_index(idx) = head_;
    head_ = idx;
    --in_use_;
  }

  // Typed convenience: placement-construct into a block.
  template <typename T, typename... Args>
  T* create(Args&&... args) {
    static_assert(sizeof(T) <= BlockSize, "T does not fit in a block");
    static_assert(alignof(T) <= Alignment, "T is over-aligned for this pool");
    void* p = allocate();
    if (p == nullptr) return nullptr;
    return ::new (p) T(static_cast<Args&&>(args)...);
  }

  template <typename T>
  void destroy(T* obj) {
    if (obj == nullptr) return;
    obj->~T();
    deallocate(obj);
  }

  bool owns(const void* p) const {
    const auto* b = static_cast<const unsigned char*>(p);
    if (b < storage_ || b >= storage_ + sizeof(storage_)) return false;
    return static_cast<size_t>(b - storage_) % kStride == 0;
  }

  size_t in_use() const { return in_use_; }
  size_t available() const { return NumBlocks - in_use_; }
  static constexpr size_t capacity() { return NumBlocks; }
  static constexpr size_t block_size() { return BlockSize; }

 private:
  static constexpr uint16_t kEnd = 0xFFFF;
  static constexpr size_t kStride =
      (BlockSize + Alignment - 1) / Alignment * Alignment;

  unsigned char* block_ptr(uint16_t idx) { return storage_ + kStride * idx; }
  uint16_t index_of(const void* p) const {
    return static_cast<uint16_t>(
        (static_cast<const unsigned char*>(p) - storage_) / kStride);
  }
  uint16_t& next_index(uint16_t idx) {
    return *::new (static_cast<void*>(storage_ + kStride * idx)) uint16_t;
  }

  alignas(Alignment) unsigned char storage_[kStride * NumBlocks] = {};
  uint16_t head_ = kEnd;
  size_t in_use_ = 0;
};

}  // namespace fc
