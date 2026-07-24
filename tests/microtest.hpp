#pragma once

// microtest: a ~70 line, zero-dependency test harness. Cases self-register
// via static initialization; CHECK counts assertions and reports failures
// with file:line. Kept deliberately tiny so the whole test stack builds
// anywhere a C++20 compiler exists, with no vendored frameworks.

#include <cstdio>

namespace mt {

struct TestCase {
  const char* name;
  void (*fn)();
  TestCase* next;
};

inline TestCase*& registry() {
  static TestCase* head = nullptr;
  return head;
}

struct Registrar {
  explicit Registrar(TestCase* c) {
    c->next = registry();
    registry() = c;
  }
};

inline int& check_count() {
  static int n = 0;
  return n;
}
inline int& failure_count() {
  static int n = 0;
  return n;
}
inline const char*& current_test() {
  static const char* name = "";
  return name;
}

inline void report_failure(const char* file, int line, const char* expr) {
  ++failure_count();
  std::printf("  FAIL %s:%d in [%s]: %s\n", file, line, current_test(), expr);
}

inline int run_all() {
  int cases = 0;
  for (TestCase* c = registry(); c != nullptr; c = c->next) {
    current_test() = c->name;
    c->fn();
    ++cases;
    std::printf("ok  %s\n", c->name);
  }
  std::printf("\n%d test cases, %d assertions, %d failures\n", cases, check_count(),
              failure_count());
  return failure_count() == 0 ? 0 : 1;
}

}  // namespace mt

#define MT_TEST(name)                                              \
  static void mt_fn_##name();                                      \
  static ::mt::TestCase mt_case_##name{#name, &mt_fn_##name, nullptr}; \
  static ::mt::Registrar mt_reg_##name{&mt_case_##name};            \
  static void mt_fn_##name()

#define MT_CHECK(expr)                                       \
  do {                                                       \
    ++::mt::check_count();                                   \
    if (!(expr)) {                                           \
      ::mt::report_failure(__FILE__, __LINE__, #expr);       \
    }                                                        \
  } while (0)
