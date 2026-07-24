#include "firmcore/static_function.hpp"
static fc::StaticFunction<int(int), 16> fn;
extern "C" void sz_set(int k) { fn = [k](int x) { return x * k; }; }
extern "C" int sz_call(int x) { return fn(x); }
