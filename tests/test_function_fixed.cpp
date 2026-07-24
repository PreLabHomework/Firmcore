#include <cstdint>
#include <limits>

#include "firmcore/fixed_point.hpp"
#include "firmcore/static_function.hpp"
#include "microtest.hpp"

MT_TEST(static_function_free_function_and_lambda) {
  fc::StaticFunction<int(int)> f = [](int x) { return x * 2; };
  MT_CHECK(static_cast<bool>(f));
  MT_CHECK(f(21) == 42);

  int captured = 10;
  fc::StaticFunction<int(int)> g = [captured](int x) { return x + captured; };
  MT_CHECK(g(5) == 15);
}

MT_TEST(static_function_capture_by_pointer) {
  int counter = 0;
  int* p = &counter;
  fc::StaticFunction<void()> f = [p]() { ++(*p); };
  f();
  f();
  MT_CHECK(counter == 2);
}

MT_TEST(static_function_copy_and_reset) {
  int a = 0;
  int* p = &a;
  fc::StaticFunction<void()> f = [p]() { ++(*p); };
  fc::StaticFunction<void()> g = f;  // trivial byte copy
  f();
  g();
  MT_CHECK(a == 2);
  f.reset();
  MT_CHECK(!static_cast<bool>(f));
  MT_CHECK(static_cast<bool>(g));
}

MT_TEST(fixed_construction_and_conversion) {
  using fc::Q16;
  MT_CHECK(Q16::from_int(3).raw() == 3 * 65536);
  MT_CHECK(Q16::from_float(1.5f).raw() == 98304);
  MT_CHECK(Q16::from_float(-1.5f).raw() == -98304);
  MT_CHECK(Q16::from_float(0.25f).to_float() == 0.25f);
  MT_CHECK(Q16::from_float(2.75f).to_int() == 2);
  static_assert(Q16::from_int(2).to_int() == 2);  // fully constexpr
}

MT_TEST(fixed_arithmetic_exact_values) {
  using fc::Q16;
  const Q16 a = Q16::from_float(1.5f);
  const Q16 b = Q16::from_int(2);
  MT_CHECK((a + b).to_float() == 3.5f);
  MT_CHECK((a - b).to_float() == -0.5f);
  MT_CHECK((a * b).to_float() == 3.0f);
  MT_CHECK((a / b).to_float() == 0.75f);
  MT_CHECK((Q16::from_float(0.5f) * Q16::from_float(0.5f)).to_float() == 0.25f);
  MT_CHECK((Q16::from_float(-1.5f) * b).to_float() == -3.0f);
  MT_CHECK((Q16::from_int(7) / 2).to_float() == 3.5f);
  MT_CHECK((-a).to_float() == -1.5f);
  MT_CHECK(a.abs().to_float() == 1.5f);
  MT_CHECK((-a).abs().to_float() == 1.5f);
}

MT_TEST(fixed_comparisons) {
  using fc::Q16;
  MT_CHECK(Q16::from_float(1.5f) > Q16::from_int(1));
  MT_CHECK(Q16::from_float(-2.0f) < Q16::from_float(-1.0f));
  MT_CHECK(Q16::from_int(4) == Q16::from_float(4.0f));
}

MT_TEST(fixed_saturating_ops_clamp) {
  using fc::Q16;
  const Q16 max = Q16::from_raw(std::numeric_limits<int32_t>::max());
  const Q16 min = Q16::from_raw(std::numeric_limits<int32_t>::min());
  MT_CHECK(Q16::sat_add(max, Q16::from_int(1)) == max);
  MT_CHECK(Q16::sat_sub(min, Q16::from_int(1)) == min);
  MT_CHECK(Q16::sat_add(Q16::from_int(1), Q16::from_int(2)) == Q16::from_int(3));
}
