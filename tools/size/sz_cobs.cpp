#include "firmcore/cobs.hpp"
static uint8_t out[300];
extern "C" unsigned sz_enc(const uint8_t* d, unsigned n) {
  return static_cast<unsigned>(fc::CobsEncode({d, n}, out).value_or(0));
}
extern "C" unsigned sz_dec(const uint8_t* d, unsigned n) {
  return static_cast<unsigned>(fc::CobsDecode({d, n}, out).value_or(0));
}
