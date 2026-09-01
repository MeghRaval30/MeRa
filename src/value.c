#include <stdio.h>
#include <string.h>

#include "object.h"
#include "memory.h"
#include "value.h"


// Value Array Management

void initValueArray(ValueArray* array) {
    array->values = NULL;
    array->capacity = 0;
    array->count = 0;
}

void writeValueArray(ValueArray* array, Value value) {
    if (array->capacity < array->count + 1) {
        int oldCapacity = array->capacity;
        array->capacity = GROW_CAPACITY(oldCapacity);
        array->values = GROW_ARRAY(Value, array->values, oldCapacity, array->capacity);
    }

    array->values[array->count] = value;
    array->count++;
}

void freeValueArray(ValueArray* array) {
    FREE_ARRAY(Value, array->values, array->capacity);
    initValueArray(array);
}


// Value Operations

void printValue(Value value) {
    switch (value.type) {
        case VAL_BOOL:
            printf(AS_BOOL(value) ? "true" : "false");
            break;
        case VAL_NIL:
            printf("nil");
            break;
        case VAL_NUMBER:
            printf("%g", AS_NUMBER(value));
            break;
        case VAL_COMPLEX: {
            Complex c = AS_COMPLEX(value);
            // Prints: 2 + 4i
            printf("%g + %gi", c.real, c.imag);
            break;
        }
        case VAL_VECTOR3: {
            MeraVector3 v = AS_VECTOR(value);
            // Prints: [1.0, 2.0, 3.0]
            printf("[%g, %g, %g]", v.x, v.y, v.z);
            break;
        }
        case VAL_OBJ:
            printObject(value);
            break;
    }
}

bool valuesEqual(Value a, Value b) {
    if (a.type != b.type) return false;

    switch (a.type) {
        case VAL_BOOL:    return AS_BOOL(a) == AS_BOOL(b);
        case VAL_NIL:     return true;
        case VAL_NUMBER:  return AS_NUMBER(a) == AS_NUMBER(b);
        
        case VAL_COMPLEX: {
            Complex ca = AS_COMPLEX(a);
            Complex cb = AS_COMPLEX(b);
            return ca.real == cb.real && ca.imag == cb.imag;
        }
        
        case VAL_VECTOR3: {
            MeraVector3 va = AS_VECTOR(a);
            MeraVector3 vb = AS_VECTOR(b);
            return va.x == vb.x && va.y == vb.y && va.z == vb.z;
        }
        
        case VAL_OBJ:
            // Standard objects use pointer equality (identity).
            // Strings are interned, so pointer equality works for them too.
            return AS_OBJ(a) == AS_OBJ(b);
        
        default: return false; // Unreachable
    }
}