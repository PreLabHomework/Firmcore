#pragma once

#include <cstddef>
#include <cstdint>
#include <span>

#include "firmcore/result.hpp"

namespace fc {

// Consistent Overhead Byte Stuffing (Cheshire & Baker). Removes all 0x00
// bytes from a payload so 0x00 can be used as an unambiguous frame delimiter
// on a raw byte stream (UART, RS-485, ...). Worst-case overhead is
// 1 byte per 254, plus 1.

enum class CobsError : uint8_t {
  kDestTooSmall,
  kMalformed,
};

constexpr size_t MaxCobsEncodedSize(size_t payload_size) {
  return payload_size + payload_size / 254 + 1;
}

// Encodes src into dst. Returns the encoded length. dst must not alias src.
constexpr Result<size_t, CobsError> CobsEncode(std::span<const uint8_t> src,
                                               std::span<uint8_t> dst) {
  size_t out = 0;
  size_t code_pos = 0;
  uint8_t code = 1;

  if (dst.empty()) {
    return CobsError::kDestTooSmall;
  }
  out = 1;  // reserve dst[0] for the first code byte

  for (size_t i = 0; i < src.size(); ++i) {
    const uint8_t b = src[i];
    if (b == 0) {
      dst[code_pos] = code;
      code_pos = out++;
      if (out > dst.size()) return CobsError::kDestTooSmall;
      code = 1;
    } else {
      if (out >= dst.size()) return CobsError::kDestTooSmall;
      dst[out++] = b;
      ++code;
      // A maximal group holds 254 data bytes. Only open a new group if
      // more input remains (matches the canonical published test vectors).
      if (code == 0xFF && i + 1 < src.size()) {
        dst[code_pos] = code;
        code_pos = out++;
        if (out > dst.size()) return CobsError::kDestTooSmall;
        code = 1;
      }
    }
  }
  dst[code_pos] = code;
  return out;
}

// Decodes src (one COBS-encoded frame, without the 0x00 delimiter) into dst.
// Returns the decoded length. Rejects embedded zeros and truncated groups.
constexpr Result<size_t, CobsError> CobsDecode(std::span<const uint8_t> src,
                                               std::span<uint8_t> dst) {
  size_t out = 0;
  size_t i = 0;
  while (i < src.size()) {
    const uint8_t code = src[i++];
    if (code == 0) return CobsError::kMalformed;
    for (uint8_t j = 1; j < code; ++j) {
      if (i >= src.size()) return CobsError::kMalformed;
      const uint8_t b = src[i++];
      if (b == 0) return CobsError::kMalformed;
      if (out >= dst.size()) return CobsError::kDestTooSmall;
      dst[out++] = b;
    }
    if (code != 0xFF && i < src.size()) {
      if (out >= dst.size()) return CobsError::kDestTooSmall;
      dst[out++] = 0;
    }
  }
  return out;
}

}  // namespace fc
