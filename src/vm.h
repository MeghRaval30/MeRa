#ifndef MERA_VM_H
#define MERA_VM_H

#include "object.h"
#include "table.h"
#include "value.h"



#define FRAMES_MAX 64
#define STACK_MAX (FRAMES_MAX * UINT8_COUNT)


typedef struct {
    ObjClosure* closure;
    uint8_t* ip;
    Value* slots;
} CallFrame;

typedef struct {
    CallFrame frames[FRAMES_MAX];
    int frameCount;

    Value stack[STACK_MAX];
    Value* stackTop;

    Table globals;
    Table strings;
    
    // Interned strings for Operator Overloading
    ObjString* initString;
    ObjString* addString;
    ObjString* subString;
    ObjString* mulString;
    ObjString* divString;
    ObjString* gtString;
    ObjString* ltString;
    
    // Garbage Collector State
    ObjUpvalue* openUpvalues;
    size_t bytesAllocated;
    size_t nextGC;
    Obj* objects;
    
    int grayCount;
    int grayCapacity;
    Obj** grayStack;
} VM;

// Global VM instance (for simplicity in this architecture)
extern VM vm;


typedef enum {
    INTERPRET_OK,
    INTERPRET_COMPILE_ERROR,
    INTERPRET_RUNTIME_ERROR
} InterpretResult;

// ----------------------------------------------------------------------------
// Core API
// ----------------------------------------------------------------------------

void initVM();
void freeVM();

// The main entry point for running source code.
InterpretResult interpret(const char* source);

// Stack Manipulation
void push(Value value);
Value pop();
Value peek(int distance);

// Exposed for Natives and Helper functions
bool callValue(Value callee, int argCount);

// Executes code. 
// If 'nested' is true, it returns when the current frame finishes (for 'integrate').
InterpretResult run(); 

#endif // MERA_VM_H
