#include "firmcore/packet.hpp"
static fc::Deframer<64> rx;
static uint8_t frame[fc::MaxFrameSize(64)];
extern "C" unsigned sz_frame(const uint8_t* d, unsigned n) {
  return static_cast<unsigned>(fc::FrameEncode<64>({d, n}, frame).value_or(0));
}
extern "C" int sz_feed(uint8_t b) { return static_cast<int>(rx.feed(b)); }
