#include <stdarg.h>
#include <stdio.h>
#include <string.h>
#include <time.h>
#include <math.h>

#include "common.h"
#include "compiler.h"
#include "debug.h"
#include "object.h"
#include "memory.h"
#include "vm.h"
#include "math_ops.h"
#include "natives.h"

VM vm;

// ----------------------------------------------------------------------------
// Helpers
// ----------------------------------------------------------------------------

static void resetStack() {
    vm.stackTop = vm.stack;
    vm.frameCount = 0;
    vm.openUpvalues = NULL;
}

static void runtimeError(const char* format, ...) {
    va_list args;
    va_start(args, format);
    vfprintf(stderr, format, args);
    va_end(args);
    fputs("\n", stderr);

    for (int i = vm.frameCount - 1; i >= 0; i--) {
        CallFrame* frame = &vm.frames[i];
        ObjFunction* function = frame->closure->function;
        size_t instruction = frame->ip - function->chunk.code - 1;
        fprintf(stderr, "[line %d] in ", 
            function->chunk.lines[instruction]);
        
        if (function->name == NULL) {
            fprintf(stderr, "script\n");
        } else {
            fprintf(stderr, "%s()\n", function->name->chars);
        }
    }

    resetStack();
}

static bool isFalsey(Value value) {
    return IS_NIL(value) || (IS_BOOL(value) && !AS_BOOL(value));
}

// ----------------------------------------------------------------------------
// Initialization
// ----------------------------------------------------------------------------

void initVM() {
    resetStack();
    vm.objects = NULL;
    vm.bytesAllocated = 0;
    vm.nextGC = 1024 * 1024;

    vm.grayCount = 0;
    vm.grayCapacity = 0;
    vm.grayStack = NULL;

    initTable(&vm.globals);
    initTable(&vm.strings);

    vm.initString = copyString("init", 4);
    vm.addString = copyString("__add__", 7);
    vm.subString = copyString("__sub__", 7);
    vm.mulString = copyString("__mul__", 7);
    vm.divString = copyString("__div__", 7);
    vm.gtString = copyString("__gt__", 6);
    vm.ltString = copyString("__lt__", 6);

    defineAllNatives();
}

void freeVM() {
    freeTable(&vm.globals);
    freeTable(&vm.strings);
    
    vm.initString = NULL;
    vm.addString = NULL;
    vm.subString = NULL;
    vm.mulString = NULL;
    vm.divString = NULL;
    vm.gtString = NULL;
    vm.ltString = NULL;

    freeObjects();
}

// ----------------------------------------------------------------------------
// Stack Operations
// ----------------------------------------------------------------------------

void push(Value value) {
    *vm.stackTop = value;
    vm.stackTop++;
}

Value pop() {
    vm.stackTop--;
    return *vm.stackTop;
}

Value peek(int distance) {
    return vm.stackTop[-1 - distance];
}

// ----------------------------------------------------------------------------
// Method & Call Logic
// ----------------------------------------------------------------------------

static bool call(ObjClosure* closure, int argCount) {
    if (argCount != closure->function->arity) {
        runtimeError("Expected %d arguments but got %d.",
            closure->function->arity, argCount);
        return false;
    }

    if (vm.frameCount == FRAMES_MAX) {
        runtimeError("Stack overflow.");
        return false;
    }

    CallFrame* frame = &vm.frames[vm.frameCount++];
    frame->closure = closure;
    frame->ip = closure->function->chunk.code;
    frame->slots = vm.stackTop - argCount - 1;
    return true;
}

// Forward declarations
static bool invokeFromClass(ObjClass* klass, ObjString* name, int argCount);

// callValue needs to be non-static for natives
bool callValue(Value callee, int argCount) {
    if (IS_OBJ(callee)) {
        switch (OBJ_TYPE(callee)) {
            case OBJ_BOUND_METHOD: {
                ObjBoundMethod* bound = AS_BOUND_METHOD(callee);
                vm.stackTop[-argCount - 1] = bound->receiver;
                return call(bound->method, argCount);
            }
            case OBJ_CLASS: {
                ObjClass* klass = AS_CLASS(callee);
                vm.stackTop[-argCount - 1] = OBJ_VAL(newInstance(klass));
                Value initializer;
                // FIX: klass->methods is a pointer, pass directly
                if (tableGet(klass->methods, vm.initString, &initializer)) {
                    return call(AS_CLOSURE(initializer), argCount);
                } else if (argCount != 0) {
                    runtimeError("Expected 0 arguments but got %d.", argCount);
                    return false;
                }
                return true;
            }
            case OBJ_CLOSURE:
                return call(AS_CLOSURE(callee), argCount);
            case OBJ_NATIVE: {
                NativeFn native = AS_NATIVE(callee);
                Value result = native(argCount, vm.stackTop - argCount);
                vm.stackTop -= argCount + 1;
                push(result);
                return true;
            }
            default:
                break;
        }
    }
    runtimeError("Can only call functions and classes.");
    return false;
}

static bool invokeFromClass(ObjClass* klass, ObjString* name, int argCount) {
    Value method;
    // FIX: klass->methods is a pointer
    if (!tableGet(klass->methods, name, &method)) {
        runtimeError("Undefined property '%s'.", name->chars);
        return false;
    }
    return call(AS_CLOSURE(method), argCount);
}

// Used for Operator Overloading (a.__add__(b)) and normal invocation
static bool invokeMethod(Value receiver, ObjString* name, int argCount) {
    if (!IS_INSTANCE(receiver)) return false;
    
    ObjInstance* instance = AS_INSTANCE(receiver);
    
    Value method;
    // FIX: instance->fields is a pointer
    if (tableGet(instance->fields, name, &method)) {
        vm.stackTop[-argCount - 1] = method;
        return callValue(method, argCount);
    }

    return invokeFromClass(instance->klass, name, argCount);
}

// Helper for OP_INVOKE
static bool invoke(ObjString* name, int argCount) {
    Value receiver = peek(argCount);
    
    if (IS_INSTANCE(receiver)) {
        ObjInstance* instance = AS_INSTANCE(receiver);
        Value value;
        // FIX: instance->fields is a pointer
        if (tableGet(instance->fields, name, &value)) {
            vm.stackTop[-argCount - 1] = value;
            return callValue(value, argCount);
        }
        return invokeFromClass(instance->klass, name, argCount);
    } 
    
    runtimeError("Only instances have methods.");
    return false;
}

static bool bindMethod(ObjClass* klass, ObjString* name) {
    Value method;
    // FIX: klass->methods is a pointer
    if (!tableGet(klass->methods, name, &method)) {
        runtimeError("Undefined property '%s'.", name->chars);
        return false;
    }

    ObjBoundMethod* bound = newBoundMethod(peek(0), AS_CLOSURE(method));
    pop();
    push(OBJ_VAL(bound));
    return true;
}

static void defineMethod(ObjString* name) {
    Value method = peek(0);
    ObjClass* klass = AS_CLASS(peek(1));
    // FIX: klass->methods is a pointer
    tableSet(klass->methods, name, method);
    pop();
}

// ----------------------------------------------------------------------------
// Upvalues
// ----------------------------------------------------------------------------

static ObjUpvalue* captureUpvalue(Value* local) {
    ObjUpvalue* prevUpvalue = NULL;
    ObjUpvalue* upvalue = vm.openUpvalues;
    while (upvalue != NULL && upvalue->location > local) {
        prevUpvalue = upvalue;
        upvalue = upvalue->next;
    }

    if (upvalue != NULL && upvalue->location == local) {
        return upvalue;
    }

    ObjUpvalue* createdUpvalue = newUpvalue(local);
    createdUpvalue->next = upvalue;

    if (prevUpvalue == NULL) {
        vm.openUpvalues = createdUpvalue;
    } else {
        prevUpvalue->next = createdUpvalue;
    }

    return createdUpvalue;
}

static void closeUpvalues(Value* last) {
    while (vm.openUpvalues != NULL && vm.openUpvalues->location >= last) {
        ObjUpvalue* upvalue = vm.openUpvalues;
        upvalue->closed = *upvalue->location;
        upvalue->location = &upvalue->closed;
        vm.openUpvalues = upvalue->next;
    }
}

// ----------------------------------------------------------------------------
// Main Interpreter Loop
// ----------------------------------------------------------------------------

InterpretResult run() {
    CallFrame* frame = &vm.frames[vm.frameCount - 1];
    int startingFrameCount = vm.frameCount;

#define READ_BYTE() (*frame->ip++)
#define READ_SHORT() (frame->ip += 2, (uint16_t)((frame->ip[-2] << 8) | frame->ip[-1]))
#define READ_CONSTANT() (frame->closure->function->chunk.constants.values[READ_BYTE()])
#define READ_STRING() AS_STRING(READ_CONSTANT())

#define BINARY_OP(valueType, c_op, meth_name) \
    do { \
        if (IS_NUMBER(peek(0)) && IS_NUMBER(peek(1))) { \
            double b = AS_NUMBER(pop()); \
            double a = AS_NUMBER(pop()); \
            push(valueType(a c_op b)); \
        } else { \
            Value b = peek(0); \
            Value a = peek(1); \
            if (IS_INSTANCE(a)) { \
                /* Now invokeMethod is defined and visible here */ \
                if (invokeMethod(a, meth_name, 1)) { \
                    frame = &vm.frames[vm.frameCount - 1]; \
                    break; \
                } \
            } \
            runtimeError("Operands must be numbers or support overloading."); \
            return INTERPRET_RUNTIME_ERROR; \
        } \
    } while (false)

    for (;;) {
        #ifdef DEBUG_TRACE_EXECUTION
        printf("          ");
        for (Value* slot = vm.stack; slot < vm.stackTop; slot++) {
            printf("[ ");
            printValue(*slot);
            printf(" ]");
        }
        printf("\n");
        disassembleInstruction(&frame->closure->function->chunk,
            (int)(frame->ip - frame->closure->function->chunk.code));
        #endif

        uint8_t instruction;
        switch (instruction = READ_BYTE()) {
            case OP_CONSTANT: {
                Value constant = READ_CONSTANT();
                push(constant);
                break;
            }
            case OP_NIL: push(NIL_VAL); break;
            case OP_TRUE: push(BOOL_VAL(true)); break;
            case OP_FALSE: push(BOOL_VAL(false)); break;
            case OP_POP: pop(); break;

            case OP_GET_LOCAL: {
                uint8_t slot = READ_BYTE();
                push(frame->slots[slot]);
                break;
            }
            case OP_SET_LOCAL: {
                uint8_t slot = READ_BYTE();
                frame->slots[slot] = peek(0);
                break;
            }
            case OP_GET_GLOBAL: {
                ObjString* name = READ_STRING();
                Value value;
                if (!tableGet(&vm.globals, name, &value)) {
                    runtimeError("Undefined variable '%s'.", name->chars);
                    return INTERPRET_RUNTIME_ERROR;
                }
                push(value);
                break;
            }
            case OP_DEFINE_GLOBAL: {
                ObjString* name = READ_STRING();
                tableSet(&vm.globals, name, peek(0));
                pop();
                break;
            }
            case OP_SET_GLOBAL: {
                ObjString* name = READ_STRING();
                if (tableSet(&vm.globals, name, peek(0))) {
                    tableDelete(&vm.globals, name); 
                    runtimeError("Undefined variable '%s'.", name->chars);
                    return INTERPRET_RUNTIME_ERROR;
                }
                break;
            }
            case OP_GET_UPVALUE: {
                uint8_t slot = READ_BYTE();
                push(*frame->closure->upvalues[slot]->location);
                break;
            }
            case OP_SET_UPVALUE: {
                uint8_t slot = READ_BYTE();
                *frame->closure->upvalues[slot]->location = peek(0);
                break;
            }
            case OP_GET_PROPERTY: {
                if (IS_VECTOR(peek(0))) {
                    MeraVector3 v = AS_VECTOR(peek(0));
                    ObjString* name = READ_STRING();
                    if (name->length == 1) {
                        char c = name->chars[0];
                        pop();
                        if (c == 'x') push(NUMBER_VAL(v.x));
                        else if (c == 'y') push(NUMBER_VAL(v.y));
                        else if (c == 'z') push(NUMBER_VAL(v.z));
                        else {
                            runtimeError("Vector3 has no property '%s'.", name->chars);
                            return INTERPRET_RUNTIME_ERROR;
                        }
                    } else {
                        runtimeError("Vector3 has no property '%s'.", name->chars);
                        return INTERPRET_RUNTIME_ERROR;
                    }
                    break;
                }
                else if (IS_COMPLEX(peek(0))) {
                    Complex c = AS_COMPLEX(peek(0));
                    ObjString* name = READ_STRING();
                    if (name->length == 1) {
                        char ch = name->chars[0];
                        pop(); 
                        if (ch == 'r') push(NUMBER_VAL(c.real));
                        else if (ch == 'i') push(NUMBER_VAL(c.imag));
                        else {
                            runtimeError("Complex has no property '%s'.", name->chars);
                            return INTERPRET_RUNTIME_ERROR;
                        }
                    } else {
                        runtimeError("Complex has no property '%s'.", name->chars);
                        return INTERPRET_RUNTIME_ERROR;
                    }
                    break;
                }
                else if (IS_LIST(peek(0))) {
                     // We don't have list properties yet, but avoiding crash
                     runtimeError("Lists do not have properties.");
                     return INTERPRET_RUNTIME_ERROR;
                }
                else if (!IS_INSTANCE(peek(0))) {
                    runtimeError("Only instances, vectors, and complex numbers have properties.");
                    return INTERPRET_RUNTIME_ERROR;
                }

                ObjInstance* instance = AS_INSTANCE(peek(0));
                ObjString* name = READ_STRING();

                Value value;
                // FIX: instance->fields is a pointer
                if (tableGet(instance->fields, name, &value)) {
                    pop(); 
                    push(value);
                    break;
                }
                
                if (!bindMethod(instance->klass, name)) {
                    return INTERPRET_RUNTIME_ERROR;
                }
                break;
            }
            case OP_SET_PROPERTY: {
                if (IS_VECTOR(peek(1)) || IS_COMPLEX(peek(1))) {
                    runtimeError("Mathematical types are immutable.");
                    return INTERPRET_RUNTIME_ERROR;
                }
                if (!IS_INSTANCE(peek(1))) {
                    runtimeError("Only instances have fields.");
                    return INTERPRET_RUNTIME_ERROR;
                }

                ObjInstance* instance = AS_INSTANCE(peek(1));
                // FIX: instance->fields is a pointer
                tableSet(instance->fields, READ_STRING(), peek(0));
                Value value = pop();
                pop();
                push(value);
                break;
            }
            // <--- NEW: List Creation
            case OP_BUILD_LIST: {
                int itemCount = READ_BYTE();
                ObjList* list = newList();
                
                // Ensure the list has enough capacity
                // In a robust implementation, you might pre-allocate.
                // Here we just append.
                
                // Items are on the stack in order [..., item1, item2]
                // We need to pop them. Note: Popping is Last-In First-Out.
                // So the top of stack is the LAST item.
                
                // We want to fill the list such that list[0] is the first item.
                // The item at 'peek(itemCount - 1)' is the first item.
                
                // Strategy: Allocate array, fill backwards?
                // Or just pop and fill backwards?
                // Let's rely on appendToList logic for safety, but we need
                // to be careful about order.
                
                // Efficient way:
                // 1. Resize list
                // 2. Copy direct from stack
                // 3. Drop stack
                
                // Let's do the simple loop for now
                
                // Since stack is [a, b, c(top)], popping gives c, b, a.
                // So we fill the list from end to start.
                
                // Pre-allocate for speed
                list->items = (Value*)reallocate(NULL, 0, sizeof(Value) * itemCount);
                list->capacity = itemCount;
                list->count = itemCount;

                for (int i = itemCount - 1; i >= 0; i--) {
                    list->items[i] = pop();
                }

                push(OBJ_VAL(list));
                break;
            }
            // <--- NEW: List Subscript Access
            case OP_GET_SUBSCRIPT: {
                Value indexVal = peek(0);
                Value listVal = peek(1);

                if (!IS_LIST(listVal)) {
                    runtimeError("Can only subscript lists.");
                    return INTERPRET_RUNTIME_ERROR;
                }
                
                if (!IS_NUMBER(indexVal)) {
                    runtimeError("List index must be a number.");
                    return INTERPRET_RUNTIME_ERROR;
                }

                ObjList* list = AS_LIST(listVal);
                int index = (int)AS_NUMBER(indexVal);

                if (!isValidListIndex(list, index)) {
                    runtimeError("List index out of bounds.");
                    return INTERPRET_RUNTIME_ERROR;
                }

                Value result = indexFromList(list, index);
                pop(); // index
                pop(); // list
                push(result);
                break;
            }
            // <--- NEW: List Subscript Set
            case OP_SET_SUBSCRIPT: {
                Value value = peek(0);
                Value indexVal = peek(1);
                Value listVal = peek(2);

                if (!IS_LIST(listVal)) {
                    runtimeError("Can only subscript lists.");
                    return INTERPRET_RUNTIME_ERROR;
                }
                
                if (!IS_NUMBER(indexVal)) {
                    runtimeError("List index must be a number.");
                    return INTERPRET_RUNTIME_ERROR;
                }

                ObjList* list = AS_LIST(listVal);
                int index = (int)AS_NUMBER(indexVal);

                if (!isValidListIndex(list, index)) {
                    runtimeError("List index out of bounds.");
                    return INTERPRET_RUNTIME_ERROR;
                }

                storeToList(list, index, value);
                
                pop(); // value
                pop(); // index
                pop(); // list
                push(value); // assignment result
                break;
            }

            case OP_EQUAL: {
                Value b = pop();
                Value a = pop();
                push(BOOL_VAL(valuesEqual(a, b)));
                break;
            }
            case OP_GREATER:  BINARY_OP(BOOL_VAL, >, vm.gtString); break;
            case OP_LESS:     BINARY_OP(BOOL_VAL, <, vm.ltString); break;
            
            case OP_ADD: {
                Value b = peek(0);
                Value a = peek(1);
                
                if (IS_STRING(a) && IS_STRING(b)) {
                    pop(); pop();
                    ObjString* bStr = AS_STRING(b);
                    ObjString* aStr = AS_STRING(a);
                    int length = aStr->length + bStr->length;
                    char* chars = ALLOCATE(char, length + 1);
                    memcpy(chars, aStr->chars, aStr->length);
                    memcpy(chars + aStr->length, bStr->chars, bStr->length);
                    chars[length] = '\0';
                    ObjString* result = takeString(chars, length);
                    push(OBJ_VAL(result));
                }
                else if (IS_NUMBER(a) && IS_NUMBER(b)) {
                    pop(); pop();
                    push(NUMBER_VAL(AS_NUMBER(a) + AS_NUMBER(b)));
                }
                else if (IS_COMPLEX(a)) {
                    pop(); pop();
                    if (IS_COMPLEX(b)) push(complexAdd(a, b));
                    else if (IS_NUMBER(b)) push(complexAdd(a, COMPLEX_VAL(AS_NUMBER(b), 0)));
                    else { runtimeError("Invalid complex operand."); return INTERPRET_RUNTIME_ERROR; }
                }
                else if (IS_VECTOR(a) && IS_VECTOR(b)) {
                    pop(); pop();
                    push(vectorAdd(a, b));
                }
                else if (IS_INSTANCE(a)) {
                    if (invokeMethod(a, vm.addString, 1)) {
                        frame = &vm.frames[vm.frameCount - 1];
                    } else {
                        runtimeError("Object does not support addition.");
                        return INTERPRET_RUNTIME_ERROR;
                    }
                }
                else {
                    runtimeError("Operands must be numbers, strings, complex, or vectors.");
                    return INTERPRET_RUNTIME_ERROR;
                }
                break;
            }
            case OP_SUBTRACT: {
                 Value b = peek(0);
                 Value a = peek(1);
                 
                 if (IS_NUMBER(a) && IS_NUMBER(b)) {
                     pop(); pop();
                     push(NUMBER_VAL(AS_NUMBER(a) - AS_NUMBER(b)));
                 }
                 else if (IS_COMPLEX(a) && IS_COMPLEX(b)) {
                     pop(); pop();
                     push(complexSub(a, b));
                 }
                 else if (IS_VECTOR(a) && IS_VECTOR(b)) {
                     pop(); pop();
                     push(vectorSub(a, b));
                 }
                 else if (IS_INSTANCE(a)) {
                     if (invokeMethod(a, vm.subString, 1)) {
                         frame = &vm.frames[vm.frameCount - 1];
                     } else {
                         runtimeError("Object does not support subtraction.");
                         return INTERPRET_RUNTIME_ERROR;
                     }
                 }
                 else {
                     runtimeError("Invalid operands for subtraction.");
                     return INTERPRET_RUNTIME_ERROR;
                 }
                 break;
            }
            case OP_MULTIPLY: {
                 Value b = peek(0);
                 Value a = peek(1);
                 
                 if (IS_NUMBER(a) && IS_NUMBER(b)) {
                     pop(); pop();
                     push(NUMBER_VAL(AS_NUMBER(a) * AS_NUMBER(b)));
                 }
                 else if (IS_COMPLEX(a) && IS_COMPLEX(b)) {
                     pop(); pop();
                     push(complexMul(a, b));
                 }
                 else if (IS_VECTOR(a) && IS_NUMBER(b)) {
                     pop(); pop();
                     push(vectorScale(a, AS_NUMBER(b)));
                 }
                 else if (IS_NUMBER(a) && IS_VECTOR(b)) {
                     pop(); pop();
                     push(vectorScale(b, AS_NUMBER(a)));
                 }
                 else if (IS_INSTANCE(a)) {
                     if (invokeMethod(a, vm.mulString, 1)) {
                         frame = &vm.frames[vm.frameCount - 1];
                     } else {
                         runtimeError("Object does not support multiplication.");
                         return INTERPRET_RUNTIME_ERROR;
                     }
                 }
                 else {
                     runtimeError("Invalid operands for multiplication.");
                     return INTERPRET_RUNTIME_ERROR;
                 }
                 break;
            }
            case OP_DIVIDE: {
                Value b = peek(0);
                Value a = peek(1);
                
                if (IS_NUMBER(a) && IS_NUMBER(b)) {
                    pop(); pop();
                    push(NUMBER_VAL(AS_NUMBER(a) / AS_NUMBER(b)));
                }
                else if (IS_COMPLEX(a) && IS_COMPLEX(b)) {
                    pop(); pop();
                    push(complexDiv(a, b));
                }
                else if (IS_VECTOR(a) && IS_NUMBER(b)) {
                    pop(); pop();
                    push(vectorDiv(a, AS_NUMBER(b)));
                }
                else if (IS_INSTANCE(a)) {
                     if (invokeMethod(a, vm.divString, 1)) {
                         frame = &vm.frames[vm.frameCount - 1];
                     } else {
                         runtimeError("Object does not support division.");
                         return INTERPRET_RUNTIME_ERROR;
                     }
                 }
                else {
                    runtimeError("Invalid operands for division.");
                    return INTERPRET_RUNTIME_ERROR;
                }
                break;
            }
            
            case OP_NOT:
                push(BOOL_VAL(isFalsey(pop())));
                break;
            case OP_NEGATE:
                if (IS_NUMBER(peek(0))) {
                    push(NUMBER_VAL(-AS_NUMBER(pop())));
                } else if (IS_COMPLEX(peek(0))) {
                    push(complexNegate(pop()));
                } else if (IS_VECTOR(peek(0))) {
                    push(vectorNegate(pop()));
                } else {
                    runtimeError("Operand must be a number, complex, or vector.");
                    return INTERPRET_RUNTIME_ERROR;
                }
                break;

            case OP_PRINT: {
                printValue(pop());
                printf("\n");
                break;
            }
            case OP_JUMP: {
                uint16_t offset = READ_SHORT();
                frame->ip += offset;
                break;
            }
            case OP_JUMP_IF_FALSE: {
                uint16_t offset = READ_SHORT();
                if (isFalsey(peek(0))) frame->ip += offset;
                break;
            }
            case OP_LOOP: {
                uint16_t offset = READ_SHORT();
                frame->ip -= offset;
                break;
            }
            case OP_CALL: {
                int argCount = READ_BYTE();
                if (!callValue(peek(argCount), argCount)) {
                    return INTERPRET_RUNTIME_ERROR;
                }
                frame = &vm.frames[vm.frameCount - 1];
                break;
            }
            case OP_INVOKE: {
                ObjString* method = READ_STRING();
                int argCount = READ_BYTE();
                if (!invoke(method, argCount)) {
                    return INTERPRET_RUNTIME_ERROR;
                }
                frame = &vm.frames[vm.frameCount - 1];
                break;
            }
            case OP_SUPER_INVOKE: {
                ObjString* method = READ_STRING();
                int argCount = READ_BYTE();
                ObjClass* superclass = AS_CLASS(pop());
                if (!invokeFromClass(superclass, method, argCount)) {
                    return INTERPRET_RUNTIME_ERROR;
                }
                frame = &vm.frames[vm.frameCount - 1];
                break;
            }
            case OP_CLOSURE: {
                ObjFunction* function = AS_FUNCTION(READ_CONSTANT());
                ObjClosure* closure = newClosure(function);
                push(OBJ_VAL(closure));
                for (int i = 0; i < closure->upvalueCount; i++) {
                    uint8_t isLocal = READ_BYTE();
                    uint8_t index = READ_BYTE();
                    if (isLocal) {
                        closure->upvalues[i] =
                            captureUpvalue(frame->slots + index);
                    } else {
                        closure->upvalues[i] = frame->closure->upvalues[index];
                    }
                }
                break;
            }
            case OP_CLOSE_UPVALUE:
                closeUpvalues(vm.stackTop - 1);
                pop();
                break;
            case OP_RETURN: {
                Value result = pop();
                closeUpvalues(frame->slots);
                vm.frameCount--;
                if (vm.frameCount == 0) {
                    pop();
                    return INTERPRET_OK;
                }
                
                if (vm.frameCount < startingFrameCount) {
                    vm.stackTop = frame->slots;
                    push(result);
                    return INTERPRET_OK; 
                }

                vm.stackTop = frame->slots;
                push(result);
                frame = &vm.frames[vm.frameCount - 1];
                break;
            }
            case OP_CLASS:
                push(OBJ_VAL(newClass(READ_STRING())));
                break;
            case OP_INHERIT: {
                Value superclass = peek(1);
                if (!IS_CLASS(superclass)) {
                    runtimeError("Superclass must be a class.");
                    return INTERPRET_RUNTIME_ERROR;
                }
                ObjClass* subclass = AS_CLASS(peek(0));
                // FIX: Pass pointer to methods table
                tableAddAll(AS_CLASS(superclass)->methods, subclass->methods);
                pop(); 
                break;
            }
            case OP_METHOD:
                defineMethod(READ_STRING());
                break;
        }
    }

#undef READ_BYTE
#undef READ_SHORT
#undef READ_CONSTANT
#undef READ_STRING
#undef BINARY_OP
}

InterpretResult interpret(const char* source) {
    ObjFunction* function = compile(source);
    if (function == NULL) return INTERPRET_COMPILE_ERROR;

    push(OBJ_VAL(function));
    ObjClosure* closure = newClosure(function);
    pop();
    push(OBJ_VAL(closure));
    call(closure, 0);

    return run();
}