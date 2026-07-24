#pragma once

#include <array>
#include <cstddef>
#include <cstdint>

#include "firmcore/result.hpp"
#include "firmcore/static_function.hpp"

namespace fc {

// Cooperative periodic scheduler: a fixed task table driven by a millisecond
// (or any) tick counter. The main-loop pattern for systems that do not need
// an RTOS, and the "superloop, done properly" answer in interviews.
//
// Design notes:
//   * Due-time comparison uses signed subtraction, so it is correct across
//     uint32_t tick wraparound (every ~49.7 days at 1 kHz).
//   * A late task runs once and is rescheduled from `now` (no catch-up
//     bursts after a long blocking section).
//   * Task callables are StaticFunction: no heap, trivially copyable.
template <size_t MaxTasks>
class Scheduler {
 public:
  using TaskFn = StaticFunction<void(), 24>;
  using TaskId = uint8_t;

  enum class Error : uint8_t {
    kTableFull,
    kBadPeriod,
    kBadId,
  };

  // Registers a periodic task. First run is at `now + period_ticks`.
  Result<TaskId, Error> add(const char* name, uint32_t period_ticks, TaskFn fn,
                            uint32_t now = 0) {
    if (count_ >= MaxTasks) return Error::kTableFull;
    if (period_ticks == 0) return Error::kBadPeriod;
    Task& t = tasks_[count_];
    t.name = name;
    t.fn = fn;
    t.period = period_ticks;
    t.next_due = now + period_ticks;
    t.runs = 0;
    t.enabled = true;
    return static_cast<TaskId>(count_++);
  }

  // Runs every enabled task that is due at `now`. Call from the main loop.
  void tick(uint32_t now) {
    for (size_t i = 0; i < count_; ++i) {
      Task& t = tasks_[i];
      if (!t.enabled) continue;
      if (static_cast<int32_t>(now - t.next_due) >= 0) {
        t.fn();
        ++t.runs;
        t.next_due = now + t.period;
      }
    }
  }

  Result<bool, Error> set_enabled(TaskId id, bool enabled) {
    if (id >= count_) return Error::kBadId;
    tasks_[id].enabled = enabled;
    return true;
  }

  [[nodiscard]] uint32_t runs(TaskId id) const {
    return id < count_ ? tasks_[id].runs : 0;
  }
  [[nodiscard]] const char* name(TaskId id) const {
    return id < count_ ? tasks_[id].name : "";
  }
  [[nodiscard]] size_t size() const { return count_; }
  [[nodiscard]] static constexpr size_t capacity() { return MaxTasks; }

 private:
  struct Task {
    const char* name = "";
    TaskFn fn;
    uint32_t period = 0;
    uint32_t next_due = 0;
    uint32_t runs = 0;
    bool enabled = false;
  };

  std::array<Task, MaxTasks> tasks_{};
  size_t count_ = 0;
};

}  // namespace fc
