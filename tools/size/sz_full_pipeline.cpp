// Everything a telemetry node needs: filter, frame, buffer, schedule.
#include "firmcore/bytes.hpp"
#include "firmcore/filters.hpp"
#include "firmcore/fixed_point.hpp"
#include "firmcore/packet.hpp"
#include "firmcore/ring_buffer.hpp"
#include "firmcore/scheduler.hpp"
static fc::Ema<fc::Q16> ema{fc::Q16::from_float(0.2f)};
static fc::SpscRingBuffer<uint8_t, 512> wire;
static fc::Deframer<32> rx;
static fc::Scheduler<4> sched;
static uint8_t frame[fc::MaxFrameSize(32)];
extern "C" void sz_pipeline(int32_t raw, uint32_t now) {
  uint8_t payload[8];
  fc::store_le<uint32_t>({payload, 4}, static_cast<uint32_t>(ema.update(fc::Q16::from_raw(raw)).raw()));
  fc::store_le<uint32_t>({payload + 4, 4}, now);
  const auto n = fc::FrameEncode<32>({payload, 8}, frame);
  for (unsigned i = 0; i < n.value_or(0); ++i) (void)wire.try_push(frame[i]);
  uint8_t b;
  while (wire.try_pop(b)) (void)rx.feed(b);
  sched.tick(now);
}
