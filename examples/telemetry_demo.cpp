// telemetry_demo: a virtual sensor node built entirely from firmcore parts.
//
//   sensor (sine + noise, integer counts)
//     -> Q16 fixed-point conversion
//     -> EMA low-pass + hysteresis event detector      [filters, fixed_point]
//     -> telemetry packet serialization                [bytes]
//     -> COBS + CRC16 framing                          [packet, cobs, crc]
//     -> SPSC ring buffer "UART wire" with corruption  [ring_buffer]
//     -> byte-at-a-time deframer + CRC validation      [packet]
//
// Tasks are driven by the cooperative scheduler on a simulated 1 kHz tick.
// Deterministic (fixed PRNG seed): the output below never changes.

#include <cmath>
#include <cstdint>
#include <cstdio>

#include "firmcore/bytes.hpp"
#include "firmcore/filters.hpp"
#include "firmcore/fixed_point.hpp"
#include "firmcore/packet.hpp"
#include "firmcore/ring_buffer.hpp"
#include "firmcore/scheduler.hpp"
#include "firmcore/version.hpp"

namespace {

using fc::Q16;

constexpr size_t kMaxPayload = 16;
constexpr uint32_t kSamplePeriodMs = 5;
constexpr uint32_t kTelemetryPeriodMs = 25;
constexpr uint32_t kRunMs = 600;

// Telemetry payload: seq(u16) t_ms(u32) raw(u16) filtered_q16(u32) flags(u8)
constexpr size_t kPacketSize = 13;

struct NodeState {
  uint32_t now_ms = 0;
  uint32_t prng = 0xC0FFEE01;
  uint16_t seq = 0;
  int32_t raw_counts = 0;
  Q16 filtered = Q16::from_int(0);
  bool event = false;

  fc::Ema<Q16> ema{Q16::from_float(0.20f)};
  fc::Hysteresis<Q16> detector{Q16::from_float(0.35f), Q16::from_float(0.60f)};
  fc::SpscRingBuffer<uint8_t, 1024> wire;
  fc::Deframer<kMaxPayload> deframer;
  uint32_t frames_sent = 0;
  uint32_t frames_corrupted = 0;
};

uint32_t XorShift32(uint32_t& s) {
  s ^= s << 13;
  s ^= s >> 17;
  s ^= s << 5;
  return s;
}

void SampleTask(NodeState& n) {
  // Simulated sensor: 0.5 Hz sine at +-1000 counts with +-60 counts of noise.
  const double t = static_cast<double>(n.now_ms) / 1000.0;
  const int32_t noise = static_cast<int32_t>(XorShift32(n.prng) % 121) - 60;
  n.raw_counts = static_cast<int32_t>(1000.0 * std::sin(2.0 * 3.14159265 * 0.5 * t)) + noise;

  // Counts to engineering units in Q16 (1000 counts = 1.0), then filter.
  const Q16 value = Q16::from_raw(static_cast<int32_t>(
      (static_cast<int64_t>(n.raw_counts) << 16) / 1000));
  n.filtered = n.ema.update(value);
  n.event = n.detector.update(n.filtered.abs());
}

void TelemetryTask(NodeState& n) {
  uint8_t payload[kPacketSize] = {};
  fc::store_le<uint16_t>({payload + 0, 2}, n.seq);
  fc::store_le<uint32_t>({payload + 2, 4}, n.now_ms);
  fc::store_le<uint16_t>({payload + 6, 2},
                         static_cast<uint16_t>(n.raw_counts + 2000));  // offset binary
  fc::store_le<uint32_t>({payload + 8, 4}, static_cast<uint32_t>(n.filtered.raw()));
  payload[12] = n.event ? 1 : 0;

  uint8_t frame[fc::MaxFrameSize(kMaxPayload)] = {};
  const auto encoded = fc::FrameEncode<kMaxPayload>({payload, kPacketSize}, frame);
  if (!encoded) return;

  // Corrupt one byte of every 4th frame, at a varying position, to exercise
  // both rejection layers (CRC mismatch and malformed COBS). The corruption
  // never produces 0x00, so it cannot masquerade as a frame delimiter.
  const bool corrupt = (n.seq % 4) == 3;
  const size_t corrupt_at = 1 + (n.seq % (encoded.value() - 2));
  for (size_t i = 0; i < encoded.value(); ++i) {
    uint8_t b = frame[i];
    if (corrupt && i == corrupt_at) {
      b ^= 0x20;
      if (b == 0) b = 0x60;
    }
    while (!n.wire.try_push(b)) {
    }
  }
  n.frames_sent++;
  if (corrupt) n.frames_corrupted++;
  n.seq++;
}

void ReceiveTask(NodeState& n) {
  uint8_t b = 0;
  while (n.wire.try_pop(b)) {
    if (n.deframer.feed(b) != fc::Deframer<kMaxPayload>::Event::kFrame) continue;
    const auto p = n.deframer.payload();
    const uint16_t seq = fc::load_le<uint16_t>(p);
    const uint32_t t_ms = fc::load_le<uint32_t>(p.subspan(2));
    const int32_t raw = static_cast<int32_t>(fc::load_le<uint16_t>(p.subspan(6))) - 2000;
    const Q16 filt = Q16::from_raw(static_cast<int32_t>(fc::load_le<uint32_t>(p.subspan(8))));
    const bool event = p[12] != 0;
    std::printf("  rx seq=%2u t=%3ums raw=%5d filt=%+7.3f %s\n", seq, t_ms, raw,
                static_cast<double>(filt.to_float()), event ? "EVENT" : "");
  }
}

}  // namespace

int main() {
  std::printf("firmcore %s telemetry demo: sensor -> filter -> frame -> lossy wire -> parse\n\n",
              fc::kVersionString);

  NodeState node;
  fc::Scheduler<4> sched;
  NodeState* np = &node;
  (void)sched.add("sample", kSamplePeriodMs, [np]() { SampleTask(*np); });
  (void)sched.add("telemetry", kTelemetryPeriodMs, [np]() { TelemetryTask(*np); });
  (void)sched.add("receive", 1, [np]() { ReceiveTask(*np); });

  for (node.now_ms = 1; node.now_ms <= kRunMs; ++node.now_ms) {
    sched.tick(node.now_ms);
  }

  const auto& st = node.deframer.stats();
  const uint32_t rejected = st.crc_errors + st.cobs_errors;
  std::printf("\n  wire summary: %u frames sent, %u corrupted in transit\n", node.frames_sent,
              node.frames_corrupted);
  std::printf("  deframer:     %u accepted, %u rejected (%u CRC, %u COBS), %u overflows\n",
              st.frames_ok, rejected, st.crc_errors, st.cobs_errors, st.overflows);
  const bool clean = st.frames_ok == node.frames_sent - node.frames_corrupted &&
                     rejected == node.frames_corrupted;
  std::printf("  integrity:    %s\n", clean ? "every corrupted frame caught, every clean frame delivered"
                                            : "MISMATCH");
  return clean ? 0 : 1;
}
