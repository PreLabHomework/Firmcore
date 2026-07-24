# firmcore

[![ci](https://github.com/PreLabHomework/firmcore/actions/workflows/ci.yml/badge.svg)](https://github.com/PreLabHomework/firmcore/actions/workflows/ci.yml)
![C++20](https://img.shields.io/badge/C%2B%2B-20-blue)
![header-only](https://img.shields.io/badge/header--only-yes-brightgreen)
![fuzzed](https://img.shields.io/badge/fuzzed-21M%20execs%2C%200%20findings-success)
![license](https://img.shields.io/badge/license-MIT-lightgrey)

Header-only C++20 building blocks for embedded firmware: the data structures
and protocol layers that show up in almost every serious firmware codebase.
Written under hard embedded constraints, then proven three ways: unit tests
under sanitizers, libFuzzer campaigns on the parsers, and cross-compilation
to ARM Cortex-M with a published code-size report.

No heap allocation. No exceptions or RTTI required (a dedicated
`-fno-exceptions -fno-rtti` build target proves it in CI). No dependencies
beyond the standard library.

## Modules

| Header | What it is | Notable techniques |
| --- | --- | --- |
| `ring_buffer.hpp` | Lock-free SPSC ring buffer for ISR-to-main-loop transfer | `std::atomic` acquire/release ordering, power-of-two masking, wrap-safe monotonic indices |
| `packet.hpp` | Frame encoder + byte-at-a-time deframer with corruption recovery | state machine, resync-on-delimiter, per-failure-mode statistics |
| `cobs.hpp` | Consistent Overhead Byte Stuffing encode/decode | `std::span` APIs, validated against the published test vectors, fuzzed |
| `crc.hpp` | CRC16-CCITT-FALSE | `constexpr` table generation, compile-time self-test via `static_assert` |
| `fixed_point.hpp` | Q-format fixed-point arithmetic (`Q16` = Q16.16) | operator overloading, `int64_t` intermediates, saturating ops, `operator<=>` |
| `filters.hpp` | EMA, moving average, hysteresis, debouncer | C++20 concepts: one implementation instantiates for `float` and `fc::Fixed` |
| `scheduler.hpp` | Cooperative periodic task scheduler | wraparound-safe signed time comparison, fixed task table |
| `static_function.hpp` | Heap-free `std::function` alternative with inline storage | type erasure, placement new, compile-time capacity and triviality checks |
| `memory_pool.hpp` | O(1) fixed-block allocator, zero fragmentation | intrusive index-based free list stored inside the free blocks |
| `voxel_grid.hpp` | Occupancy voxel grid for radar/lidar point clouds | saturating counts, noise-floor filtering, peak cell extraction |
| `bytes.hpp` | Endian-explicit integer serialization | shift-based (byte-order independent by construction), fully `constexpr` |
| `result.hpp` | `expected`-like sum type for exception-free error handling | anonymous union storage, `[[nodiscard]]`, trivial-destructibility contract |

## Quick start

```bash
git clone https://github.com/PreLabHomework/firmcore.git
cd firmcore
cmake -B build -DFIRMCORE_SANITIZE=ON
cmake --build build -j
ctest --test-dir build --output-on-failure
./build/examples/telemetry_demo
./build/bench/firmcore_bench
```

Or just copy `include/firmcore/` into your project. Every header stands alone
with its includes.

## Code size on ARM Cortex-M4

The part that matters on a microcontroller. Each module cross-compiled with
`arm-none-eabi-g++ 13.2` at `-Os -mcpu=cortex-m4 -mthumb -fno-exceptions
-fno-rtti` (representative instantiations, see `tools/size/`):

| Module | Flash | RAM |
| --- | ---: | ---: |
| ring buffer (256 B) | 96 B | 264 B |
| fixed-point MAC + saturation | 58 B | 0 B |
| COBS encode+decode | 204 B | 300 B |
| filters (EMA+MA+hysteresis+debounce) | 211 B | 71 B |
| static_function | 269 B | 24 B |
| voxel grid 16x16x8 | 276 B | 4120 B |
| memory pool (32 B x 16) | 405 B | 524 B |
| CRC16 (512 B of that is the table) | 556 B | 0 B |
| scheduler (8 tasks) | 860 B | 460 B |
| full framing stack | 1151 B | 232 B |
| **entire telemetry pipeline** | **1861 B** | **900 B** |

A complete sensor node pipeline (filter, serialize, frame, buffer, deframe,
schedule) in under 2 KB of flash. Regenerate with `tools/size_report.sh`;
CI regenerates it on every push. Full table: [docs/SIZE_REPORT.md](docs/SIZE_REPORT.md).

## Performance

Host benchmarks, single thread, `-O2`, GCC 13 (`bench/bench.cpp`, zero-dep
harness with calibrated iterations):

```
crc16 / 4 KiB block                  12152.9 ns/block       321 MiB/s
cobs encode+decode / 256 B             365.3 ns/op         1337 MiB/s
frame encode+deframe / 256 B          2070.2 ns/frame       236 MiB/s
ring buffer push+pop pair                2.2 ns/pair      453.9 Mops/s
q16 multiply-accumulate                  1.9 ns/op        533.8 Mops/s
pool allocate+deallocate pair            1.6 ns/pair      632.6 Mops/s
scheduler tick / 8 idle tasks            6.6 ns/tick      152.3 Mops/s
```

Absolute numbers are host-CPU dependent; the point is the shape: constant-time
hot paths with no hidden allocation, and a CI smoke run keeps them honest.

## Fuzzing

Anything that parses bytes off a wire gets fuzzed. Two libFuzzer harnesses
(`fuzz/`) run under ASan + UBSan:

- `fuzz_cobs`: arbitrary input through the decoder, plus a full
  encode-decode round-trip identity check and a no-zero-bytes invariant.
  11.0M executions, 0 findings.
- `fuzz_deframer`: arbitrary byte streams into the framing state machine,
  with payload-bound and statistics-consistency invariants.
  10.0M executions, 0 findings.

CI runs a 30-second smoke campaign of each on every push. Longer local runs:
`cmake -B build -DCMAKE_CXX_COMPILER=clang++ -DFIRMCORE_FUZZ=ON`.

## Demo: a virtual sensor node

`examples/telemetry_demo.cpp` wires the modules into one pipeline: a
simulated sensor is filtered in Q16 fixed point, serialized, COBS+CRC framed,
pushed through a ring-buffer "UART" that corrupts one byte of every fourth
frame, then deframed and validated on the receive side. Deterministic output:

```
firmcore 0.2.0 telemetry demo: sensor -> filter -> frame -> lossy wire -> parse

  rx seq= 0 t= 25ms raw=   76 filt= +0.063
  rx seq= 1 t= 50ms raw=  108 filt= +0.096
  rx seq= 2 t= 75ms raw=  187 filt= +0.172
  rx seq= 4 t=125ms raw=  402 filt= +0.318
  ...
  rx seq= 9 t=250ms raw=  658 filt= +0.653 EVENT

  wire summary: 24 frames sent, 6 corrupted in transit
  deframer:     18 accepted, 6 rejected (3 CRC, 3 COBS), 0 overflows
  integrity:    every corrupted frame caught, every clean frame delivered
```

Note the missing sequence numbers: those are the corrupted frames being
caught, some by the CRC and some as malformed COBS, depending on which byte
the corruption hit.

## Testing

- 54 test cases, 5703 assertions, zero-dependency ~70 line harness
  (`tests/microtest.hpp`)
- Includes a two-thread, 200k-item stress test of the SPSC ring buffer and a
  COBS round-trip sweep over every payload length from 0 to 600
- All tests and the demo run under AddressSanitizer + UndefinedBehaviorSanitizer
- Built with `-Wall -Wextra -Wpedantic -Werror` on GCC 13 and Clang 18 (CI
  matrix runs both)
- A separate CI-built translation unit compiles all public headers with
  `-fno-exceptions -fno-rtti` to prove MCU-configuration compatibility
- Compile-time checks where possible: the CRC16 implementation is verified
  against its standard check value by `static_assert`, so a broken CRC fails
  the build, not the field

## Design principles

- **Static allocation only.** Capacities are template parameters; memory
  lives in the object. Nothing in `include/` calls `new` beyond placement new
  into inline storage.
- **Exception-free by contract.** Fallible operations return
  `fc::Result<T, E>`. Programmer errors hit `FIRMCORE_ASSERT`, a single hook
  you can route to your fault handler.
- **Wraparound is normal.** Tick comparisons and ring indices use the
  signed-difference and monotonic-counter idioms, so nothing breaks at
  49.7 days of uptime.
- **Constraints are compile errors.** Triviality, capacity, and alignment
  requirements are `static_assert`s and concepts, not documentation footnotes.
- **Adversarial input is the normal case.** The wire-facing parsers are
  fuzzed, count their failure modes, and resynchronize after corruption.

## Porting to a target

The library is standard C++20 with no OS or POSIX dependencies. To use it on
an MCU: add `include/` to your include path (ESP-IDF, PlatformIO, Zephyr, or
a bare Makefile), optionally define `FIRMCORE_ASSERT` to route contract
violations into your fault handler, and use the modules directly. The SPSC
ring buffer's acquire/release ordering is correct on weakly-ordered cores
(ARM), not just x86. `Fixed` needs no FPU; `VoxelGrid` uses float and targets
FPU-equipped parts (M4F/M7) or host-side preprocessing.

## Layout

```
include/firmcore/   the library (1070 lines across 14 headers)
tests/              unit + integration tests and the micro harness
examples/           telemetry_demo end-to-end pipeline
bench/              throughput microbenchmarks
fuzz/               libFuzzer harnesses for the wire parsers
tools/size/         representative TUs for the ARM code-size report
docs/               generated SIZE_REPORT.md
```

Total: about 2.4k lines of C++ including tests, benchmarks, fuzzers, and the
demo.

## Roadmap

See [ROADMAP.md](ROADMAP.md). Next up: CAN 2.0 frame codec with fuzz harness,
MCU port examples, and a fixed-point voxel grid for no-FPU targets.

## License

MIT. Built by [Hamza](https://github.com/prelabhomework).
