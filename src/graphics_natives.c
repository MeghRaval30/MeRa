#include <raylib.h>
#include <rlgl.h>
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

// The game canvas is rendered at a fixed resolution into an offscreen
// RenderTexture2D, then scaled (preserving aspect ratio, letterboxed) onto
// the real window in endDrawing(). This is what lets toggleFullscreen()
// switch to the monitor's native resolution without every .mera script
// having to rewrite its drawing math for a different canvas size.
static RenderTexture2D gameCanvas;
static int canvasWidth = 0;
static int canvasHeight = 0;
static bool canvasReady = false;

// Single background-music slot. MeRa has no generic "handle" value type for
// arbitrary C structs yet, so rather than add one just for this, a loaded
// Music stream lives here and every music native operates on it directly.
static Music bgMusic;
static bool musicLoaded = false;

// How the fixed-size canvas maps onto the real window: uniform scale plus
// a centering offset (the letterbox bars). endDrawing() uses this to blit
// the canvas out; the mouse natives use its inverse to convert cursor
// positions back into canvas space. Both must agree, hence one helper.
static void canvasTransform(float* scale, float* offsetX, float* offsetY) {
    int windowWidth = GetScreenWidth();
    int windowHeight = GetScreenHeight();

    float scaleX = (float)windowWidth / (float)canvasWidth;
    float scaleY = (float)windowHeight / (float)canvasHeight;
    float s = scaleX < scaleY ? scaleX : scaleY;

    *scale = s;
    *offsetX = (windowWidth - canvasWidth * s) / 2.0f;
    *offsetY = (windowHeight - canvasHeight * s) / 2.0f;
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

    canvasWidth = (int)AS_NUMBER(args[0]);
    canvasHeight = (int)AS_NUMBER(args[1]);

    InitWindow(canvasWidth, canvasHeight, AS_CSTRING(args[2]));

    gameCanvas = LoadRenderTexture(canvasWidth, canvasHeight);
    canvasReady = true;

    return NIL_VAL;
}

static Value closeWindowNative(int argCount, Value* args) {
    (void)argCount; (void)args;
    if (canvasReady) {
        UnloadRenderTexture(gameCanvas);
        canvasReady = false;
    }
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
    if (canvasReady) BeginTextureMode(gameCanvas);
    return NIL_VAL;
}

static Value endDrawingNative(int argCount, Value* args) {
    (void)argCount; (void)args;

    if (canvasReady) {
        EndTextureMode();

        // Blit the fixed-size canvas onto the real window, scaled to fit
        // and centered (letterboxed) so aspect ratio never distorts --
        // this is what makes fullscreen (a different real resolution) work
        // without the game's own drawing code knowing about it.
        ClearBackground(BLACK);

        float scale, destX, destY;
        canvasTransform(&scale, &destX, &destY);

        // Render textures are stored bottom-up in OpenGL; negative height
        // flips it back the right way up.
        Rectangle source = { 0.0f, 0.0f, (float)canvasWidth, -(float)canvasHeight };
        Rectangle dest = { destX, destY, canvasWidth * scale, canvasHeight * scale };
        DrawTexturePro(gameCanvas.texture, source, dest, (Vector2){ 0.0f, 0.0f }, 0.0f, WHITE);
    }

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

// Raylib's ToggleFullscreen() uses the window's *current* size as the
// fullscreen resolution, so going fullscreen first resizes the window to
// the monitor's native resolution; coming back restores the game's fixed
// canvas size. The canvas-scaling in endDrawing() handles the rest.
static Value toggleFullscreenNative(int argCount, Value* args) {
    (void)argCount; (void)args;

    if (!IsWindowFullscreen()) {
        int monitor = GetCurrentMonitor();
        SetWindowSize(GetMonitorWidth(monitor), GetMonitorHeight(monitor));
        ToggleFullscreen();
    } else {
        ToggleFullscreen();
        SetWindowSize(canvasWidth, canvasHeight);
    }

    return NIL_VAL;
}

static Value isFullscreenNative(int argCount, Value* args) {
    (void)argCount; (void)args;
    return BOOL_VAL(IsWindowFullscreen());
}

// Raylib closes the window automatically on ESC by default. Games that
// want to use ESC for their own back/pause navigation instead should call
// setExitKey(KEY_NULL) and check isKeyPressed(KEY_ESCAPE) themselves.
static Value setExitKeyNative(int argCount, Value* args) {
    ASSERT_ARG_COUNT(1);
    ASSERT_NUMBER(args[0]);
    SetExitKey((int)AS_NUMBER(args[0]));
    return NIL_VAL;
}


// 3D Rendering
//
// One static Camera3D slot (same pattern as bgMusic -- MeRa has no generic
// struct/handle value type yet, so a native-side singleton is the pragmatic
// choice over inventing one just for this). Draw calls between
// beginMode3D()/endMode3D() go through raylib's normal 3D pipeline; the
// canvas render-texture and fullscreen scaling from beginDrawing()/
// endDrawing() are unaffected since they just wrap whatever raylib draws.

static Camera3D camera3D;

static Value setCamera3DNative(int argCount, Value* args) {
    ASSERT_ARG_COUNT(10);
    for (int i = 0; i < 10; i++) ASSERT_NUMBER(args[i]);

    camera3D.position = (Vector3){ (float)AS_NUMBER(args[0]), (float)AS_NUMBER(args[1]), (float)AS_NUMBER(args[2]) };
    camera3D.target   = (Vector3){ (float)AS_NUMBER(args[3]), (float)AS_NUMBER(args[4]), (float)AS_NUMBER(args[5]) };
    camera3D.up       = (Vector3){ (float)AS_NUMBER(args[6]), (float)AS_NUMBER(args[7]), (float)AS_NUMBER(args[8]) };
    camera3D.fovy = (float)AS_NUMBER(args[9]);
    camera3D.projection = CAMERA_PERSPECTIVE;

    return NIL_VAL;
}

static Value beginMode3DNative(int argCount, Value* args) {
    (void)argCount; (void)args;
    BeginMode3D(camera3D);
    return NIL_VAL;
}

static Value endMode3DNative(int argCount, Value* args) {
    (void)argCount; (void)args;
    EndMode3D();
    return NIL_VAL;
}

static Value drawSphereNative(int argCount, Value* args) {
    ASSERT_ARG_COUNT(5);
    for (int i = 0; i < 4; i++) ASSERT_NUMBER(args[i]);
    ASSERT_NUMBER(args[4]);

    Vector3 center = { (float)AS_NUMBER(args[0]), (float)AS_NUMBER(args[1]), (float)AS_NUMBER(args[2]) };
    DrawSphere(center, (float)AS_NUMBER(args[3]), unpackColor(AS_NUMBER(args[4])));
    return NIL_VAL;
}

static Value drawCubeNative(int argCount, Value* args) {
    ASSERT_ARG_COUNT(7);
    for (int i = 0; i < 6; i++) ASSERT_NUMBER(args[i]);
    ASSERT_NUMBER(args[6]);

    Vector3 position = { (float)AS_NUMBER(args[0]), (float)AS_NUMBER(args[1]), (float)AS_NUMBER(args[2]) };
    DrawCube(position, (float)AS_NUMBER(args[3]), (float)AS_NUMBER(args[4]), (float)AS_NUMBER(args[5]), unpackColor(AS_NUMBER(args[6])));
    return NIL_VAL;
}

static Value drawCubeWiresNative(int argCount, Value* args) {
    ASSERT_ARG_COUNT(7);
    for (int i = 0; i < 6; i++) ASSERT_NUMBER(args[i]);
    ASSERT_NUMBER(args[6]);

    Vector3 position = { (float)AS_NUMBER(args[0]), (float)AS_NUMBER(args[1]), (float)AS_NUMBER(args[2]) };
    DrawCubeWires(position, (float)AS_NUMBER(args[3]), (float)AS_NUMBER(args[4]), (float)AS_NUMBER(args[5]), unpackColor(AS_NUMBER(args[6])));
    return NIL_VAL;
}

static Value drawPlaneNative(int argCount, Value* args) {
    ASSERT_ARG_COUNT(6);
    for (int i = 0; i < 5; i++) ASSERT_NUMBER(args[i]);
    ASSERT_NUMBER(args[5]);

    Vector3 center = { (float)AS_NUMBER(args[0]), (float)AS_NUMBER(args[1]), (float)AS_NUMBER(args[2]) };
    Vector2 size = { (float)AS_NUMBER(args[3]), (float)AS_NUMBER(args[4]) };
    DrawPlane(center, size, unpackColor(AS_NUMBER(args[5])));
    return NIL_VAL;
}

static Value drawGridNative(int argCount, Value* args) {
    ASSERT_ARG_COUNT(2);
    ASSERT_NUMBER(args[0]);
    ASSERT_NUMBER(args[1]);
    DrawGrid((int)AS_NUMBER(args[0]), (float)AS_NUMBER(args[1]));
    return NIL_VAL;
}

// Builds the same rotation matrix quatRotateVector() implements (via its
// sandwich-product expansion) in raylib's flat column-major float[16]
// layout, so a body's physics orientation and its rendered orientation are
// guaranteed to agree -- raylib's DrawCube has no rotation parameter at
// all, so a rotated box needs the rlgl matrix stack instead.
static void quatToRlMatrix(float w, float x, float y, float z, float px, float py, float pz, float* m) {
    float xx = x * x, yy = y * y, zz = z * z;
    float xy = x * y, xz = x * z, yz = y * z;
    float wx = w * x, wy = w * y, wz = w * z;

    m[0] = 1 - 2 * (yy + zz); m[4] = 2 * (xy - wz);     m[8]  = 2 * (xz + wy);     m[12] = px;
    m[1] = 2 * (xy + wz);     m[5] = 1 - 2 * (xx + zz); m[9]  = 2 * (yz - wx);     m[13] = py;
    m[2] = 2 * (xz - wy);     m[6] = 2 * (yz + wx);     m[10] = 1 - 2 * (xx + yy); m[14] = pz;
    m[3] = 0;                 m[7] = 0;                 m[11] = 0;                 m[15] = 1;
}

// drawCubeRotated(x,y,z, width,height,depth, qw,qx,qy,qz, color)
static Value drawCubeRotatedNative(int argCount, Value* args) {
    ASSERT_ARG_COUNT(11);
    for (int i = 0; i < 10; i++) ASSERT_NUMBER(args[i]);
    ASSERT_NUMBER(args[10]);

    float m[16];
    quatToRlMatrix(
        (float)AS_NUMBER(args[6]), (float)AS_NUMBER(args[7]), (float)AS_NUMBER(args[8]), (float)AS_NUMBER(args[9]),
        (float)AS_NUMBER(args[0]), (float)AS_NUMBER(args[1]), (float)AS_NUMBER(args[2]),
        m
    );

    rlPushMatrix();
    rlMultMatrixf(m);
    DrawCube((Vector3){ 0.0f, 0.0f, 0.0f }, (float)AS_NUMBER(args[3]), (float)AS_NUMBER(args[4]), (float)AS_NUMBER(args[5]), unpackColor(AS_NUMBER(args[10])));
    rlPopMatrix();

    return NIL_VAL;
}

// drawCubeWiresRotated(x,y,z, width,height,depth, qw,qx,qy,qz, color)
static Value drawCubeWiresRotatedNative(int argCount, Value* args) {
    ASSERT_ARG_COUNT(11);
    for (int i = 0; i < 10; i++) ASSERT_NUMBER(args[i]);
    ASSERT_NUMBER(args[10]);

    float m[16];
    quatToRlMatrix(
        (float)AS_NUMBER(args[6]), (float)AS_NUMBER(args[7]), (float)AS_NUMBER(args[8]), (float)AS_NUMBER(args[9]),
        (float)AS_NUMBER(args[0]), (float)AS_NUMBER(args[1]), (float)AS_NUMBER(args[2]),
        m
    );

    rlPushMatrix();
    rlMultMatrixf(m);
    DrawCubeWires((Vector3){ 0.0f, 0.0f, 0.0f }, (float)AS_NUMBER(args[3]), (float)AS_NUMBER(args[4]), (float)AS_NUMBER(args[5]), unpackColor(AS_NUMBER(args[10])));
    rlPopMatrix();

    return NIL_VAL;
}

static Value drawLine3DNative(int argCount, Value* args) {
    ASSERT_ARG_COUNT(7);
    for (int i = 0; i < 6; i++) ASSERT_NUMBER(args[i]);
    ASSERT_NUMBER(args[6]);

    Vector3 start = { (float)AS_NUMBER(args[0]), (float)AS_NUMBER(args[1]), (float)AS_NUMBER(args[2]) };
    Vector3 end = { (float)AS_NUMBER(args[3]), (float)AS_NUMBER(args[4]), (float)AS_NUMBER(args[5]) };
    DrawLine3D(start, end, unpackColor(AS_NUMBER(args[6])));
    return NIL_VAL;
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

// drawRectangleRounded(x, y, w, h, roundness, color) -- roundness 0..1.
static Value drawRectangleRoundedNative(int argCount, Value* args) {
    ASSERT_ARG_COUNT(6);
    for (int i = 0; i < 6; i++) ASSERT_NUMBER(args[i]);

    Rectangle rec = {
        (float)AS_NUMBER(args[0]), (float)AS_NUMBER(args[1]),
        (float)AS_NUMBER(args[2]), (float)AS_NUMBER(args[3])
    };
    DrawRectangleRounded(rec, (float)AS_NUMBER(args[4]), 16, unpackColor(AS_NUMBER(args[5])));
    return NIL_VAL;
}

// drawRectangleLines(x, y, w, h, thickness, color) -- outline only.
static Value drawRectangleLinesNative(int argCount, Value* args) {
    ASSERT_ARG_COUNT(6);
    for (int i = 0; i < 6; i++) ASSERT_NUMBER(args[i]);

    Rectangle rec = {
        (float)AS_NUMBER(args[0]), (float)AS_NUMBER(args[1]),
        (float)AS_NUMBER(args[2]), (float)AS_NUMBER(args[3])
    };
    DrawRectangleLinesEx(rec, (float)AS_NUMBER(args[4]), unpackColor(AS_NUMBER(args[5])));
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

// Mouse positions are reported in *canvas* coordinates, not window ones --
// the inverse of the letterbox blit in endDrawing(). Without this, cursor
// control would drift away from what's drawn as soon as the window is
// resized or fullscreen is toggled.
static Value getMouseXNative(int argCount, Value* args) {
    (void)argCount; (void)args;
    if (!canvasReady) return NUMBER_VAL((double)GetMouseX());

    float scale, offsetX, offsetY;
    canvasTransform(&scale, &offsetX, &offsetY);
    return NUMBER_VAL(((double)GetMouseX() - offsetX) / scale);
}

static Value getMouseYNative(int argCount, Value* args) {
    (void)argCount; (void)args;
    if (!canvasReady) return NUMBER_VAL((double)GetMouseY());

    float scale, offsetX, offsetY;
    canvasTransform(&scale, &offsetX, &offsetY);
    return NUMBER_VAL(((double)GetMouseY() - offsetY) / scale);
}

static Value isMouseButtonPressedNative(int argCount, Value* args) {
    ASSERT_ARG_COUNT(1);
    ASSERT_NUMBER(args[0]);
    return BOOL_VAL(IsMouseButtonPressed((int)AS_NUMBER(args[0])));
}

static Value isMouseButtonDownNative(int argCount, Value* args) {
    ASSERT_ARG_COUNT(1);
    ASSERT_NUMBER(args[0]);
    return BOOL_VAL(IsMouseButtonDown((int)AS_NUMBER(args[0])));
}

static Value hideCursorNative(int argCount, Value* args) {
    (void)argCount; (void)args;
    HideCursor();
    return NIL_VAL;
}

static Value showCursorNative(int argCount, Value* args) {
    (void)argCount; (void)args;
    ShowCursor();
    return NIL_VAL;
}

// Returns the next queued typed character as a 1-character string, or NIL
// if nothing was typed this frame. Call it in a loop (raylib queues one
// character per call) for text-entry fields such as a leaderboard name.
static Value getCharPressedNative(int argCount, Value* args) {
    (void)argCount; (void)args;
    int c = GetCharPressed();
    if (c == 0) return NIL_VAL;

    char buf[2] = { (char)c, '\0' };
    return OBJ_VAL(copyString(buf, 1));
}


// Text Layout

// measureText(text, fontSize) -> pixel width, for centering labels/buttons.
static Value measureTextNative(int argCount, Value* args) {
    ASSERT_ARG_COUNT(2);
    if (!IS_STRING(args[0])) return NIL_VAL;
    ASSERT_NUMBER(args[1]);

    int width = MeasureText(AS_CSTRING(args[0]), (int)AS_NUMBER(args[1]));
    return NUMBER_VAL((double)width);
}


// Audio (background music only -- see the bgMusic slot near the top of
// this file for why there's no generic Sound/Music handle type yet)

static Value initAudioDeviceNative(int argCount, Value* args) {
    (void)argCount; (void)args;
    InitAudioDevice();
    return NIL_VAL;
}

static Value closeAudioDeviceNative(int argCount, Value* args) {
    (void)argCount; (void)args;
    if (musicLoaded) {
        StopMusicStream(bgMusic);
        UnloadMusicStream(bgMusic);
        musicLoaded = false;
    }
    CloseAudioDevice();
    return NIL_VAL;
}

// loadMusic(path) -> true/false. Replaces any previously loaded track.
static Value loadMusicNative(int argCount, Value* args) {
    ASSERT_ARG_COUNT(1);
    if (!IS_STRING(args[0])) return BOOL_VAL(false);

    if (musicLoaded) {
        StopMusicStream(bgMusic);
        UnloadMusicStream(bgMusic);
        musicLoaded = false;
    }

    bgMusic = LoadMusicStream(AS_CSTRING(args[0]));
    musicLoaded = bgMusic.stream.buffer != NULL;
    return BOOL_VAL(musicLoaded);
}

static Value playMusicNative(int argCount, Value* args) {
    (void)argCount; (void)args;
    if (musicLoaded) PlayMusicStream(bgMusic);
    return NIL_VAL;
}

static Value stopMusicNative(int argCount, Value* args) {
    (void)argCount; (void)args;
    if (musicLoaded) StopMusicStream(bgMusic);
    return NIL_VAL;
}

// Must be called once per frame while music should be audible -- raylib
// streams music in chunks and relies on this to keep the buffer fed.
static Value updateMusicNative(int argCount, Value* args) {
    (void)argCount; (void)args;
    if (musicLoaded) UpdateMusicStream(bgMusic);
    return NIL_VAL;
}

static Value setMusicVolumeNative(int argCount, Value* args) {
    ASSERT_ARG_COUNT(1);
    ASSERT_NUMBER(args[0]);
    if (musicLoaded) SetMusicVolume(bgMusic, (float)AS_NUMBER(args[0]));
    return NIL_VAL;
}

static Value isMusicPlayingNative(int argCount, Value* args) {
    (void)argCount; (void)args;
    if (!musicLoaded) return BOOL_VAL(false);
    return BOOL_VAL(IsMusicStreamPlaying(bgMusic));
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
    defineNative("toggleFullscreen", toggleFullscreenNative);
    defineNative("isFullscreen", isFullscreenNative);
    defineNative("setExitKey", setExitKeyNative);

    defineNative("initAudioDevice", initAudioDeviceNative);
    defineNative("closeAudioDevice", closeAudioDeviceNative);
    defineNative("loadMusic", loadMusicNative);
    defineNative("playMusic", playMusicNative);
    defineNative("stopMusic", stopMusicNative);
    defineNative("updateMusic", updateMusicNative);
    defineNative("setMusicVolume", setMusicVolumeNative);
    defineNative("isMusicPlaying", isMusicPlayingNative);

    defineNative("setCamera3D", setCamera3DNative);
    defineNative("beginMode3D", beginMode3DNative);
    defineNative("endMode3D", endMode3DNative);
    defineNative("drawSphere", drawSphereNative);
    defineNative("drawCube", drawCubeNative);
    defineNative("drawCubeWires", drawCubeWiresNative);
    defineNative("drawCubeRotated", drawCubeRotatedNative);
    defineNative("drawCubeWiresRotated", drawCubeWiresRotatedNative);
    defineNative("drawPlane", drawPlaneNative);
    defineNative("drawGrid", drawGridNative);
    defineNative("drawLine3D", drawLine3DNative);

    defineNative("clearBackground", clearBackgroundNative);
    defineNative("drawRectangle", drawRectangleNative);
    defineNative("drawRectangleRounded", drawRectangleRoundedNative);
    defineNative("drawRectangleLines", drawRectangleLinesNative);
    defineNative("drawCircle", drawCircleNative);
    defineNative("drawText", drawTextNative);
    defineNative("drawFPS", drawFPSNative);

    defineNative("isKeyDown", isKeyDownNative);
    defineNative("isKeyPressed", isKeyPressedNative);
    defineNative("getCharPressed", getCharPressedNative);
    defineNative("getMouseX", getMouseXNative);
    defineNative("getMouseY", getMouseYNative);
    defineNative("isMouseButtonPressed", isMouseButtonPressedNative);
    defineNative("isMouseButtonDown", isMouseButtonDownNative);
    defineNative("hideCursor", hideCursorNative);
    defineNative("showCursor", showCursorNative);
    defineNative("rgba", rgbaNative);
    defineNative("measureText", measureTextNative);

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
    defineGlobalNumber("KEY_BACKSPACE", KEY_BACKSPACE);
    defineGlobalNumber("KEY_TAB", KEY_TAB);
    defineGlobalNumber("KEY_O", KEY_O);
    defineGlobalNumber("KEY_R", KEY_R);
    defineGlobalNumber("KEY_F11", KEY_F11);
    defineGlobalNumber("KEY_NULL", KEY_NULL);
    defineGlobalNumber("MOUSE_LEFT", MOUSE_BUTTON_LEFT);
    defineGlobalNumber("MOUSE_RIGHT", MOUSE_BUTTON_RIGHT);

    // Common colors, pre-packed the same way rgba() would build them.
    defineGlobalNumber("COLOR_WHITE", (double)((255u << 24) | (255u << 16) | (255u << 8) | 255u));
    defineGlobalNumber("COLOR_BLACK", (double)((0u << 24) | (0u << 16) | (0u << 8) | 255u));
    defineGlobalNumber("COLOR_RED",   (double)((230u << 24) | (41u << 16) | (55u << 8) | 255u));
    defineGlobalNumber("COLOR_GREEN", (double)((0u << 24) | (228u << 16) | (48u << 8) | 255u));
    defineGlobalNumber("COLOR_BLUE",  (double)((0u << 24) | (121u << 16) | (241u << 8) | 255u));
    defineGlobalNumber("COLOR_YELLOW",(double)((253u << 24) | (249u << 16) | (0u << 8) | 255u));
    defineGlobalNumber("COLOR_GRAY",  (double)((130u << 24) | (130u << 16) | (130u << 8) | 255u));
}
