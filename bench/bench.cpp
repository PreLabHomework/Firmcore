// Throughput microbenchmarks for the firmcore hot paths.
// Zero dependencies: calibrated-iteration loops around steady_clock, with
// volatile sinks so the optimizer cannot delete the work.
//
// Usage: ./firmcore_bench [--smoke]   (--smoke = short runs for CI)

#include <chrono>
#include <cstdint>
#include <cstdio>
#include <cstring>

#include "firmcore/cobs.hpp"
#include "firmcore/crc.hpp"
#include "firmcore/fixed_point.hpp"
#include "firmcore/memory_pool.hpp"
#include "firmcore/packet.hpp"
#include "firmcore/ring_buffer.hpp"
#include "firmcore/scheduler.hpp"

namespace {

volatile uint32_t g_sink = 0;
double g_target_seconds = 0.35;

using Clock = std::chrono::steady_clock;

// Runs fn(iters) with doubling iteration counts until the run takes long
// enough to time reliably, then reports per-op nanoseconds.
template <typename F>
double bench_ns_per_op(F&& fn, uint64_t ops_per_iter) {
  uint64_t iters = 64;
  for (;;) {
    const auto t0 = Clock::now();
    fn(iters);
    const std::chrono::duration<double> dt = Clock::now() - t0;
    if (dt.count() >= g_target_seconds || iters > (1ull << 30)) {
      return dt.count() * 1e9 / (static_cast<double>(iters) * static_cast<double>(ops_per_iter));
    }
    iters *= 2;
  }
}

void report(const char* name, double ns_per_op, const char* unit, double per_op_bytes = 0) {
  if (per_op_bytes > 0) {
    const double mib_s = per_op_bytes / ns_per_op * 1e9 / (1024.0 * 1024.0);
    std::printf("  %-34s %9.1f ns/%s  %8.0f MiB/s\n", name, ns_per_op, unit, mib_s);
  } else {
    const double mops = 1e3 / ns_per_op;
    std::printf("  %-34s %9.1f ns/%s  %8.1f Mops/s\n", name, ns_per_op, unit, mops);
  }
}

uint8_t g_buf4k[4096];
uint8_t g_payload[256];
uint8_t g_encoded[300];
uint8_t g_decoded[300];
uint8_t g_frame[300];

void bench_crc() {
  const double ns = bench_ns_per_op(
      [](uint64_t n) {
        uint16_t acc = 0xFFFF;
        for (uint64_t i = 0; i < n; ++i) acc = fc::Crc16({g_buf4k, sizeof(g_buf4k)});
        g_sink = acc;
      },
      1);
  report("crc16 / 4 KiB block", ns, "block", 4096.0);
}

void bench_cobs() {
  const double ns = bench_ns_per_op(
      [](uint64_t n) {
        for (uint64_t i = 0; i < n; ++i) {
          const auto e = fc::CobsEncode({g_payload, 256}, g_encoded);
          const auto d = fc::CobsDecode({g_encoded, e.value_or(0)}, g_decoded);
          g_sink = static_cast<uint32_t>(d.value_or(0));
        }
      },
      1);
  report("cobs encode+decode / 256 B", ns, "op", 512.0);
}

void bench_frame() {
  const double ns = bench_ns_per_op(
      [](uint64_t n) {
        fc::Deframer<256> rx;
        for (uint64_t i = 0; i < n; ++i) {
          const auto len = fc::FrameEncode<256>({g_payload, 256}, g_frame);
          for (size_t b = 0; b < len.value_or(0); ++b) (void)rx.feed(g_frame[b]);
          g_sink = rx.stats().frames_ok;
        }
      },
      1);
  report("frame encode+deframe / 256 B", ns, "frame", 512.0);
}

void bench_ring() {
  static fc::SpscRingBuffer<uint32_t, 256> rb;
  const double ns = bench_ns_per_op(
      [](uint64_t n) {
        uint32_t v = 0;
        for (uint64_t i = 0; i < n; ++i) {
          (void)rb.try_push(static_cast<uint32_t>(i));
          (void)rb.try_pop(v);
        }
        g_sink = v;
      },
      1);
  report("ring buffer push+pop pair", ns, "pair");
}

void bench_q16() {
  const double ns = bench_ns_per_op(
      [](uint64_t n) {
        fc::Q16 acc = fc::Q16::from_float(1.0001f);
        const fc::Q16 k = fc::Q16::from_float(0.9997f);
        for (uint64_t i = 0; i < n; ++i) acc = acc * k + fc::Q16::from_raw(3);
        g_sink = static_cast<uint32_t>(acc.raw());
      },
      1);
  report("q16 multiply-accumulate", ns, "op");
}

void bench_pool() {
  static fc::FixedBlockPool<32, 64> pool;
  const double ns = bench_ns_per_op(
      [](uint64_t n) {
        for (uint64_t i = 0; i < n; ++i) {
          void* p = pool.allocate();
          pool.deallocate(p);
          g_sink = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(p));
        }
      },
      1);
  report("pool allocate+deallocate pair", ns, "pair");
}

void bench_scheduler() {
  static fc::Scheduler<8> sched;
  static uint32_t runs = 0;
  for (int i = 0; i < 8; ++i) {
    (void)sched.add("t", 1000000, []() { ++runs; });
  }
  const double ns = bench_ns_per_op(
      [](uint64_t n) {
        for (uint64_t i = 0; i < n; ++i) sched.tick(static_cast<uint32_t>(i));
        g_sink = runs;
      },
      1);
  report("scheduler tick / 8 idle tasks", ns, "tick");
}

}  // namespace

int main(int argc, char** argv) {
  if (argc > 1 && std::strcmp(argv[1], "--smoke") == 0) g_target_seconds = 0.02;

  for (size_t i = 0; i < sizeof(g_buf4k); ++i) g_buf4k[i] = static_cast<uint8_t>(i * 31 + 7);
  for (size_t i = 0; i < sizeof(g_payload); ++i) g_payload[i] = static_cast<uint8_t>(i * 17 + 3);

  std::printf("firmcore benchmarks (single thread, -O2)\n");
  bench_crc();
  bench_cobs();
  bench_frame();
  bench_ring();
  bench_q16();
  bench_pool();
  bench_scheduler();
  return g_sink == 0xFFFFFFFF ? 1 : 0;
}
