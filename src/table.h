#ifndef MERA_TABLE_H
#define MERA_TABLE_H

#include "common.h"
#include "value.h"

// Forward declaration
typedef struct ObjString ObjString;

typedef struct {
    ObjString* key;
    Value value;
} Entry;

typedef struct Table {
    int count;
    int capacity;
    Entry* entries;
} Table;

// Initialize a new empty table
void initTable(Table* table);

// Free all memory associated with the table
void freeTable(Table* table);

// Retrieve a value by key. Returns true if found.
bool tableGet(Table* table, ObjString* key, Value* value);

// Insert or update a value. Returns true if a new key was added.
bool tableSet(Table* table, ObjString* key, Value value);

// Delete an entry. Returns true if the key existed.
bool tableDelete(Table* table, ObjString* key);

// Copy all entries from one table to another (used for class inheritance)
void tableAddAll(Table* from, Table* to);

// Specialized lookup for string interning.
ObjString* tableFindString(Table* table, const char* chars, int length, uint32_t hash);

// Garbage Collection helper: Removes unmarked (white) objects from the table.
void tableRemoveWhite(Table* table);

// FIX: Added missing declaration for GC marking
void markTable(Table* table);

#endif // MERA_TABLE_H