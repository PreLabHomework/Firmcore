#pragma once

#include <array>
#include <cstdint>
#include <span>

namespace fc {

// CRC16-CCITT-FALSE (poly 0x1021, init 0xFFFF, no reflection, no final XOR).
// The 256-entry lookup table is generated at compile time by constexpr
// evaluation, so it lives in flash (.rodata) with zero startup cost.

namespace detail {

constexpr std::array<uint16_t, 256> MakeCrc16Table() {
  std::array<uint16_t, 256> table{};
  for (uint32_t i = 0; i < 256; ++i) {
    uint16_t crc = static_cast<uint16_t>(i << 8);
    for (int bit = 0; bit < 8; ++bit) {
      crc = (crc & 0x8000U) ? static_cast<uint16_t>((crc << 1) ^ 0x1021U)
                            : static_cast<uint16_t>(crc << 1);
    }
    table[i] = crc;
  }
  return table;
}

inline constexpr std::array<uint16_t, 256> kCrc16Table = MakeCrc16Table();

}  // namespace detail

// Streamable: pass the previous return value as `crc` to continue a running CRC.
constexpr uint16_t Crc16(std::span<const uint8_t> data, uint16_t crc = 0xFFFF) {
  for (uint8_t b : data) {
    crc = static_cast<uint16_t>((crc << 8) ^
                                detail::kCrc16Table[static_cast<uint8_t>((crc >> 8) ^ b)]);
  }
  return crc;
}

namespace detail {
// Compile-time self-test against the standard check value: the compiler
// refuses to build the library if the CRC implementation is wrong.
inline constexpr std::array<uint8_t, 9> kCrcCheckInput{'1', '2', '3', '4', '5',
                                                       '6', '7', '8', '9'};
static_assert(Crc16(kCrcCheckInput) == 0x29B1, "CRC16-CCITT-FALSE check value failed");
}  // namespace detail

}  // namespace fc
