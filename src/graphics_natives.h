#ifndef MERA_GRAPHICS_NATIVES_H
#define MERA_GRAPHICS_NATIVES_H

// Registers Raylib-backed native functions (window, 2D drawing, input,
// timing) into the global scope. Only compiled in when built with
// `make GRAPHICS=1` (see Makefile and natives.c).
void defineGraphicsNatives();

#endif // MERA_GRAPHICS_NATIVES_H
