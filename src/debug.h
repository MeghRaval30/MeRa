#ifndef MERA_DEBUG_H
#define MERA_DEBUG_H

#include "chunk.h"

// Disassembles an entire chunk of bytecode, printing it to stdout.
// name: Label for the chunk (usually function name or "script").
void disassembleChunk(Chunk* chunk, const char* name);

// Disassembles a single instruction at a specific offset.
// Returns the offset of the *next* instruction.
int disassembleInstruction(Chunk* chunk, int offset);

#endif // MERA_DEBUG_H