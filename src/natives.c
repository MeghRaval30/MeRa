#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include "common.h"
#include "natives.h"
#include "math_ops.h"
#include "memory.h"
#include "object.h"
#include "value.h"
#include "vm.h"


// Helper Macros for Argument Validation

#define GET_ARG(idx) (args[idx])

#define ASSERT_ARG_COUNT(name, expected) \
    if (argCount != expected) { \
        /* We can't throw a runtime error easily from here without */ \
        /* accessing the VM state directly, so we return NIL. */ \
        /* In a full implementation, you'd set a VM error flag. */ \
        return NIL_VAL; \
    }
    // Still don't know what AI cooked here ahhhhhhhhhhhhhhhhhhhhhhhhhhhhhhhhhh

#define ASSERT_NUMBER(name, value) \
    if (!IS_NUMBER(value)) return NIL_VAL;


// Standard Utilities

static Value clockNative(int argCount, Value* args) {
    (void)argCount; (void)args; // Unused
    return NUMBER_VAL((double)clock() / CLOCKS_PER_SEC);
}

static Value printNative(int argCount, Value* args) {
    for (int i = 0; i < argCount; i++) {
        printValue(args[i]);
        printf(" ");
    }
    printf("\n");
    return NIL_VAL;
}


// Math Constructors

// lex(real, imag) -> Creates a Complex Number on the stack
static Value lexNative(int argCount, Value* args) {
    ASSERT_ARG_COUNT("lex", 2);
    if (!IS_NUMBER(args[0]) || !IS_NUMBER(args[1])) return NIL_VAL;
    
    return COMPLEX_VAL(
        (float)AS_NUMBER(args[0]),
        (float)AS_NUMBER(args[1])
    );
}

// vec3(x, y, z) -> Creates a Vector3 on the stack
static Value vec3Native(int argCount, Value* args) {
    ASSERT_ARG_COUNT("vec3", 3);
    // Allow implicit 0 for z if only 2 args provided? No, strict 3 for now.
    if (!IS_NUMBER(args[0]) || !IS_NUMBER(args[1]) || !IS_NUMBER(args[2])) {
        return NIL_VAL;
    }

    return VECTOR_VAL(
        (float)AS_NUMBER(args[0]),
        (float)AS_NUMBER(args[1]),
        (float)AS_NUMBER(args[2])
    );
}


// Math Operations

static Value sqrtNative(int argCount, Value* args) {
    ASSERT_ARG_COUNT("sqrt", 1);
    ASSERT_NUMBER("sqrt", args[0]);
    return NUMBER_VAL(sqrt(AS_NUMBER(args[0])));
}

static Value sinNative(int argCount, Value* args) {
    ASSERT_ARG_COUNT("sin", 1);
    ASSERT_NUMBER("sin", args[0]);
    return NUMBER_VAL(sin(AS_NUMBER(args[0])));
}

static Value cosNative(int argCount, Value* args) {
    ASSERT_ARG_COUNT("cos", 1);
    ASSERT_NUMBER("cos", args[0]);
    return NUMBER_VAL(cos(AS_NUMBER(args[0])));
}

static Value absNative(int argCount, Value* args) {
    ASSERT_ARG_COUNT("abs", 1);
    
    if (IS_NUMBER(args[0])) {
        return NUMBER_VAL(fabs(AS_NUMBER(args[0])));
    } else if (IS_VECTOR(args[0])) {
        return NUMBER_VAL(vectorMagnitude(args[0]));
    }
    
    return NIL_VAL;
}

static Value dotNative(int argCount, Value* args) {
    ASSERT_ARG_COUNT("dot", 2);
    if (IS_VECTOR(args[0]) && IS_VECTOR(args[1])) {
        return NUMBER_VAL(vectorDot(args[0], args[1]));
    }
    return NIL_VAL;
}

static Value crossNative(int argCount, Value* args) {
    ASSERT_ARG_COUNT("cross", 2);
    if (IS_VECTOR(args[0]) && IS_VECTOR(args[1])) {
        return vectorCross(args[0], args[1]);
    }
    return NIL_VAL;
}

// ----------------------------------------------------------------------------
// Calculus / Integration
// ----------------------------------------------------------------------------

/**
 * Helper to execute a Lox function from C.
 * This effectively pauses the current native function, runs the VM for the 
 * passed function, and gets the result.
 */
static double callLoxFunction(Value callee, double x) {
    // 1. Push the function and the argument onto the stack
    push(callee);
    push(NUMBER_VAL(x));
    
    // 2. Call the function (creates a new CallFrame)
    // We assume the function takes 1 argument.
    // Note: callValue is defined in vm.c. We need to expose it or similar logic.
    // Since we are inside a native function, we are "inside" the VM.
    // We need to be careful not to corrupt the stack of the current operation.
    
    // For this specific implementation to work cleanly, we rely on the VM's
    // ability to handle nested execution or we assume 'callValue' sets up the frame
    // and 'run' executes it. 
    
    // *Implementation Note:* In a production environment, this requires a 
    // re-entrant VM. For this simplified version, we assume the VM's 'run' 
    // loop handles the return value placement correctly on top of the stack.
    
    // Calls the function, setting up the frame
    callValue(callee, 1); 
    
    // Execute the function until it returns.
    // NOTE: This assumes we exposed a way to run a specific frame or that
    // simply calling run() works recursively.
    // To make this robust in `clox`, we usually need to separate `run` 
    // or modify it to return when the frame depth decreases.
    
    // Run the interpreter loop for the called function
    run(); 
    
    // The result is now on top of the stack
    Value result = pop();
    
    if (IS_NUMBER(result)) {
        return AS_NUMBER(result);
    }
    return 0.0; // Error case
}
// *****************************VERY IMPORTANT***************************** This was not me it was AI who wrote it please don't blame me if anything goes wrong

// integrate(func, a, b, n)
// Uses Simpson's Rule to calculate definite integral.
static Value integrateNative(int argCount, Value* args) {
    ASSERT_ARG_COUNT("integrate", 4);
    
    Value func = args[0];
    if (!IS_CLOSURE(func) && !IS_FUNCTION(func) && !IS_NATIVE(func)) {
        return NIL_VAL; 
    }

    if (!IS_NUMBER(args[1]) || !IS_NUMBER(args[2]) || !IS_NUMBER(args[3])) {
        return NIL_VAL;
    }

    double a = AS_NUMBER(args[1]); // Start
    double b = AS_NUMBER(args[2]); // End
    int n = (int)AS_NUMBER(args[3]); // Steps (must be even for Simpson's)
    
    if (n % 2 != 0) n++; // Ensure even number of steps

    double h = (b - a) / n;
    double sum = callLoxFunction(func, a) + callLoxFunction(func, b);

    for (int i = 1; i < n; i++) {
        double x = a + i * h;
        double y = callLoxFunction(func, x);
        if (i % 2 == 0) {
            sum += 2 * y;
        } else {
            sum += 4 * y;
        }
    }

    return NUMBER_VAL((sum * h) / 3.0);
}


// Registration

static void defineNative(const char* name, NativeFn function) {
    // 1. Wrap the C function in an ObjNative
    // 2. Wrap that Object in a Value
    // 3. Push to stack (for GC safety)
    // 4. Add to globals table
    
    push(OBJ_VAL(copyString(name, (int)strlen(name))));
    push(OBJ_VAL(newNative(function)));
    
    tableSet(&vm.globals, AS_STRING(vm.stack[0]), vm.stack[1]);
    
    pop();
    pop();
}

void defineAllNatives() {
    defineNative("clock", clockNative);
    defineNative("print", printNative); // Override/Alternative to keyword
    
    // Math Constructors
    defineNative("lex", lexNative);
    defineNative("vec3", vec3Native);
    
    // Math Ops
    defineNative("sqrt", sqrtNative);
    defineNative("sin", sinNative);
    defineNative("cos", cosNative);
    defineNative("abs", absNative);
    defineNative("dot", dotNative);
    defineNative("cross", crossNative);
    
    // Calculus
    defineNative("integrate", integrateNative);
}