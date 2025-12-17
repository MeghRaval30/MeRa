#ifndef MERA_MATH_OPS_H
#define MERA_MATH_OPS_H

#include "value.h"

// ----------------------------------------------------------------------------
// Complex Number Operations
// ----------------------------------------------------------------------------

Value complexAdd(Value a, Value b);
Value complexSub(Value a, Value b);
Value complexMul(Value a, Value b);
Value complexDiv(Value a, Value b);
Value complexNegate(Value a);

// ----------------------------------------------------------------------------
// Vector3 Operations
// ----------------------------------------------------------------------------

Value vectorAdd(Value a, Value b);
Value vectorSub(Value a, Value b);
Value vectorScale(Value vec, double scalar); // vec * number
Value vectorDiv(Value vec, double scalar);   // vec / number
Value vectorNegate(Value a);

// Core vector math (often exposed as native functions)
double vectorMagnitude(Value v);
Value vectorNormalize(Value v);
double vectorDot(Value a, Value b);
Value vectorCross(Value a, Value b);

#endif // MERA_MATH_OPS_H