// libFuzzer harness for the wire deframer.
// Feeds arbitrary byte streams into the state machine: it must never crash,
// never report a payload larger than its capacity, and its statistics
// counters must account for every terminated frame.
#include <cstddef>
#include <cstdint>

#include "firmcore/packet.hpp"

extern "C" int LLVMFuzzerTestOneInput(const uint8_t* data, size_t size) {
  fc::Deframer<64> rx;
  uint32_t frames_seen = 0;
  for (size_t i = 0; i < size; ++i) {
    const auto ev = rx.feed(data[i]);
    if (ev == fc::Deframer<64>::Event::kFrame) {
      ++frames_seen;
      if (rx.payload().size() > 64) __builtin_trap();
    }
  }
  const auto& st = rx.stats();
  if (st.frames_ok != frames_seen) __builtin_trap();
  // Every counted error implies at least one delimiter was consumed; the
  // counters must never exceed the number of input bytes.
  if (st.frames_ok + st.crc_errors + st.cobs_errors + st.overflows > size) __builtin_trap();
  return 0;
}
