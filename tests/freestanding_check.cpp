// Compiled with -fno-exceptions -fno-rtti to prove every public header is
// usable in a typical MCU build configuration. Instantiates the key templates
// so the compiler actually checks their bodies.

#include "firmcore/bytes.hpp"
#include "firmcore/cobs.hpp"
#include "firmcore/crc.hpp"
#include "firmcore/filters.hpp"
#include "firmcore/fixed_point.hpp"
#include "firmcore/memory_pool.hpp"
#include "firmcore/packet.hpp"
#include "firmcore/result.hpp"
#include "firmcore/ring_buffer.hpp"
#include "firmcore/scheduler.hpp"
#include "firmcore/static_function.hpp"
#include "firmcore/version.hpp"
#include "firmcore/voxel_grid.hpp"

namespace {

int InstantiateEverything() {
  fc::SpscRingBuffer<uint8_t, 32> ring;
  ring.try_push(1);
  uint8_t out = 0;
  ring.try_pop(out);

  fc::StaticFunction<int(int)> fn = [](int x) { return x + 1; };
  fc::Ema<fc::Q16> ema(fc::Q16::from_float(0.25f));
  const fc::Q16 filtered = ema.update(fc::Q16::from_int(out));

  fc::Deframer<32> deframer;
  deframer.feed(0x00);

  fc::Scheduler<2> sched;
  (void)sched.add("noop", 10, []() {});
  sched.tick(10);

  fc::FixedBlockPool<16, 4> pool;
  void* block = pool.allocate();
  pool.deallocate(block);

  fc::VoxelGrid<4, 4, 2> grid({0.0f, 0.0f, 0.0f}, 1.0f);
  grid.add({1.5f, 1.5f, 0.5f});
  const auto occupied = grid.occupied();

  uint8_t buf[16] = {};
  fc::store_le<uint32_t>(buf, 0x12345678u);
  const auto crc = fc::Crc16({buf, 4});

  return fn(filtered.to_int()) + static_cast<int>(crc) + static_cast<int>(fc::kVersionMajor) +
         static_cast<int>(occupied);
}

// Force the compiler to keep the instantiation.
[[maybe_unused]] const int kSink = InstantiateEverything();

}  // namespace
