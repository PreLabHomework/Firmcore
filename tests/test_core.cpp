#include <array>
#include <cstdint>

#include "firmcore/bytes.hpp"
#include "firmcore/crc.hpp"
#include "firmcore/result.hpp"
#include "microtest.hpp"

namespace {

enum class Err : uint8_t { kA, kB };

fc::Result<int, Err> divide(int a, int b) {
  if (b == 0) return Err::kA;
  return a / b;
}

}  // namespace

MT_TEST(result_ok_path) {
  auto r = divide(10, 2);
  MT_CHECK(r.has_value());
  MT_CHECK(static_cast<bool>(r));
  MT_CHECK(r.value() == 5);
  MT_CHECK(r.value_or(-1) == 5);
}

MT_TEST(result_error_path) {
  auto r = divide(10, 0);
  MT_CHECK(!r.has_value());
  MT_CHECK(r.error() == Err::kA);
  MT_CHECK(r.value_or(-1) == -1);
}

MT_TEST(result_is_constexpr) {
  constexpr fc::Result<int, Err> r{42};
  static_assert(r.has_value() && r.value() == 42);
  MT_CHECK(r.value() == 42);
}

MT_TEST(bytes_le_roundtrip) {
  std::array<uint8_t, 8> buf{};
  fc::store_le<uint16_t>(buf, 0x1234);
  MT_CHECK(buf[0] == 0x34 && buf[1] == 0x12);
  MT_CHECK(fc::load_le<uint16_t>(buf) == 0x1234);

  fc::store_le<uint32_t>(buf, 0xDEADBEEF);
  MT_CHECK(buf[0] == 0xEF && buf[3] == 0xDE);
  MT_CHECK(fc::load_le<uint32_t>(buf) == 0xDEADBEEF);

  fc::store_le<uint64_t>(buf, 0x0102030405060708ULL);
  MT_CHECK(fc::load_le<uint64_t>(buf) == 0x0102030405060708ULL);
}

MT_TEST(bytes_be_roundtrip) {
  std::array<uint8_t, 4> buf{};
  fc::store_be<uint32_t>(buf, 0xDEADBEEF);
  MT_CHECK(buf[0] == 0xDE && buf[3] == 0xEF);
  MT_CHECK(fc::load_be<uint32_t>(buf) == 0xDEADBEEF);
  MT_CHECK(fc::load_le<uint32_t>(buf) == 0xEFBEADDE);
}

MT_TEST(crc16_check_value) {
  // "123456789" must hash to 0x29B1 for CRC16-CCITT-FALSE.
  const std::array<uint8_t, 9> data{'1', '2', '3', '4', '5', '6', '7', '8', '9'};
  MT_CHECK(fc::Crc16(data) == 0x29B1);
}

MT_TEST(crc16_streaming_matches_oneshot) {
  const std::array<uint8_t, 6> data{10, 20, 30, 40, 50, 60};
  const uint16_t oneshot = fc::Crc16(data);
  uint16_t running = fc::Crc16(std::span<const uint8_t>{data.data(), 3});
  running = fc::Crc16(std::span<const uint8_t>{data.data() + 3, 3}, running);
  MT_CHECK(running == oneshot);
}

MT_TEST(crc16_detects_single_bit_flip) {
  std::array<uint8_t, 4> data{0xAA, 0xBB, 0xCC, 0xDD};
  const uint16_t original = fc::Crc16(data);
  data[2] ^= 0x01;
  MT_CHECK(fc::Crc16(data) != original);
}

MT_TEST(crc16_empty_is_init) { MT_CHECK(fc::Crc16({}) == 0xFFFF); }
