#include "firmcore/crc.hpp"
extern "C" uint16_t sz_crc(const uint8_t* d, unsigned n) { return fc::Crc16({d, n}); }
