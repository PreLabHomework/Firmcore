#include <array>
#include <cstdint>
#include <vector>

#include "firmcore/cobs.hpp"
#include "microtest.hpp"

namespace {

std::vector<uint8_t> encode(const std::vector<uint8_t>& in) {
  std::vector<uint8_t> out(fc::MaxCobsEncodedSize(in.size()));
  auto r = fc::CobsEncode({in.data(), in.size()}, {out.data(), out.size()});
  MT_CHECK(r.has_value());
  out.resize(r.value_or(0));
  return out;
}

std::vector<uint8_t> decode(const std::vector<uint8_t>& in) {
  std::vector<uint8_t> out(in.size() + 1);
  auto r = fc::CobsDecode({in.data(), in.size()}, {out.data(), out.size()});
  MT_CHECK(r.has_value());
  out.resize(r.value_or(0));
  return out;
}

}  // namespace

MT_TEST(cobs_published_vectors) {
  // Canonical vectors from the COBS paper / reference tables.
  using V = std::vector<uint8_t>;
  MT_CHECK(encode(V{}) == (V{0x01}));
  MT_CHECK(encode(V{0x00}) == (V{0x01, 0x01}));
  MT_CHECK(encode(V{0x00, 0x00}) == (V{0x01, 0x01, 0x01}));
  MT_CHECK(encode(V{0x11, 0x22, 0x00, 0x33}) == (V{0x03, 0x11, 0x22, 0x02, 0x33}));
  MT_CHECK(encode(V{0x11, 0x22, 0x33, 0x44}) == (V{0x05, 0x11, 0x22, 0x33, 0x44}));
  MT_CHECK(encode(V{0x11, 0x00, 0x00, 0x00}) == (V{0x02, 0x11, 0x01, 0x01, 0x01}));
}

MT_TEST(cobs_254_nonzero_run) {
  std::vector<uint8_t> in;
  for (int i = 1; i <= 254; ++i) in.push_back(static_cast<uint8_t>(i));
  const auto enc = encode(in);
  MT_CHECK(enc.size() == 255);
  MT_CHECK(enc[0] == 0xFF);
  MT_CHECK(decode(enc) == in);
}

MT_TEST(cobs_255_nonzero_run_splits_group) {
  std::vector<uint8_t> in;
  for (int i = 0; i < 255; ++i) in.push_back(static_cast<uint8_t>((i % 254) + 1));
  const auto enc = encode(in);
  MT_CHECK(enc.size() == 257);
  MT_CHECK(enc[0] == 0xFF);
  MT_CHECK(decode(enc) == in);
}

MT_TEST(cobs_roundtrip_sweep) {
  // Round-trip every length 0..600 with a zero-rich pattern.
  for (size_t n = 0; n <= 600; ++n) {
    std::vector<uint8_t> in(n);
    for (size_t i = 0; i < n; ++i) in[i] = static_cast<uint8_t>((i * 7) % 5 == 0 ? 0 : i);
    MT_CHECK(decode(encode(in)) == in);
  }
}

MT_TEST(cobs_encoded_output_has_no_zeros) {
  std::vector<uint8_t> in(300, 0x00);
  for (const uint8_t b : encode(in)) MT_CHECK(b != 0x00);
}

MT_TEST(cobs_encode_dest_too_small) {
  const std::array<uint8_t, 4> in{1, 2, 3, 4};
  std::array<uint8_t, 3> out{};
  auto r = fc::CobsEncode(in, out);
  MT_CHECK(!r.has_value());
  MT_CHECK(r.error() == fc::CobsError::kDestTooSmall);
}

MT_TEST(cobs_decode_rejects_malformed) {
  std::array<uint8_t, 8> out{};
  // Embedded zero is illegal in encoded data.
  const std::array<uint8_t, 3> zero_inside{0x02, 0x00, 0x11};
  MT_CHECK(!fc::CobsDecode(zero_inside, out).has_value());
  // Group header promises more bytes than remain.
  const std::array<uint8_t, 2> truncated{0x05, 0x11};
  MT_CHECK(!fc::CobsDecode(truncated, out).has_value());
}
