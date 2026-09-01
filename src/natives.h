#ifndef MERA_NATIVES_H
#define MERA_NATIVES_H

#include "object.h"

// Registers all built-in native functions (lex, vec3, math, etc.)
// into the global scope.
void defineAllNatives();

// Wraps a NativeFn in an ObjNative and binds it to `name` in the global
// scope. Exposed so other native-registration files (e.g. graphics_natives.c)
// register functions the same GC-safe way this file does.
void defineNative(const char* name, NativeFn function);

#endif // MERA_NATIVES_H