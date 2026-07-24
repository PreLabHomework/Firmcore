#include <array>
#include <cstdint>
#include <vector>

#include "firmcore/bytes.hpp"
#include "firmcore/packet.hpp"
#include "firmcore/scheduler.hpp"
#include "microtest.hpp"

namespace {

constexpr size_t kMaxPayload = 64;
using TestDeframer = fc::Deframer<kMaxPayload>;

std::vector<uint8_t> make_frame(const std::vector<uint8_t>& payload) {
  std::array<uint8_t, fc::MaxFrameSize(kMaxPayload)> buf{};
  auto r = fc::FrameEncode<kMaxPayload>({payload.data(), payload.size()}, buf);
  MT_CHECK(r.has_value());
  return {buf.begin(), buf.begin() + static_cast<long>(r.value_or(0))};
}

}  // namespace

MT_TEST(packet_roundtrip) {
  const std::vector<uint8_t> payload{0x10, 0x00, 0x20, 0xFF, 0x00};
  const auto frame = make_frame(payload);
  MT_CHECK(frame.back() == fc::kFrameDelimiter);

  TestDeframer d;
  TestDeframer::Event last = TestDeframer::Event::kNone;
  for (uint8_t b : frame) last = d.feed(b);
  MT_CHECK(last == TestDeframer::Event::kFrame);
  auto p = d.payload();
  MT_CHECK(std::vector<uint8_t>(p.begin(), p.end()) == payload);
  MT_CHECK(d.stats().frames_ok == 1);
}

MT_TEST(packet_empty_payload_roundtrip) {
  const auto frame = make_frame({});
  TestDeframer d;
  TestDeframer::Event last = TestDeframer::Event::kNone;
  for (uint8_t b : frame) last = d.feed(b);
  MT_CHECK(last == TestDeframer::Event::kFrame);
  MT_CHECK(d.payload().empty());
}

MT_TEST(packet_corruption_rejected_then_resyncs) {
  auto bad = make_frame({1, 2, 3, 4, 5});
  bad[2] ^= 0x40;  // flip a bit mid-frame
  const auto good = make_frame({9, 9, 9});

  TestDeframer d;
  TestDeframer::Event last = TestDeframer::Event::kNone;
  for (uint8_t b : bad) last = d.feed(b);
  MT_CHECK(last == TestDeframer::Event::kError);
  MT_CHECK(d.stats().crc_errors + d.stats().cobs_errors == 1);

  for (uint8_t b : good) last = d.feed(b);
  MT_CHECK(last == TestDeframer::Event::kFrame);
  MT_CHECK(d.stats().frames_ok == 1);
}

MT_TEST(packet_oversize_frame_dropped_and_counted) {
  TestDeframer d;
  // 300 non-delimiter bytes overflow the encoded buffer for kMaxPayload=64.
  for (int i = 0; i < 300; ++i) MT_CHECK(d.feed(0x55) == TestDeframer::Event::kNone);
  MT_CHECK(d.feed(fc::kFrameDelimiter) == TestDeframer::Event::kError);
  MT_CHECK(d.stats().overflows == 1);

  const auto good = make_frame({7});
  TestDeframer::Event last = TestDeframer::Event::kNone;
  for (uint8_t b : good) last = d.feed(b);
  MT_CHECK(last == TestDeframer::Event::kFrame);
}

MT_TEST(packet_idle_delimiters_are_silent) {
  TestDeframer d;
  for (int i = 0; i < 5; ++i) MT_CHECK(d.feed(0x00) == TestDeframer::Event::kNone);
  MT_CHECK(d.stats().crc_errors == 0 && d.stats().cobs_errors == 0);
}

MT_TEST(packet_payload_too_large_rejected_at_encode) {
  std::array<uint8_t, 100> payload{};
  std::array<uint8_t, 256> out{};
  auto r = fc::FrameEncode<kMaxPayload>(payload, out);
  MT_CHECK(!r.has_value());
  MT_CHECK(r.error() == fc::FrameError::kPayloadTooLarge);
}

MT_TEST(scheduler_runs_at_period) {
  fc::Scheduler<4> sched;
  int slow = 0;
  int fast = 0;
  int* ps = &slow;
  int* pf = &fast;
  auto slow_id = sched.add("slow", 10, [ps]() { ++(*ps); });
  auto fast_id = sched.add("fast", 2, [pf]() { ++(*pf); });
  MT_CHECK(slow_id.has_value());
  MT_CHECK(fast_id.has_value());

  for (uint32_t now = 1; now <= 20; ++now) sched.tick(now);
  MT_CHECK(slow == 2);   // due at 10, 20
  MT_CHECK(fast == 10);  // due every 2 ticks
  MT_CHECK(sched.runs(fast_id.value()) == 10);
}

MT_TEST(scheduler_enable_disable) {
  fc::Scheduler<2> sched;
  int n = 0;
  int* pn = &n;
  auto id = sched.add("t", 1, [pn]() { ++(*pn); });
  for (uint32_t now = 1; now <= 5; ++now) sched.tick(now);
  MT_CHECK(n == 5);
  MT_CHECK(sched.set_enabled(id.value(), false).has_value());
  for (uint32_t now = 6; now <= 10; ++now) sched.tick(now);
  MT_CHECK(n == 5);
  MT_CHECK(!sched.set_enabled(99, false).has_value());
}

MT_TEST(scheduler_table_full_and_bad_period) {
  fc::Scheduler<1> sched;
  MT_CHECK(sched.add("a", 1, []() {}).has_value());
  auto full = sched.add("b", 1, []() {});
  MT_CHECK(!full.has_value());
  MT_CHECK(full.error() == fc::Scheduler<1>::Error::kTableFull);
  fc::Scheduler<2> sched2;
  MT_CHECK(!sched2.add("z", 0, []() {}).has_value());
}

MT_TEST(scheduler_tick_wraparound) {
  fc::Scheduler<1> sched;
  int n = 0;
  int* pn = &n;
  const uint32_t start = 0xFFFFFFF0u;
  (void)sched.add("wrap", 0x20, [pn]() { ++(*pn); }, start);
  sched.tick(start + 0x10);  // not yet due (still before wrap)
  MT_CHECK(n == 0);
  sched.tick(0x00000010u);  // past due after uint32 wrap
  MT_CHECK(n == 1);
}

MT_TEST(integration_multi_frame_stream) {
  // Three telemetry-style packets over one byte stream, parsed back exactly.
  std::vector<uint8_t> wire;
  for (uint16_t seq = 0; seq < 3; ++seq) {
    std::array<uint8_t, 4> payload{};
    fc::store_le<uint16_t>(payload, seq);
    fc::store_le<uint16_t>(std::span<uint8_t>{payload.data() + 2, 2},
                           static_cast<uint16_t>(seq * 111));
    const auto frame = make_frame({payload.begin(), payload.end()});
    wire.insert(wire.end(), frame.begin(), frame.end());
  }

  TestDeframer d;
  uint16_t expected_seq = 0;
  for (uint8_t b : wire) {
    if (d.feed(b) == TestDeframer::Event::kFrame) {
      const auto p = d.payload();
      MT_CHECK(p.size() == 4);
      MT_CHECK(fc::load_le<uint16_t>(p) == expected_seq);
      MT_CHECK(fc::load_le<uint16_t>(p.subspan(2)) == expected_seq * 111);
      ++expected_seq;
    }
  }
  MT_CHECK(expected_seq == 3);
  MT_CHECK(d.stats().frames_ok == 3);
}
