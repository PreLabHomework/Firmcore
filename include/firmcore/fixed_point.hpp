#pragma once

#include <compare>
#include <cstdint>
#include <limits>

#include "firmcore/assert.hpp"

namespace fc {

// Q-format signed fixed-point number: int32_t storage, FracBits fractional
// bits, int64_t intermediates for multiply and divide. The workhorse numeric
// type for DSP on Cortex-M0/AVR class parts with no FPU.
//
// Notes:
//   * C++20 defines right shift of negative values as arithmetic shift, so
//     multiplication truncates toward negative infinity, deterministically.
//   * Default arithmetic wraps like int32 on overflow; sat_add/sat_sub give
//     explicit saturating variants for accumulation paths.
template <int FracBits>
class Fixed {
  static_assert(FracBits > 0 && FracBits < 31, "FracBits must be in [1, 30]");

 public:
  static constexpr int32_t kOneRaw = int32_t{1} << FracBits;

  constexpr Fixed() = default;

  [[nodiscard]] static constexpr Fixed from_raw(int32_t raw) {
    Fixed f;
    f.raw_ = raw;
    return f;
  }
  [[nodiscard]] static constexpr Fixed from_int(int32_t i) {
    return from_raw(i * kOneRaw);
  }
  [[nodiscard]] static constexpr Fixed from_float(float v) {
    return from_raw(static_cast<int32_t>(v * static_cast<float>(kOneRaw) +
                                         (v >= 0.0f ? 0.5f : -0.5f)));
  }

  [[nodiscard]] constexpr int32_t raw() const { return raw_; }
  [[nodiscard]] constexpr float to_float() const {
    return static_cast<float>(raw_) / static_cast<float>(kOneRaw);
  }
  [[nodiscard]] constexpr int32_t to_int() const { return raw_ >> FracBits; }

  friend constexpr Fixed operator+(Fixed a, Fixed b) { return from_raw(a.raw_ + b.raw_); }
  friend constexpr Fixed operator-(Fixed a, Fixed b) { return from_raw(a.raw_ - b.raw_); }
  friend constexpr Fixed operator-(Fixed a) { return from_raw(-a.raw_); }

  friend constexpr Fixed operator*(Fixed a, Fixed b) {
    const int64_t product = static_cast<int64_t>(a.raw_) * b.raw_;
    return from_raw(static_cast<int32_t>(product >> FracBits));
  }

  friend constexpr Fixed operator/(Fixed a, Fixed b) {
    FIRMCORE_ASSERT(b.raw_ != 0);
    const int64_t scaled = static_cast<int64_t>(a.raw_) << FracBits;
    return from_raw(static_cast<int32_t>(scaled / b.raw_));
  }

  // Division by a plain integer (window sizes, sample counts).
  friend constexpr Fixed operator/(Fixed a, int32_t d) {
    FIRMCORE_ASSERT(d != 0);
    return from_raw(a.raw_ / d);
  }

  constexpr Fixed& operator+=(Fixed b) { raw_ += b.raw_; return *this; }
  constexpr Fixed& operator-=(Fixed b) { raw_ -= b.raw_; return *this; }

  [[nodiscard]] static constexpr Fixed sat_add(Fixed a, Fixed b) {
    return from_raw(saturate(static_cast<int64_t>(a.raw_) + b.raw_));
  }
  [[nodiscard]] static constexpr Fixed sat_sub(Fixed a, Fixed b) {
    return from_raw(saturate(static_cast<int64_t>(a.raw_) - b.raw_));
  }

  [[nodiscard]] constexpr Fixed abs() const { return raw_ < 0 ? from_raw(-raw_) : *this; }

  friend constexpr auto operator<=>(Fixed a, Fixed b) = default;

 private:
  static constexpr int32_t saturate(int64_t v) {
    constexpr int64_t kMax = std::numeric_limits<int32_t>::max();
    constexpr int64_t kMin = std::numeric_limits<int32_t>::min();
    return static_cast<int32_t>(v > kMax ? kMax : (v < kMin ? kMin : v));
  }

  int32_t raw_ = 0;
};

// Q16.16: the common general-purpose format. Range about +-32768, resolution
// about 1.5e-5.
using Q16 = Fixed<16>;

}  // namespace fc
