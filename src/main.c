#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "common.h"
#include "chunk.h"
#include "compiler.h"
#include "debug.h"
#include "vm.h"


// Interactive REPL

static void repl() {
    char line[1024];
    for (;;) {
        printf("> ");

        if (!fgets(line, sizeof(line), stdin)) {
            printf("\n");
            break;
        }

        interpret(line);
    }
}


// File Loading

static char* readFile(const char* path) {
    FILE* file = fopen(path, "rb");
    if (file == NULL) {
        fprintf(stderr, "Could not open file \"%s\".\n", path);
        exit(74);
    }

    fseek(file, 0L, SEEK_END);
    size_t fileSize = ftell(file);
    rewind(file);

    char* buffer = (char*)malloc(fileSize + 1);
    if (buffer == NULL) {
        fprintf(stderr, "Not enough memory to read \"%s\".\n", path);
        exit(74);
    }

    size_t bytesRead = fread(buffer, sizeof(char), fileSize, file);
    if (bytesRead < fileSize) {
        fprintf(stderr, "Could not read file \"%s\".\n", path);
        exit(74);
    }
    
    buffer[bytesRead] = '\0';

    fclose(file);
    return buffer;
}

// `import "physics.mera";` resolves relative to the script's own directory
// rather than the process's current directory, so a game still finds its
// library files when launched from somewhere else (a double-click, a
// launcher .exe run from a different cwd, etc).
static void setImportBaseDirFromScriptPath(const char* path) {
    const char* lastSlash = strrchr(path, '/');
    const char* lastBackslash = strrchr(path, '\\');
    const char* separator = lastSlash;
    if (lastBackslash != NULL && (separator == NULL || lastBackslash > separator)) {
        separator = lastBackslash;
    }

    if (separator == NULL) {
        setImportBaseDir(".");
        return;
    }

    size_t dirLen = (size_t)(separator - path);
    char* dir = (char*)malloc(dirLen + 1);
    memcpy(dir, path, dirLen);
    dir[dirLen] = '\0';
    setImportBaseDir(dir);
    // Intentionally not freed: setImportBaseDir() just stores the pointer
    // for the remaining lifetime of the process, which ends with this run.
}

static void runFile(const char* path) {
    setImportBaseDirFromScriptPath(path);

    char* source = readFile(path);
    InterpretResult result = interpret(source);
    free(source);

    if (result == INTERPRET_COMPILE_ERROR) exit(65);
    if (result == INTERPRET_RUNTIME_ERROR) exit(70);
}


// Main Entry Point

int main(int argc, const char* argv[]) {
    initVM();

    if (argc == 1) {
        repl();
    } else if (argc == 2) {
        runFile(argv[1]);
    } else {
        fprintf(stderr, "Usage: mera [path]\n");
        exit(64);
    }

    freeVM();
    return 0;
}