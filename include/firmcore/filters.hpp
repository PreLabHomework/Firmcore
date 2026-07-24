#pragma once

#include <array>
#include <cstddef>
#include <cstdint>

namespace fc {

// Numeric concept satisfied by float, double, integers, and fc::Fixed.
// Filters below are written once and instantiate for any of them, so the
// same code path can be prototyped in float and shipped in Q16.
template <typename V>
concept FilterValue = requires(V a, V b) {
  { a + b } -> std::convertible_to<V>;
  { a - b } -> std::convertible_to<V>;
  { a * b } -> std::convertible_to<V>;
  V{};
};

// Exponential moving average: y += alpha * (x - y). One multiply, one state
// variable, the default first-order low-pass for sensor smoothing.
template <FilterValue V>
class Ema {
 public:
  constexpr explicit Ema(V alpha) : alpha_(alpha) {}

  constexpr V update(V x) {
    if (!initialized_) {
      y_ = x;
      initialized_ = true;
    } else {
      y_ = y_ + alpha_ * (x - y_);
    }
    return y_;
  }

  [[nodiscard]] constexpr V value() const { return y_; }
  [[nodiscard]] constexpr bool initialized() const { return initialized_; }
  constexpr void reset() {
    y_ = V{};
    initialized_ = false;
  }

 private:
  V alpha_;
  V y_{};
  bool initialized_ = false;
};

// Fixed-window moving average over the last N samples, O(1) per update.
// The running sum lives in V; keep N small enough that N * max|x| fits.
template <FilterValue V, size_t N>
  requires(N >= 1)
class MovingAverage {
 public:
  constexpr V update(V x) {
    sum_ = sum_ - window_[index_] + x;
    window_[index_] = x;
    index_ = (index_ + 1) % N;
    if (count_ < N) ++count_;
    return value();
  }

  [[nodiscard]] constexpr V value() const {
    return count_ == 0 ? V{} : sum_ / static_cast<int32_t>(count_);
  }
  [[nodiscard]] constexpr size_t count() const { return count_; }

 private:
  std::array<V, N> window_{};
  V sum_{};
  size_t index_ = 0;
  size_t count_ = 0;
};

// Threshold detector with hysteresis: asserts above `high`, releases below
// `low`. The standard cure for output chatter when a signal sits near a
// single threshold.
template <FilterValue V>
class Hysteresis {
 public:
  constexpr Hysteresis(V low, V high) : low_(low), high_(high) {}

  constexpr bool update(V x) {
    if (active_) {
      if (x < low_) active_ = false;
    } else {
      if (x > high_) active_ = true;
    }
    return active_;
  }

  [[nodiscard]] constexpr bool active() const { return active_; }

 private:
  V low_;
  V high_;
  bool active_ = false;
};

// Counting debouncer for mechanical switches and noisy digital inputs:
// the reported state only flips after `threshold` consecutive samples agree.
class Debouncer {
 public:
  constexpr explicit Debouncer(uint8_t threshold, bool initial = false)
      : threshold_(threshold), state_(initial) {}

  constexpr bool update(bool raw) {
    if (raw == state_) {
      count_ = 0;
    } else if (++count_ >= threshold_) {
      state_ = raw;
      count_ = 0;
    }
    return state_;
  }

  [[nodiscard]] constexpr bool state() const { return state_; }

 private:
  uint8_t threshold_;
  uint8_t count_ = 0;
  bool state_;
};

}  // namespace fc
