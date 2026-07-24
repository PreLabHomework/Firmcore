#include "firmcore/fixed_point.hpp"
extern "C" int32_t sz_mac(int32_t a, int32_t b, int32_t c) {
  const auto r = fc::Q16::from_raw(a) * fc::Q16::from_raw(b) + fc::Q16::from_raw(c);
  return r.raw();
}
extern "C" int32_t sz_sat(int32_t a, int32_t b) {
  return fc::Q16::sat_add(fc::Q16::from_raw(a), fc::Q16::from_raw(b)).raw();
}
