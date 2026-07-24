#include "firmcore/filters.hpp"
#include "firmcore/fixed_point.hpp"
static fc::Ema<fc::Q16> ema{fc::Q16::from_float(0.25f)};
static fc::MovingAverage<fc::Q16, 8> ma;
static fc::Hysteresis<fc::Q16> hyst{fc::Q16::from_int(1), fc::Q16::from_int(2)};
static fc::Debouncer deb{3};
extern "C" int32_t sz_filters(int32_t raw, int lvl) {
  const auto v = fc::Q16::from_raw(raw);
  const auto f = ma.update(ema.update(v));
  return f.raw() + (hyst.update(f) ? 1 : 0) + (deb.update(lvl != 0) ? 2 : 0);
}
