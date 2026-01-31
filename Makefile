# ============================================================================
#  ajita - Terminal Document Viewer
#  
#  Renders Markdown, HTML, and images in the terminal.
#  License: Public Domain (Unlicense)
# ============================================================================

TARGET   := ajita
VERSION  := 1.0.0

CC       := gcc
CFLAGS   := -Wall -Wextra -O2 -std=c11 -D_GNU_SOURCE -Wno-unused-function
LDFLAGS  := -lm -lpthread

# Directories
SRC_DIR  := src
LIB_DIR  := lib
BIN_DIR  := bin
OBJ_DIR  := $(BIN_DIR)/obj
FMT_DIR  := $(SRC_DIR)/format

# Include paths
CFLAGS   += -I$(LIB_DIR) -I$(SRC_DIR)

# Sources
SRCS     := $(SRC_DIR)/main.c \
            $(SRC_DIR)/detect.c \
            $(SRC_DIR)/render.c \
            $(FMT_DIR)/markdown.c \
            $(FMT_DIR)/html.c \
            $(FMT_DIR)/image.c

# Object files go to bin/obj/, preserving structure
OBJS     := $(patsubst $(SRC_DIR)/%.c,$(OBJ_DIR)/%.o,$(SRCS))

# ============================================================================
#  Targets
# ============================================================================

.PHONY: all clean install uninstall debug release help

all: $(BIN_DIR)/$(TARGET)
	@echo ""
	@echo "  ✓ Built $(TARGET) v$(VERSION)"
	@echo ""

$(BIN_DIR)/$(TARGET): $(OBJS)
	$(CC) $(CFLAGS) -o $@ $(OBJS) $(LDFLAGS)

# Pattern rule for object files
$(OBJ_DIR)/%.o: $(SRC_DIR)/%.c | $(OBJ_DIR) $(OBJ_DIR)/format
	$(CC) $(CFLAGS) -c -o $@ $<

# Create directories
$(OBJ_DIR):
	mkdir -p $(OBJ_DIR)

$(OBJ_DIR)/format:
	mkdir -p $(OBJ_DIR)/format

# Debug build
debug: CFLAGS += -g -DDEBUG -O0
debug: clean all

# Release build
release: CFLAGS += -O3 -DNDEBUG
release: clean all
	strip $(BIN_DIR)/$(TARGET)
	@echo "  ✓ Stripped release build"

# Install
install: all
	install -m 755 $(BIN_DIR)/$(TARGET) /usr/local/bin/$(TARGET)
	@echo "  ✓ Installed to /usr/local/bin/$(TARGET)"

uninstall:
	rm -f /usr/local/bin/$(TARGET)
	@echo "  ✓ Uninstalled"

# Clean - removes entire bin/ directory
clean:
	rm -rf $(BIN_DIR)
	@echo "  ✓ Cleaned"

# Help
help:
	@echo ""
	@echo "  ajita v$(VERSION) - Terminal Document Viewer"
	@echo ""
	@echo "  Targets:"
	@echo "    make            Build ajita"
	@echo "    make debug      Debug build"
	@echo "    make release    Optimized build"
	@echo "    make install    Install to /usr/local/bin"
	@echo "    make clean      Remove build files"
	@echo ""
	@echo "  Output:"
	@echo "    bin/ajita       Executable"
	@echo "    bin/obj/        Object files"
	@echo ""