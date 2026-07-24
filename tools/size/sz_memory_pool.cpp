#include "firmcore/memory_pool.hpp"
static fc::FixedBlockPool<32, 16> pool;
extern "C" void* sz_alloc() { return pool.allocate(); }
extern "C" void sz_free(void* p) { pool.deallocate(p); }
