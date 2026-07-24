#pragma once

// FIRMCORE_ASSERT is the single assertion hook used across the library.
// On host builds it maps to <cassert>. On an MCU target, define it before
// including any firmcore header to route into your own fault handler, e.g.
//
//   #define FIRMCORE_ASSERT(cond) do { if (!(cond)) my_fault_handler(); } while (0)
//
// The library never throws and never allocates, so this hook is the only
// failure channel for programmer errors (contract violations).

#ifndef FIRMCORE_ASSERT
#include <cassert>
#define FIRMCORE_ASSERT(cond) assert(cond)
#endif
