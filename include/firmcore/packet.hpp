#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>

#include "firmcore/bytes.hpp"
#include "firmcore/cobs.hpp"
#include "firmcore/crc.hpp"
#include "firmcore/result.hpp"

namespace fc {

// Reliable framing for raw byte streams (UART, RS-485, BLE serial bridges).
//
// Wire format:   COBS( payload || crc16_le(payload) ) || 0x00
//
// COBS guarantees no 0x00 inside the encoded body, so 0x00 is an unambiguous
// frame delimiter and the receiver can resynchronize from any corruption by
// waiting for the next delimiter. CRC16-CCITT rejects corrupted frames.

inline constexpr uint8_t kFrameDelimiter = 0x00;

constexpr size_t MaxFrameSize(size_t max_payload) {
  return MaxCobsEncodedSize(max_payload + 2) + 1;  // +2 CRC, +1 delimiter
}

enum class FrameError : uint8_t {
  kPayloadTooLarge,
  kDestTooSmall,
};

// Encodes one payload into `dst` as a complete delimited frame.
// MaxPayload bounds the stack scratch buffer (payload + CRC staging).
template <size_t MaxPayload>
Result<size_t, FrameError> FrameEncode(std::span<const uint8_t> payload,
                                       std::span<uint8_t> dst) {
  if (payload.size() > MaxPayload) {
    return FrameError::kPayloadTooLarge;
  }

  std::array<uint8_t, MaxPayload + 2> staging{};
  for (size_t i = 0; i < payload.size(); ++i) {
    staging[i] = payload[i];
  }
  const uint16_t crc = Crc16(payload);
  store_le<uint16_t>(std::span<uint8_t>{staging.data() + payload.size(), 2}, crc);

  if (dst.empty()) {
    return FrameError::kDestTooSmall;
  }
  const auto encoded = CobsEncode({staging.data(), payload.size() + 2},
                                  dst.subspan(0, dst.size() - 1));
  if (!encoded) {
    return FrameError::kDestTooSmall;
  }
  dst[encoded.value()] = kFrameDelimiter;
  return encoded.value() + 1;
}

// Byte-at-a-time deframer: feed it every received byte (typically from a
// UART ISR ring buffer) and it emits validated payloads. Survives garbage,
// truncated frames, oversize frames, and bit corruption by resynchronizing
// on the next delimiter, counting every failure mode in Stats.
template <size_t MaxPayload>
class Deframer {
 public:
  enum class Event : uint8_t {
    kNone,    // byte consumed, no complete frame yet
    kFrame,   // a validated frame is available via payload()
    kError,   // a frame boundary was reached but validation failed
  };

  struct Stats {
    uint32_t frames_ok = 0;
    uint32_t crc_errors = 0;
    uint32_t cobs_errors = 0;
    uint32_t overflows = 0;
  };

  Event feed(uint8_t byte) {
    if (byte == kFrameDelimiter) {
      const bool dropping = dropping_;
      const size_t len = length_;
      length_ = 0;
      dropping_ = false;
      if (dropping) {
        return Event::kError;  // oversize frame ended; already counted
      }
      if (len == 0) {
        return Event::kNone;  // idle delimiter between frames
      }
      return decode(len);
    }

    if (dropping_) {
      return Event::kNone;
    }
    if (length_ >= encoded_.size()) {
      ++stats_.overflows;
      dropping_ = true;  // swallow until the next delimiter
      return Event::kNone;
    }
    encoded_[length_++] = byte;
    return Event::kNone;
  }

  // Valid only immediately after feed() returned kFrame, until the next feed().
  [[nodiscard]] std::span<const uint8_t> payload() const {
    return {decoded_.data(), payload_length_};
  }

  [[nodiscard]] const Stats& stats() const { return stats_; }

 private:
  Event decode(size_t encoded_length) {
    const auto decoded = CobsDecode({encoded_.data(), encoded_length},
                                    {decoded_.data(), decoded_.size()});
    if (!decoded || decoded.value() < 2) {
      ++stats_.cobs_errors;
      return Event::kError;
    }
    const size_t payload_length = decoded.value() - 2;
    const uint16_t received_crc =
        load_le<uint16_t>({decoded_.data() + payload_length, 2});
    const uint16_t computed_crc = Crc16({decoded_.data(), payload_length});
    if (received_crc != computed_crc) {
      ++stats_.crc_errors;
      return Event::kError;
    }
    payload_length_ = payload_length;
    ++stats_.frames_ok;
    return Event::kFrame;
  }

  std::array<uint8_t, MaxCobsEncodedSize(MaxPayload + 2)> encoded_{};
  std::array<uint8_t, MaxPayload + 2> decoded_{};
  size_t length_ = 0;
  size_t payload_length_ = 0;
  bool dropping_ = false;
  Stats stats_{};
};

}  // namespace fc
