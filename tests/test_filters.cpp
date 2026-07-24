#include "firmcore/filters.hpp"
#include "firmcore/fixed_point.hpp"
#include "microtest.hpp"

MT_TEST(ema_float_halving) {
  fc::Ema<float> ema(0.5f);
  MT_CHECK(ema.update(10.0f) == 10.0f);  // first sample seeds the state
  MT_CHECK(ema.update(0.0f) == 5.0f);
  MT_CHECK(ema.update(0.0f) == 2.5f);
  ema.reset();
  MT_CHECK(!ema.initialized());
}

MT_TEST(ema_q16_matches_float) {
  using fc::Q16;
  fc::Ema<Q16> ema(Q16::from_float(0.5f));
  MT_CHECK(ema.update(Q16::from_int(10)) == Q16::from_int(10));
  MT_CHECK(ema.update(Q16::from_int(0)) == Q16::from_int(5));
  MT_CHECK(ema.update(Q16::from_int(0)).to_float() == 2.5f);
}

MT_TEST(moving_average_window) {
  fc::MovingAverage<float, 4> ma;
  MT_CHECK(ma.update(4.0f) == 4.0f);
  MT_CHECK(ma.update(8.0f) == 6.0f);
  MT_CHECK(ma.update(0.0f) == 4.0f);
  MT_CHECK(ma.update(4.0f) == 4.0f);
  // Window is full: the first sample (4.0) now falls out.
  MT_CHECK(ma.update(12.0f) == 6.0f);
  MT_CHECK(ma.count() == 4);
}

MT_TEST(moving_average_q16) {
  using fc::Q16;
  fc::MovingAverage<Q16, 2> ma;
  ma.update(Q16::from_int(1));
  MT_CHECK(ma.update(Q16::from_int(2)).to_float() == 1.5f);
}

MT_TEST(hysteresis_band) {
  fc::Hysteresis<float> h(0.3f, 0.7f);
  MT_CHECK(!h.update(0.5f));  // inside band, starts inactive
  MT_CHECK(h.update(0.8f));   // crosses high
  MT_CHECK(h.update(0.5f));   // stays active inside band
  MT_CHECK(h.update(0.35f));  // still above low
  MT_CHECK(!h.update(0.2f));  // drops below low
  MT_CHECK(!h.update(0.65f)); // stays inactive until high is crossed again
}

MT_TEST(debouncer_requires_consecutive_agreement) {
  fc::Debouncer db(3, false);
  MT_CHECK(!db.update(true));
  MT_CHECK(!db.update(true));
  MT_CHECK(db.update(true));   // third consecutive true flips the state
  MT_CHECK(db.update(false));
  MT_CHECK(db.update(true));   // bounce resets the counter
  MT_CHECK(db.update(false));
  MT_CHECK(db.update(false));
  MT_CHECK(!db.update(false)); // three consecutive false flips back
}
