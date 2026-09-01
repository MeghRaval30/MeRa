MeRa

MeRa is a high performance, kind of dynamically typed scripting language designed for Game Development, Physics Simulations, and Scientific Computing.

While syntactically very similar to modern scripting languages (JavaScript/Lua), MeRa diverges significantly by it's functioning. I built a custom 128-bit stack architecture to treat mathematical primitives (3D Vectors and Complex Numbers) as first-class value types, completely bypassing heap allocation and garbage collection for high-frequency math operations.

Features

128-bit Value Architecture- Unlike standard dynamic languages that use 64-bit NaN-boxing, MeRa uses a 16-byte Value structure. This allows Vector3 and Complex numbers to live entirely on the stack.

Zero Garbage Collection(GC) Math: Vector arithmetic (vec + vec) and Complex arithmetic happen immediately in CPU registers. No allocations, no GC pauses.

Hybrid Operator Overloading

Fast Path- Native types execute raw C math.

Slow Path- User defined objects allow operator overloading for flexibility.

Scientific Standard Library- Built-in support for numerical integration(Simpson's Rule) (integrate), trigonometry, and complex algebra.

Full OOP- Classes, Single Inheritance, Mixins ready architecture.

Portable C99- Written in clean, dependency-free C99 (linking only -lm). This is the default build; optional 2D graphics support (below) is opt-in and does not affect it.

2D Graphics (opt-in)- Hand-written native bindings to Raylib for windows, drawing, and input. Build with `make GRAPHICS=1`; the default build stays dependency-free.


Syntax & Examples
1. High-Performance Vectors

In most languages, creating a vector hits the heap. In MeRa, it's a primitive.

code
var pos = vec3(0, 10, 0);
var vel = vec3(2, 5, 0);
var gravity = vec3(0, -9.8, 0);

// This vector math happens instantly on the stack
// No objects are created. No GC is triggered.
var new_pos = pos + vel + gravity;

print new_pos; // [2, 5.2, 0]


2. Complex Numbers & Calculus

MeRa includes a numerical solver using Simpson's Rule.

code
// Define a complex number (2 + 4i)
var z = lex(2, 4); 
print z * lex(1, 1); // Complex multiplication

// Define a function to integrate
fun curve(x) {
    return x * x;
}

// Calculate area under y=x^2 from 0 to 10
// Arguments: function, start, end, steps
var area = integrate(curve, 0, 10, 100);
print area; 


3. Classes and Overloading

MeRa feels like a scripting language, but runs like a simulation engine.

code

class Matrix {
    init(val) { this.val = val; }
    
    // Operator overloading
    __add__(other) {
        return Matrix(this.val + other.val);
    }
}

var m1 = Matrix(10);
var m2 = Matrix(20);
print (m1 + m2).val; // 30


4. 2D Graphics (opt-in, requires `make GRAPHICS=1`)

Hand-written bindings to Raylib -- window, drawing, and input, following the
same native-function pattern as everything else in the language.

code

initWindow(800, 450, "MeRa");
setTargetFPS(60);

while (!windowShouldClose()) {
    beginDrawing();
    clearBackground(COLOR_WHITE);
    drawRectangle(350, 200, 50, 50, COLOR_BLUE);
    endDrawing();
}

closeWindow();

See examples/graphics_demo.mera for a runnable version with keyboard input.


 Building & Testing

Default build (dependency-free, matches the "Portable C99" claim above):

code

make
./mera path/to/script.mera

With 2D graphics support (requires a Raylib mingw-w64 build; see
`RAYLIB_DIR` in the Makefile):

code

make GRAPHICS=1
./mera examples/graphics_demo.mera

Regression tests (tests/run_tests.sh runs every case in tests/cases against
the built interpreter and diffs against tests/expected):

code

make
bash tests/run_tests.sh


 Architecture & Internals

For developers interested in contributing, MeRa is built on a Bytecode Virtual Machine.

Standard interpreters (like V8 or LuaJIT) optimize for 64-bit values to fit in CPU registers. MeRa sacrifices memory density (using 128 bits per value) to gain cache locality for math.

The Value Struct (src/value.h):

code

typedef struct {
    ValueType type;
    union {
        bool boolean;
        double number;
        void* obj;       // Heap pointer
        Complex complex; // 2x 32-bit floats (Inline)
        MeraVector3 vec3; // 3x 32-bit floats (Inline)
    } as;
} Value;

By embedding MeraVector3 directly in the union, array access and arithmetic avoid pointer indirection entirely. (Named MeraVector3 rather than Vector3 to avoid clashing with Raylib's own Vector3 type in the optional graphics build -- see CHANGELOG.md.)

The Pipeline

Scanner: Tokenizes source.

Compiler: Single-pass compilation to Bytecode (Pratt Parser).

VM: Stack-based execution loop.

GC: Mark-and-Sweep garbage collector (Stress tested for robustness).

Future Plans

We are looking for contributors to help take MeRa to the next level. Current priorities:

3D Graphics: 2D Raylib bindings exist (window, drawing, input, behind `make GRAPHICS=1`) -- 3D rendering is still open. New bindings are added by hand in src/graphics_natives.c, the same pattern as every other native function.

Module System: Implement import to load code from multiple files.

File I/O: Native functions to read/write files.

FFI: A formalized system for binding C libraries dynamically.

Double-precision math types: Vector3/Complex currently use 32-bit floats for cache density (good for games). Scientific use cases may want a double-precision path -- open design question, not yet decided.



Contributions are welcome!


Please ensure any C code follows the existing style (C99, explicit typing, no compiler warnings).

Directory Structure

src/vm.c: Core interpreter loop.

src/compiler.c: Parsing and bytecode generation.

src/memory.c: Garbage Collector.

src/math_ops.c: Pure C implementations of vector/complex math.

src/natives.c: Bridge between MeRa and C functions.

src/graphics_natives.c: Raylib-backed window/drawing/input bindings (opt-in, `make GRAPHICS=1`).

tests/: Regression suite -- `.mera` cases, expected output, and run_tests.sh.

examples/: Runnable sample scripts, including the graphics demo.

CHANGELOG.md: Notable changes by session/date.
