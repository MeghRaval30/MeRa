#ifndef MERA_VALUE_H
#define MERA_VALUE_H

#include "common.h"

// Forward declaration to avoid cyclic dependency between Value and Object
typedef struct Obj Obj;
typedef struct ObjString ObjString;


// Core Data Types

typedef enum {
    VAL_BOOL,
    VAL_NIL, 
    VAL_NUMBER,   // Standard 64-bit double
    VAL_OBJ,      // Heap-allocated object (String, Function, Class, Instance)
    VAL_COMPLEX,  // Stack-allocated Complex Number
    VAL_VECTOR3   // Stack-allocated 3D Vector
} ValueType;

// Mathematical Primitives
// These live entirely on the stack for maximum performance.

typedef struct {
    float real;
    float imag;
} Complex;

// Named MeraVector3 (not Vector3) to avoid a typedef collision with
// raylib.h's identically-shaped Vector3 when graphics_natives.c includes
// both -- C treats two anonymous structs as distinct types even when their
// layout matches exactly.
typedef struct {
    float x;
    float y;
    float z;
} MeraVector3;



// Size breakdown: 4 bytes (Type) + 4 bytes (Padding) + 8-12 bytes (Payload) = 16 bytes.
typedef struct {
    ValueType type;
    union {
        bool boolean;
        double number;
        void* obj;       // Pointers are 64-bit (8 bytes)
        Complex complex; // 2x 32-bit floats (8 bytes)
        MeraVector3 vec3; // 3x 32-bit floats (12 bytes)
    } as;
} Value;

// ----------------------------------------------------------------------------
// Type Checking Macros
// ----------------------------------------------------------------------------

#define IS_BOOL(value)    ((value).type == VAL_BOOL)
#define IS_NIL(value)     ((value).type == VAL_NIL)
#define IS_NUMBER(value)  ((value).type == VAL_NUMBER)
#define IS_OBJ(value)     ((value).type == VAL_OBJ)
#define IS_COMPLEX(value) ((value).type == VAL_COMPLEX)
#define IS_VECTOR(value)  ((value).type == VAL_VECTOR3)

// ----------------------------------------------------------------------------
// Value Unwrapping Macros (Unsafe - Check type first!)
// ----------------------------------------------------------------------------

#define AS_OBJ(value)     ((value).as.obj)
#define AS_BOOL(value)    ((value).as.boolean)
#define AS_NUMBER(value)  ((value).as.number)
#define AS_COMPLEX(value) ((value).as.complex)
#define AS_VECTOR(value)  ((value).as.vec3)

// ----------------------------------------------------------------------------
// Value Constructors
// ----------------------------------------------------------------------------

#define BOOL_VAL(value)   ((Value){VAL_BOOL, {.boolean = value}})
#define NIL_VAL           ((Value){VAL_NIL, {.number = 0}})
#define NUMBER_VAL(val)   ((Value){VAL_NUMBER, {.number = val}})
#define OBJ_VAL(object)   ((Value){VAL_OBJ, {.obj = (void*)object}})

// Was too tired to write all this out manually...

// Helpers for math types require compound literals for the structs
#define COMPLEX_VAL(r, i) \
    ((Value){VAL_COMPLEX, {.complex = (Complex){.real = r, .imag = i}}})

#define VECTOR_VAL(vx, vy, vz) \
    ((Value){VAL_VECTOR3, {.vec3 = (MeraVector3){.x = vx, .y = vy, .z = vz}}})

// ----------------------------------------------------------------------------
// Value Array (Bytecode Constant Pool)
// ----------------------------------------------------------------------------

typedef struct {
    int capacity;
    int count;
    Value* values;
} ValueArray;

void initValueArray(ValueArray* array);
void writeValueArray(ValueArray* array, Value value);
void freeValueArray(ValueArray* array);

// Prints a value to stdout in a user-friendly format
void printValue(Value value);

// Checks equality between two values.
// Note: Handles structural equality for math types.
bool valuesEqual(Value a, Value b);

#endif // MERA_VALUE_H