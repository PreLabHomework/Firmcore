#pragma once

#include <concepts>
#include <cstddef>
#include <new>
#include <type_traits>
#include <utility>

#include "firmcore/assert.hpp"

namespace fc {

// StaticFunction<R(Args...), Capacity>: a type-erased callable with inline
// storage. Does what std::function does for small callables, with zero heap
// use, which is why std::function is banned in most firmware codebases and
// this is not.
//
// Embedded constraints, enforced at compile time:
//   * the callable must fit in Capacity bytes
//   * the callable must be trivially copyable (copying the wrapper is then a
//     plain byte copy: no virtual dispatch, no manager function, no dtor)
template <typename Signature, size_t Capacity = 16>
class StaticFunction;

template <typename R, typename... Args, size_t Capacity>
class StaticFunction<R(Args...), Capacity> {
 public:
  StaticFunction() = default;

  template <typename F>
    requires(!std::same_as<std::decay_t<F>, StaticFunction> &&
             std::is_invocable_r_v<R, std::decay_t<F>&, Args...>)
  StaticFunction(F&& f) {  // NOLINT: implicit by design
    using Fn = std::decay_t<F>;
    static_assert(sizeof(Fn) <= Capacity,
                  "callable too large: raise Capacity or capture less");
    static_assert(alignof(Fn) <= alignof(std::max_align_t));
    static_assert(std::is_trivially_copyable_v<Fn>,
                  "StaticFunction requires trivially copyable callables");
    ::new (static_cast<void*>(storage_)) Fn(std::forward<F>(f));
    invoke_ = [](void* storage, Args... args) -> R {
      return (*static_cast<Fn*>(storage))(static_cast<Args&&>(args)...);
    };
  }

  R operator()(Args... args) {
    FIRMCORE_ASSERT(invoke_ != nullptr);
    return invoke_(storage_, static_cast<Args&&>(args)...);
  }

  [[nodiscard]] explicit operator bool() const { return invoke_ != nullptr; }
  void reset() { invoke_ = nullptr; }

 private:
  alignas(std::max_align_t) unsigned char storage_[Capacity]{};
  R (*invoke_)(void*, Args...) = nullptr;
};

}  // namespace fc
