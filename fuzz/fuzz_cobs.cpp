// libFuzzer harness for the COBS codec.
// Property 1: decode never reads/writes out of bounds on arbitrary input.
// Property 2: any payload survives an encode -> decode round trip exactly.
// Property 3: encoded output contains no zero bytes.
#include <cstddef>
#include <cstdint>
#include <cstring>

#include "firmcore/cobs.hpp"

extern "C" int LLVMFuzzerTestOneInput(const uint8_t* data, size_t size) {
  // Arbitrary bytes through the decoder: must reject or decode, never crash.
  uint8_t decoded[600];
  (void)fc::CobsDecode({data, size}, decoded);

  // Same bytes as a payload through the round trip.
  if (size > 512) return 0;
  uint8_t encoded[fc::MaxCobsEncodedSize(512)];
  const auto enc = fc::CobsEncode({data, size}, encoded);
  if (!enc) __builtin_trap();
  for (size_t i = 0; i < enc.value(); ++i) {
    if (encoded[i] == 0) __builtin_trap();
  }
  uint8_t back[512];
  const auto dec = fc::CobsDecode({encoded, enc.value()}, back);
  if (!dec || dec.value() != size) __builtin_trap();
  if (size != 0 && std::memcmp(back, data, size) != 0) __builtin_trap();
  return 0;
}
