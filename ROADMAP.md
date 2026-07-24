# Roadmap

Each item is one self-contained session of work (Batch Loop unit): implement,
test, keep CI green, ship.

Done in v0.2.0: fixed-block memory pool, point-cloud voxel grid, benchmark
suite, libFuzzer harnesses (COBS + deframer), ARM Cortex-M code-size report.

- v0.3: CAN 2.0 frame codec (standard + extended IDs) with fuzz harness, and
  a bit-timing calculator.
- v0.4: MCU port examples: ESP-IDF component wrapper and an AVR (ATmega328P)
  UART deframer demo, plus a FIRMCORE_ASSERT fault-handler example.
- v0.5: fixed-point voxel grid variant (no-FPU targets) and Welford running
  statistics module.
- v0.6: optional C++23 mode (std::expected interop for fc::Result), added to
  the CI matrix.
