#include "firmcore/scheduler.hpp"
static fc::Scheduler<8> sched;
static volatile int n;
extern "C" void sz_init() { (void)sched.add("t", 10, []() { n = n + 1; }); }
extern "C" void sz_tick(uint32_t now) { sched.tick(now); }
