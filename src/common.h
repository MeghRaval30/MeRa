#ifndef MERA_COMMON_H
#define MERA_COMMON_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

// I Still donot understand it completely how this works but it is important and if possible and someone is reading it,
// please reachout to me to explain it once. Reach me out at meghraval630@gmail.com
// Debugging Flags

// Uncomment these to enable diagnostic output during development.

// Dumps the disassembled bytecode to the console after compilation.
// #define DEBUG_PRINT_CODE

// Prints the current instruction opcode and stack state before every step.
// #define DEBUG_TRACE_EXECUTION

// Forces a garbage collection cycle on every memory allocation.
// #define DEBUG_STRESS_GC

// Prints detailed logs for GC events (marking, sweeping, allocating).
// #define DEBUG_LOG_GC


// Global Constants


#define UINT8_COUNT (UINT8_MAX + 1)

#endif // MERA_COMMON_H