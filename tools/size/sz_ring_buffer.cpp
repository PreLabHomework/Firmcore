#include "firmcore/ring_buffer.hpp"
fc::SpscRingBuffer<uint8_t, 256> rb;
extern "C" bool sz_push(uint8_t b) { return rb.try_push(b); }
extern "C" bool sz_pop(uint8_t* b) { return rb.try_pop(*b); }
