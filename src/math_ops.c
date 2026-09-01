#include <math.h>
#include "math_ops.h"

// ----------------------------------------------------------------------------
// Complex Numbers
// Formulae:
// Add: (a + bi) + (c + di) = (a+c) + (b+d)i
// Mul: (a + bi) * (c + di) = (ac - bd) + (ad + bc)i
// Div: (a + bi) / (c + di) = [(ac + bd) + (bc - ad)i] / (c^2 + d^2)
// I just wanted it yk like I really wanted this one thing. One of the only reason to do this project.
// ----------------------------------------------------------------------------

Value complexAdd(Value a, Value b) {
    Complex c1 = AS_COMPLEX(a);
    Complex c2 = AS_COMPLEX(b);
    return COMPLEX_VAL(c1.real + c2.real, c1.imag + c2.imag);
}

Value complexSub(Value a, Value b) {
    Complex c1 = AS_COMPLEX(a);
    Complex c2 = AS_COMPLEX(b);
    return COMPLEX_VAL(c1.real - c2.real, c1.imag - c2.imag);
}

Value complexMul(Value a, Value b) {
    Complex c1 = AS_COMPLEX(a);
    Complex c2 = AS_COMPLEX(b);
    float real = (c1.real * c2.real) - (c1.imag * c2.imag);
    float imag = (c1.real * c2.imag) + (c1.imag * c2.real);
    return COMPLEX_VAL(real, imag);
}

Value complexDiv(Value a, Value b) {
    Complex c1 = AS_COMPLEX(a);
    Complex c2 = AS_COMPLEX(b);
    
    float denom = (c2.real * c2.real) + (c2.imag * c2.imag);
    if (denom == 0) return NIL_VAL; // Prevent division by zero

    float real = ((c1.real * c2.real) + (c1.imag * c2.imag)) / denom;
    float imag = ((c1.imag * c2.real) - (c1.real * c2.imag)) / denom;
    return COMPLEX_VAL(real, imag);
}

Value complexNegate(Value a) {
    Complex c = AS_COMPLEX(a);
    return COMPLEX_VAL(-c.real, -c.imag);
}


// Vector3

Value vectorAdd(Value a, Value b) {
    MeraVector3 v1 = AS_VECTOR(a);
    MeraVector3 v2 = AS_VECTOR(b);
    return VECTOR_VAL(v1.x + v2.x, v1.y + v2.y, v1.z + v2.z);
}

Value vectorSub(Value a, Value b) {
    MeraVector3 v1 = AS_VECTOR(a);
    MeraVector3 v2 = AS_VECTOR(b);
    return VECTOR_VAL(v1.x - v2.x, v1.y - v2.y, v1.z - v2.z);
}

Value vectorScale(Value vec, double scalar) {
    MeraVector3 v = AS_VECTOR(vec);
    // Cast to float to maintain struct compactness
    float s = (float)scalar; 
    return VECTOR_VAL(v.x * s, v.y * s, v.z * s);
}

Value vectorDiv(Value vec, double scalar) {
    if (scalar == 0) return NIL_VAL; // Safety check
    MeraVector3 v = AS_VECTOR(vec);
    float s = (float)scalar;
    return VECTOR_VAL(v.x / s, v.y / s, v.z / s);
}

Value vectorNegate(Value a) {
    MeraVector3 v = AS_VECTOR(a);
    return VECTOR_VAL(-v.x, -v.y, -v.z);
}


// Advanced Vector Math (Used by Native Functions)

double vectorMagnitude(Value v) {
    MeraVector3 vec = AS_VECTOR(v);
    return sqrt((vec.x * vec.x) + (vec.y * vec.y) + (vec.z * vec.z));
}

Value vectorNormalize(Value v) {
    double mag = vectorMagnitude(v);
    if (mag == 0) return v; // Don't divide by zero
    return vectorDiv(v, mag);
}

double vectorDot(Value a, Value b) {
    MeraVector3 v1 = AS_VECTOR(a);
    MeraVector3 v2 = AS_VECTOR(b);
    return (v1.x * v2.x) + (v1.y * v2.y) + (v1.z * v2.z);
}

Value vectorCross(Value a, Value b) {
    MeraVector3 v1 = AS_VECTOR(a);
    MeraVector3 v2 = AS_VECTOR(b);
    
    float x = (v1.y * v2.z) - (v1.z * v2.y);
    float y = (v1.z * v2.x) - (v1.x * v2.z);
    float z = (v1.x * v2.y) - (v1.y * v2.x);
    
    return VECTOR_VAL(x, y, z);
}