#pragma once

#include <concepts>
#include <cstddef>
#include <cstdint>
#include <span>

#include "firmcore/assert.hpp"

namespace fc {

// Endian-explicit integer serialization for wire formats and register maps.
// Implemented with shifts (not memcpy or casts), so the code is byte-order
// independent by construction and fully constexpr.

template <std::unsigned_integral T>
constexpr void store_le(std::span<uint8_t> dst, T v) {
  FIRMCORE_ASSERT(dst.size() >= sizeof(T));
  for (size_t i = 0; i < sizeof(T); ++i) {
    dst[i] = static_cast<uint8_t>(v >> (8 * i));
  }
}

template <std::unsigned_integral T>
constexpr void store_be(std::span<uint8_t> dst, T v) {
  FIRMCORE_ASSERT(dst.size() >= sizeof(T));
  for (size_t i = 0; i < sizeof(T); ++i) {
    dst[i] = static_cast<uint8_t>(v >> (8 * (sizeof(T) - 1 - i)));
  }
}

template <std::unsigned_integral T>
constexpr T load_le(std::span<const uint8_t> src) {
  FIRMCORE_ASSERT(src.size() >= sizeof(T));
  T v = 0;
  for (size_t i = 0; i < sizeof(T); ++i) {
    v = static_cast<T>(v | (static_cast<T>(src[i]) << (8 * i)));
  }
  return v;
}

template <std::unsigned_integral T>
constexpr T load_be(std::span<const uint8_t> src) {
  FIRMCORE_ASSERT(src.size() >= sizeof(T));
  T v = 0;
  for (size_t i = 0; i < sizeof(T); ++i) {
    v = static_cast<T>((v << 8) | src[i]);
  }
  return v;
}

}  // namespace fc
