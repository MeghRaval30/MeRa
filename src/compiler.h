#ifndef MERA_COMPILER_H
#define MERA_COMPILER_H

#include "object.h"
#include "vm.h"

// Compiles the source code into a function object containing bytecode.
// Returns NULL if compilation fails.
ObjFunction* compile(const char* source);

// Marks objects owned by the compiler (like the function being compiled) as roots for the garbage collector.
void markCompilerRoots();

// Sets the directory `import "path";` statements resolve relative paths
// against -- normally the directory of the top-level script (see main.c).
// Pass NULL or "" for plain CWD-relative resolution (e.g. REPL mode).
void setImportBaseDir(const char* dir);

#endif // MERA_COMPILER_H