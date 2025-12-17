#ifndef MERA_COMPILER_H
#define MERA_COMPILER_H

#include "object.h"
#include "vm.h"

// Compiles the source code into a function object containing bytecode.
// Returns NULL if compilation fails.
ObjFunction* compile(const char* source);

// Marks objects owned by the compiler (like the function being compiled) as roots for the garbage collector.
void markCompilerRoots();

#endif // MERA_COMPILER_H