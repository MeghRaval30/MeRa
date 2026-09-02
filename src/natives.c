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

#ifdef MERA_WITH_GRAPHICS
#include "graphics_natives.h"
#endif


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

// random() -> [0, 1)
static Value randomNative(int argCount, Value* args) {
    (void)argCount; (void)args;
    return NUMBER_VAL((double)rand() / ((double)RAND_MAX + 1.0));
}

// randomRange(lo, hi) -> [lo, hi)
static Value randomRangeNative(int argCount, Value* args) {
    ASSERT_ARG_COUNT("randomRange", 2);
    ASSERT_NUMBER("randomRange", args[0]);
    ASSERT_NUMBER("randomRange", args[1]);
    double lo = AS_NUMBER(args[0]);
    double hi = AS_NUMBER(args[1]);
    double t = (double)rand() / ((double)RAND_MAX + 1.0);
    return NUMBER_VAL(lo + t * (hi - lo));
}

static Value printNative(int argCount, Value* args) {
    for (int i = 0; i < argCount; i++) {
        printValue(args[i]);
        printf(" ");
    }
    printf("\n");
    return NIL_VAL;
}

// str(value) -> string. OP_ADD only concatenates string+string, so building
// UI text like "Score: " + score fails at runtime without this.
static Value strNative(int argCount, Value* args) {
    ASSERT_ARG_COUNT("str", 1);
    Value value = args[0];

    if (IS_STRING(value)) return value;
    if (IS_NIL(value)) return OBJ_VAL(copyString("nil", 3));
    if (IS_BOOL(value)) {
        if (AS_BOOL(value)) return OBJ_VAL(copyString("true", 4));
        return OBJ_VAL(copyString("false", 5));
    }
    if (IS_NUMBER(value)) {
        char buf[32];
        int len = snprintf(buf, sizeof(buf), "%g", AS_NUMBER(value));
        return OBJ_VAL(copyString(buf, len));
    }

    return NIL_VAL; // Objects/vectors/complex: not needed yet, keep minimal.
}

// len(value) -> element count for a list, character count for a string.
static Value lenNative(int argCount, Value* args) {
    ASSERT_ARG_COUNT("len", 1);
    if (IS_STRING(args[0])) return NUMBER_VAL((double)AS_STRING(args[0])->length);
    if (IS_LIST(args[0])) return NUMBER_VAL((double)AS_LIST(args[0])->count);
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

static Value normalizeNative(int argCount, Value* args) {
    ASSERT_ARG_COUNT("normalize", 1);
    if (IS_VECTOR(args[0])) {
        return vectorNormalize(args[0]);
    }
    return NIL_VAL;
}


// ----------------------------------------------------------------------------
// List Mutation
// ----------------------------------------------------------------------------
// Lists could previously only be built as a fixed-size literal and mutated
// by subscript -- there was no way to grow or shrink one from a script.
// appendToList()/deleteFromList() already existed as internal VM helpers
// (used by OP_BUILD_LIST); these just expose them as callable natives.

static Value pushNative(int argCount, Value* args) {
    ASSERT_ARG_COUNT("push", 2);
    if (!IS_LIST(args[0])) return NIL_VAL;
    appendToList(AS_LIST(args[0]), args[1]);
    return args[0];
}

// removeAt(list, index) -> the removed value, or nil if index is out of range.
static Value removeAtNative(int argCount, Value* args) {
    ASSERT_ARG_COUNT("removeAt", 2);
    if (!IS_LIST(args[0])) return NIL_VAL;
    ASSERT_NUMBER("removeAt", args[1]);

    ObjList* list = AS_LIST(args[0]);
    int index = (int)AS_NUMBER(args[1]);
    if (!isValidListIndex(list, index)) return NIL_VAL;

    Value removed = indexFromList(list, index);
    deleteFromList(list, index);
    return removed;
}

// ----------------------------------------------------------------------------
// Calculus / Integration
// ----------------------------------------------------------------------------

/**
 * Executes a MeRa function from C, blocking until it returns.
 * Used by integrate() to call back into interpreted code for each sample point.
 *
 * callValue() and run() can both fail (wrong arity, runtime error inside the
 * callback, stack overflow, etc). Neither failure is recoverable from here:
 * callValue() already reset the VM stack via runtimeError(), and continuing
 * to call run() afterwards would index CallFrame data that no longer
 * corresponds to a live call. So we exit instead of returning a bogus number.
 */
static double callLoxFunction(Value callee, double x) {
    push(callee);
    push(NUMBER_VAL(x));

    if (!callValue(callee, 1)) {
        exit(70);
    }

    if (run() != INTERPRET_OK) {
        exit(70);
    }

    Value result = pop();
    if (IS_NUMBER(result)) {
        return AS_NUMBER(result);
    }

    fprintf(stderr, "Runtime Error: integrate() callback must return a number.\n");
    exit(70);
}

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


// ----------------------------------------------------------------------------
// Leaderboard (simple file-backed high score list)
// ----------------------------------------------------------------------------
// MeRa has no string-splitting/substring natives yet (see ReadMe.md future
// plans), so parsing a persisted leaderboard file in-language isn't
// practical. These two natives keep the file format and parsing entirely
// on the C side; MeRa scripts only ever see/produce a List of [name, score]
// pairs. File format: one "score|name" line per entry.

#define LEADERBOARD_MAX_NAME 32
#define LEADERBOARD_MAX_ENTRIES 200

typedef struct {
    char name[LEADERBOARD_MAX_NAME];
    double score;
} LeaderboardEntry;

static int leaderboardCompare(const void* a, const void* b) {
    double sa = ((const LeaderboardEntry*)a)->score;
    double sb = ((const LeaderboardEntry*)b)->score;
    if (sb > sa) return 1;
    if (sb < sa) return -1;
    return 0;
}

static int loadLeaderboardEntries(const char* path, LeaderboardEntry* out, int maxOut) {
    FILE* file = fopen(path, "r");
    if (file == NULL) return 0;

    int count = 0;
    char line[128];
    while (count < maxOut && fgets(line, sizeof(line), file)) {
        char* bar = strchr(line, '|');
        if (bar == NULL) continue;
        *bar = '\0';

        char* namePart = bar + 1;
        size_t len = strlen(namePart);
        while (len > 0 && (namePart[len - 1] == '\n' || namePart[len - 1] == '\r')) {
            namePart[--len] = '\0';
        }

        out[count].score = atof(line);
        strncpy(out[count].name, namePart, LEADERBOARD_MAX_NAME - 1);
        out[count].name[LEADERBOARD_MAX_NAME - 1] = '\0';
        count++;
    }

    fclose(file);
    return count;
}

static void saveLeaderboardEntries(const char* path, LeaderboardEntry* entries, int count) {
    FILE* file = fopen(path, "w");
    if (file == NULL) return;

    for (int i = 0; i < count; i++) {
        fprintf(file, "%.0f|%s\n", entries[i].score, entries[i].name);
    }

    fclose(file);
}

static Value leaderboardEntriesToList(LeaderboardEntry* entries, int count) {
    ObjList* list = newList();
    push(OBJ_VAL(list)); // GC safety while building nested lists below

    for (int i = 0; i < count; i++) {
        ObjList* pair = newList();
        push(OBJ_VAL(pair));
        appendToList(pair, OBJ_VAL(copyString(entries[i].name, (int)strlen(entries[i].name))));
        appendToList(pair, NUMBER_VAL(entries[i].score));
        pop(); // pair

        appendToList(list, OBJ_VAL(pair));
    }

    pop(); // list
    return OBJ_VAL(list);
}

// loadHighScores(path) -> List of [name, score], sorted highest first.
// Returns an empty list if the file doesn't exist yet.
static Value loadHighScoresNative(int argCount, Value* args) {
    ASSERT_ARG_COUNT("loadHighScores", 1);
    if (!IS_STRING(args[0])) return NIL_VAL;

    LeaderboardEntry entries[LEADERBOARD_MAX_ENTRIES];
    int count = loadLeaderboardEntries(AS_CSTRING(args[0]), entries, LEADERBOARD_MAX_ENTRIES);
    qsort(entries, count, sizeof(LeaderboardEntry), leaderboardCompare);

    return leaderboardEntriesToList(entries, count);
}

// addHighScore(path, name, score, maxEntries) -> updated List of [name, score],
// sorted highest first and truncated to maxEntries. Writes the file.
static Value addHighScoreNative(int argCount, Value* args) {
    ASSERT_ARG_COUNT("addHighScore", 4);
    if (!IS_STRING(args[0]) || !IS_STRING(args[1])) return NIL_VAL;
    ASSERT_NUMBER("addHighScore", args[2]);
    ASSERT_NUMBER("addHighScore", args[3]);

    LeaderboardEntry entries[LEADERBOARD_MAX_ENTRIES];
    int count = loadLeaderboardEntries(AS_CSTRING(args[0]), entries, LEADERBOARD_MAX_ENTRIES);

    if (count < LEADERBOARD_MAX_ENTRIES) {
        strncpy(entries[count].name, AS_CSTRING(args[1]), LEADERBOARD_MAX_NAME - 1);
        entries[count].name[LEADERBOARD_MAX_NAME - 1] = '\0';
        // The file format uses '|' as a delimiter and newlines to separate
        // entries -- strip anything a typed name could smuggle in.
        for (char* p = entries[count].name; *p != '\0'; p++) {
            if (*p == '|' || *p == '\n' || *p == '\r') *p = '_';
        }
        entries[count].score = AS_NUMBER(args[2]);
        count++;
    }

    qsort(entries, count, sizeof(LeaderboardEntry), leaderboardCompare);

    int maxEntries = (int)AS_NUMBER(args[3]);
    if (maxEntries > LEADERBOARD_MAX_ENTRIES) maxEntries = LEADERBOARD_MAX_ENTRIES;
    if (maxEntries < 0) maxEntries = 0;
    if (count > maxEntries) count = maxEntries;

    saveLeaderboardEntries(AS_CSTRING(args[0]), entries, count);
    return leaderboardEntriesToList(entries, count);
}


// Registration

void defineNative(const char* name, NativeFn function) {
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
    srand((unsigned int)time(NULL));

    defineNative("clock", clockNative);
    defineNative("print", printNative); // Override/Alternative to keyword
    defineNative("str", strNative);
    defineNative("len", lenNative);
    defineNative("random", randomNative);
    defineNative("randomRange", randomRangeNative);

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
    defineNative("normalize", normalizeNative);
    defineNative("push", pushNative);
    defineNative("removeAt", removeAtNative);

    // Calculus
    defineNative("integrate", integrateNative);

    // Leaderboard
    defineNative("loadHighScores", loadHighScoresNative);
    defineNative("addHighScore", addHighScoreNative);

#ifdef MERA_WITH_GRAPHICS
    // Raylib-backed window/drawing/input bindings. Only compiled in when
    // built with `make GRAPHICS=1` -- see graphics_natives.c.
    defineGraphicsNatives();
#endif
}