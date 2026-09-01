# Changelog

Notable changes to MeRa, grouped by working session. This project doesn't
follow a release/version scheme yet, so entries are dated instead.

## 2026-09-01

**VM correctness fixes**
- Fixed `OP_GET_UPVALUE`/`OP_SET_UPVALUE` being completely unhandled in the
  interpreter loop despite being emitted by the compiler. Any closure
  reading or writing a variable captured from an enclosing scope -- including
  `super` inside a method, which compiles to an upvalue read -- silently
  corrupted the bytecode stream from that point on. Confirmed against the
  previously-committed `mera.exe`: `super.speak()` calls were silently
  dropped before this fix.
- Fixed `>`/`<` comparison overloading routing through `__add__` instead of
  dedicated methods. Added `__gt__`/`__lt__` as proper interned, GC-rooted
  method names, matching the existing `__add__`/`__sub__`/`__mul__`/`__div__`
  pattern.
- Fixed `integrate()`'s callback path (`natives.c: callLoxFunction`) never
  checking whether `callValue()` or `run()` actually succeeded, which could
  continue executing against a VM stack already reset by a runtime error
  inside the callback. Now exits with a clear error instead of continuing on
  corrupted state.

**Testing**
- Added the project's first regression test suite: `tests/cases/*.mera` +
  `tests/expected/*.txt` + `tests/run_tests.sh`. Covers closures/upvalues,
  comparison operator overloading, vector/complex math, class inheritance
  and `super`, `integrate()`'s Simpson's-rule numerics, and list literals.

**2D graphics (new, opt-in)**
- Added `src/graphics_natives.c` / `.h`: hand-written native bindings to
  [Raylib](https://www.raylib.com/) for window management, 2D drawing
  (rectangles, circles, text, FPS counter), keyboard input, and a packed-int
  color helper (`rgba()`). Registered the same way every other native
  function is, via `defineNative()`.
- Kept behind `make GRAPHICS=1` rather than folded into the default build,
  so the core interpreter stays dependency-free (no Raylib/OpenGL/etc.
  required) for non-graphics use. See `RAYLIB_DIR` in the Makefile.
- Added `examples/graphics_demo.mera`, a small WASD-movable square, as a
  runnable check that the bindings work end to end.
- Renamed MeRa's internal `Vector3` C struct to `MeraVector3`
  (`value.h`, `value.c`, `math_ops.c`, `vm.c`) to resolve a typedef
  collision with `raylib.h`'s own identically-shaped `Vector3` -- C treats
  two anonymous structs as distinct types even with matching layout, so
  including both headers in the same translation unit failed to compile.
  This is a C-symbol-only rename; the `vec3()` constructor and the
  "Vector3" text in runtime error messages are unchanged.

**Docs**
- Updated `ReadMe.md`: build instructions for both the default and
  `GRAPHICS=1` builds, a graphics code example, corrected the "Future Plans"
  section (arrays/lists were already implemented; 2D Raylib bindings are no
  longer just planned), and added this changelog to the directory structure
  list.
