# Compiler settings
CC = gcc
# -O3 for max optimization (Game Engine requirement)
# -Isrc to allow including headers from the source directory easily
CFLAGS = -std=c99 -Wall -Wextra -O3 -Isrc

# Link math library
LIBS = -lm

# Directories
SRC_DIR = src
BUILD_DIR = build
TARGET = mera

# Raylib-based graphics bindings (src/graphics_natives.c) are optional and
# excluded from the default build, so the core interpreter stays
# dependency-free (see ReadMe.md). Build with graphics support instead via:
#   make GRAPHICS=1
# Expects the Raylib mingw-w64 package extracted at tools/raylib/<name>/
# (include/ and lib/ subfolders) -- override RAYLIB_DIR to point elsewhere.
RAYLIB_DIR = tools/raylib/raylib-6.0_win64_mingw-w64
GRAPHICS_SRC = $(SRC_DIR)/graphics_natives.c

ALL_SOURCES = $(wildcard $(SRC_DIR)/*.c)

ifdef GRAPHICS
SOURCES = $(ALL_SOURCES)
CFLAGS += -DMERA_WITH_GRAPHICS -I$(RAYLIB_DIR)/include
LIBS += -L$(RAYLIB_DIR)/lib -lraylib -lgdi32 -lwinmm -lopengl32
else
SOURCES = $(filter-out $(GRAPHICS_SRC), $(ALL_SOURCES))
endif

# Generate corresponding object file names in the build directory
OBJECTS = $(patsubst $(SRC_DIR)/%.c, $(BUILD_DIR)/%.o, $(SOURCES))

# Main build target
$(TARGET): $(OBJECTS)
	@echo "Linking $(TARGET)..."
	$(CC) $(CFLAGS) -o $@ $^ $(LIBS)
	@echo "Build successful! Run with ./$(TARGET)"

# Rule to compile source files into object files
$(BUILD_DIR)/%.o: $(SRC_DIR)/%.c | $(BUILD_DIR)
	@echo "Compiling $<..."
	$(CC) $(CFLAGS) -c $< -o $@

# Create build directory if it doesn't exist
$(BUILD_DIR):
	mkdir -p $(BUILD_DIR)

# Clean build files
clean:
	@echo "Cleaning up..."
	rm -rf $(BUILD_DIR) $(TARGET)

# Phony targets (not actual files)
.PHONY: clean