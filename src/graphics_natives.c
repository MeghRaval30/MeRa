#include <raylib.h>
#include <string.h>

#include "common.h"
#include "graphics_natives.h"
#include "natives.h"
#include "object.h"
#include "value.h"
#include "vm.h"

// Same convention natives.c uses: no VM error channel is available from
// inside a native, so invalid input returns NIL_VAL rather than throwing.

#define ASSERT_ARG_COUNT(expected) \
    if (argCount != (expected)) return NIL_VAL;

#define ASSERT_NUMBER(value) \
    if (!IS_NUMBER(value)) return NIL_VAL;


// Colors are passed around as a single packed 0xRRGGBBAA number (built with
// rgba()) instead of adding a dedicated Value type just for this. Doubles
// represent every integer in this range exactly, so packing/unpacking is
// lossless.

static Color unpackColor(double packed) {
    uint32_t bits = (uint32_t)packed;
    Color c;
    c.r = (bits >> 24) & 0xFF;
    c.g = (bits >> 16) & 0xFF;
    c.b = (bits >> 8) & 0xFF;
    c.a = bits & 0xFF;
    return c;
}

static Value rgbaNative(int argCount, Value* args) {
    ASSERT_ARG_COUNT(4);
    for (int i = 0; i < 4; i++) ASSERT_NUMBER(args[i]);

    uint32_t r = (uint32_t)AS_NUMBER(args[0]) & 0xFF;
    uint32_t g = (uint32_t)AS_NUMBER(args[1]) & 0xFF;
    uint32_t b = (uint32_t)AS_NUMBER(args[2]) & 0xFF;
    uint32_t a = (uint32_t)AS_NUMBER(args[3]) & 0xFF;

    uint32_t packed = (r << 24) | (g << 16) | (b << 8) | a;
    return NUMBER_VAL((double)packed);
}


// Window / Frame Lifecycle

static Value initWindowNative(int argCount, Value* args) {
    ASSERT_ARG_COUNT(3);
    ASSERT_NUMBER(args[0]);
    ASSERT_NUMBER(args[1]);
    if (!IS_STRING(args[2])) return NIL_VAL;

    InitWindow((int)AS_NUMBER(args[0]), (int)AS_NUMBER(args[1]), AS_CSTRING(args[2]));
    return NIL_VAL;
}

static Value closeWindowNative(int argCount, Value* args) {
    (void)argCount; (void)args;
    CloseWindow();
    return NIL_VAL;
}

static Value windowShouldCloseNative(int argCount, Value* args) {
    (void)argCount; (void)args;
    return BOOL_VAL(WindowShouldClose());
}

static Value beginDrawingNative(int argCount, Value* args) {
    (void)argCount; (void)args;
    BeginDrawing();
    return NIL_VAL;
}

static Value endDrawingNative(int argCount, Value* args) {
    (void)argCount; (void)args;
    EndDrawing();
    return NIL_VAL;
}

static Value setTargetFPSNative(int argCount, Value* args) {
    ASSERT_ARG_COUNT(1);
    ASSERT_NUMBER(args[0]);
    SetTargetFPS((int)AS_NUMBER(args[0]));
    return NIL_VAL;
}

static Value getFrameTimeNative(int argCount, Value* args) {
    (void)argCount; (void)args;
    return NUMBER_VAL((double)GetFrameTime());
}

static Value getScreenWidthNative(int argCount, Value* args) {
    (void)argCount; (void)args;
    return NUMBER_VAL((double)GetScreenWidth());
}

static Value getScreenHeightNative(int argCount, Value* args) {
    (void)argCount; (void)args;
    return NUMBER_VAL((double)GetScreenHeight());
}


// Drawing

static Value clearBackgroundNative(int argCount, Value* args) {
    ASSERT_ARG_COUNT(1);
    ASSERT_NUMBER(args[0]);
    ClearBackground(unpackColor(AS_NUMBER(args[0])));
    return NIL_VAL;
}

static Value drawRectangleNative(int argCount, Value* args) {
    ASSERT_ARG_COUNT(5);
    for (int i = 0; i < 4; i++) ASSERT_NUMBER(args[i]);
    ASSERT_NUMBER(args[4]);

    DrawRectangle(
        (int)AS_NUMBER(args[0]), (int)AS_NUMBER(args[1]),
        (int)AS_NUMBER(args[2]), (int)AS_NUMBER(args[3]),
        unpackColor(AS_NUMBER(args[4]))
    );
    return NIL_VAL;
}

static Value drawCircleNative(int argCount, Value* args) {
    ASSERT_ARG_COUNT(4);
    for (int i = 0; i < 3; i++) ASSERT_NUMBER(args[i]);
    ASSERT_NUMBER(args[3]);

    DrawCircle(
        (int)AS_NUMBER(args[0]), (int)AS_NUMBER(args[1]),
        (float)AS_NUMBER(args[2]),
        unpackColor(AS_NUMBER(args[3]))
    );
    return NIL_VAL;
}

static Value drawTextNative(int argCount, Value* args) {
    ASSERT_ARG_COUNT(5);
    if (!IS_STRING(args[0])) return NIL_VAL;
    ASSERT_NUMBER(args[1]);
    ASSERT_NUMBER(args[2]);
    ASSERT_NUMBER(args[3]);
    ASSERT_NUMBER(args[4]);

    DrawText(
        AS_CSTRING(args[0]),
        (int)AS_NUMBER(args[1]), (int)AS_NUMBER(args[2]),
        (int)AS_NUMBER(args[3]),
        unpackColor(AS_NUMBER(args[4]))
    );
    return NIL_VAL;
}

static Value drawFPSNative(int argCount, Value* args) {
    ASSERT_ARG_COUNT(2);
    ASSERT_NUMBER(args[0]);
    ASSERT_NUMBER(args[1]);
    DrawFPS((int)AS_NUMBER(args[0]), (int)AS_NUMBER(args[1]));
    return NIL_VAL;
}


// Input

static Value isKeyDownNative(int argCount, Value* args) {
    ASSERT_ARG_COUNT(1);
    ASSERT_NUMBER(args[0]);
    return BOOL_VAL(IsKeyDown((int)AS_NUMBER(args[0])));
}

static Value isKeyPressedNative(int argCount, Value* args) {
    ASSERT_ARG_COUNT(1);
    ASSERT_NUMBER(args[0]);
    return BOOL_VAL(IsKeyPressed((int)AS_NUMBER(args[0])));
}


// Registration

static void defineGlobalNumber(const char* name, double value) {
    // Mirrors defineNative() in natives.c: relies on being called only
    // during startup (defineAllNatives(), via initVM()) while the stack is
    // still empty, so the two pushes land at fixed slots 0 and 1.
    push(OBJ_VAL(copyString(name, (int)strlen(name))));
    push(NUMBER_VAL(value));

    tableSet(&vm.globals, AS_STRING(vm.stack[0]), vm.stack[1]);

    pop();
    pop();
}

void defineGraphicsNatives() {
    defineNative("initWindow", initWindowNative);
    defineNative("closeWindow", closeWindowNative);
    defineNative("windowShouldClose", windowShouldCloseNative);
    defineNative("beginDrawing", beginDrawingNative);
    defineNative("endDrawing", endDrawingNative);
    defineNative("setTargetFPS", setTargetFPSNative);
    defineNative("getFrameTime", getFrameTimeNative);
    defineNative("getScreenWidth", getScreenWidthNative);
    defineNative("getScreenHeight", getScreenHeightNative);

    defineNative("clearBackground", clearBackgroundNative);
    defineNative("drawRectangle", drawRectangleNative);
    defineNative("drawCircle", drawCircleNative);
    defineNative("drawText", drawTextNative);
    defineNative("drawFPS", drawFPSNative);

    defineNative("isKeyDown", isKeyDownNative);
    defineNative("isKeyPressed", isKeyPressedNative);
    defineNative("rgba", rgbaNative);

    // Common key codes, exposed as globals so scripts don't need to
    // memorize Raylib's raw integer values.
    defineGlobalNumber("KEY_RIGHT", KEY_RIGHT);
    defineGlobalNumber("KEY_LEFT", KEY_LEFT);
    defineGlobalNumber("KEY_UP", KEY_UP);
    defineGlobalNumber("KEY_DOWN", KEY_DOWN);
    defineGlobalNumber("KEY_SPACE", KEY_SPACE);
    defineGlobalNumber("KEY_ENTER", KEY_ENTER);
    defineGlobalNumber("KEY_ESCAPE", KEY_ESCAPE);
    defineGlobalNumber("KEY_W", KEY_W);
    defineGlobalNumber("KEY_A", KEY_A);
    defineGlobalNumber("KEY_S", KEY_S);
    defineGlobalNumber("KEY_D", KEY_D);

    // Common colors, pre-packed the same way rgba() would build them.
    defineGlobalNumber("COLOR_WHITE", (double)((255u << 24) | (255u << 16) | (255u << 8) | 255u));
    defineGlobalNumber("COLOR_BLACK", (double)((0u << 24) | (0u << 16) | (0u << 8) | 255u));
    defineGlobalNumber("COLOR_RED",   (double)((230u << 24) | (41u << 16) | (55u << 8) | 255u));
    defineGlobalNumber("COLOR_GREEN", (double)((0u << 24) | (228u << 16) | (48u << 8) | 255u));
    defineGlobalNumber("COLOR_BLUE",  (double)((0u << 24) | (121u << 16) | (241u << 8) | 255u));
    defineGlobalNumber("COLOR_YELLOW",(double)((253u << 24) | (249u << 16) | (0u << 8) | 255u));
    defineGlobalNumber("COLOR_GRAY",  (double)((130u << 24) | (130u << 16) | (130u << 8) | 255u));
}
