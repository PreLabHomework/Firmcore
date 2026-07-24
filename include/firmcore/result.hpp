#pragma once

#include <type_traits>

#include "firmcore/assert.hpp"

namespace fc {

// Result<T, E>: a minimal expected-like sum type for exception-free firmware.
//
// Embedded constraints, enforced at compile time:
//   * T and E must be trivially destructible (no hidden dtor cost, trivial copies)
//   * T and E must be distinct types (enables unambiguous implicit construction)
//
// Typical use:
//   fc::Result<size_t, CobsError> encode(...);
//   auto r = encode(...);
//   if (!r) { handle(r.error()); }
//   use(r.value());
template <typename T, typename E>
class [[nodiscard]] Result {
  static_assert(!std::is_same_v<T, E>, "Result requires distinct value and error types");
  static_assert(std::is_trivially_destructible_v<T> && std::is_trivially_destructible_v<E>,
                "Result requires trivially destructible types (embedded constraint)");

 public:
  constexpr Result(T value) : value_(value), ok_(true) {}  // NOLINT: implicit by design
  constexpr Result(E error) : error_(error), ok_(false) {} // NOLINT: implicit by design

  [[nodiscard]] constexpr bool has_value() const { return ok_; }
  constexpr explicit operator bool() const { return ok_; }

  [[nodiscard]] constexpr T value() const {
    FIRMCORE_ASSERT(ok_);
    return value_;
  }

  [[nodiscard]] constexpr E error() const {
    FIRMCORE_ASSERT(!ok_);
    return error_;
  }

  [[nodiscard]] constexpr T value_or(T fallback) const { return ok_ ? value_ : fallback; }

 private:
  union {
    T value_;
    E error_;
  };
  bool ok_;
};

}  // namespace fc
