#ifndef MERA_CHUNK_H
#define MERA_CHUNK_H

#include "common.h"
#include "value.h"

// ----------------------------------------------------------------------------
// Operation Codes (Instructions)
// ----------------------------------------------------------------------------

typedef enum {
    OP_CONSTANT,      // Load a constant from the pool
    OP_NIL,           // Push nil
    OP_TRUE,          // Push true
    OP_FALSE,         // Push false
    
    // Stack Manipulation
    OP_POP,           // Pop top value
    OP_GET_LOCAL,     // Read local variable
    OP_SET_LOCAL,     // Write local variable
    OP_GET_GLOBAL,    // Read global variable
    OP_DEFINE_GLOBAL, // Create global variable
    OP_SET_GLOBAL,    // Write global variable
    OP_GET_UPVALUE,   // Read closure capture
    OP_SET_UPVALUE,   // Write closure capture
    
    // Object Properties
    OP_GET_PROPERTY,  // obj.field
    OP_SET_PROPERTY,  // obj.field = val
    
    // Lists (Arrays)
    OP_BUILD_LIST,    // Create a list. Operand: element count.
    OP_GET_SUBSCRIPT, // list[index]
    OP_SET_SUBSCRIPT, // list[index] = value
    
    // Comparison
    OP_EQUAL,         // ==
    OP_GREATER,       // >
    OP_LESS,          // <
    
    // Arithmetic (Polymorphic: Number, Complex, Vector)
    OP_ADD,           // +
    OP_SUBTRACT,      // -
    OP_MULTIPLY,      // *
    OP_DIVIDE,        // /
    OP_NOT,           // !
    OP_NEGATE,        // - (Unary)
    
    // Control Flow
    OP_PRINT,         // print statement
    OP_JUMP,          // Unconditional jump
    OP_JUMP_IF_FALSE, // Conditional jump
    OP_LOOP,          // Backward jump
    OP_CALL,          // Function call
    OP_INVOKE,        // Method call optimization
    OP_SUPER_INVOKE,  // super.method()
    
    // Closures and Classes
    OP_CLOSURE,       // Create closure
    OP_CLOSE_UPVALUE, // Hoist stack variable to heap
    OP_RETURN,        // Return from function
    OP_CLASS,         // Define class
    OP_INHERIT,       // Inherit from superclass
    OP_METHOD         // Define method
} OpCode;


// Bytecode Container

typedef struct {
    int count;
    int capacity;
    uint8_t* code;     
    int* lines;         
    ValueArray constants; 
} Chunk;

// Future Planning 
// Initialize a new empty chunk
void initChunk(Chunk* chunk);

// Release memory used by the chunk
void freeChunk(Chunk* chunk);

// Append a byte (opcode or operand) to the chunk
void writeChunk(Chunk* chunk, uint8_t byte, int line);

// Add a constant to the pool and return its index
int addConstant(Chunk* chunk, Value value);

#endif // MERA_CHUNK_H