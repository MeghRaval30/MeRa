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

Portable C99- Written in clean, dependency-free C99 (linking only -lm).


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
        Vector3 vec3;    // 3x 32-bit floats (Inline)
    } as;
} Value;

By embedding Vector3 directly in the union, array access and arithmetic avoid pointer indirection entirely.

The Pipeline

Scanner: Tokenizes source.

Compiler: Single-pass compilation to Bytecode (Pratt Parser).

VM: Stack-based execution loop.

GC: Mark-and-Sweep garbage collector (Stress tested for robustness).

Future Plans

We are looking for contributors to help take MeRa to the next level. Current priorities:

Native Arrays/Lists: Implement ObjList for holding collections of data.

Raylib Integration: Bind C graphics functions to allow MeRa to open windows and render 3D geometry.

Module System: Implement import to load code from multiple files.

File I/O: Native functions to read/write files.

FFI: A formalized system for binding C libraries dynamically.



Contributions are welcome!


Please ensure any C code follows the existing style (C99, explicit typing, no compiler warnings).

Directory Structure

src/vm.c: Core interpreter loop.

src/compiler.c: Parsing and bytecode generation.

src/memory.c: Garbage Collector.

src/math_ops.c: Pure C implementations of vector/complex math.

src/natives.c: Bridge between MeRa and C functions.
