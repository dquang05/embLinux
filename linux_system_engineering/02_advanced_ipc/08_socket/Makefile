CC = gcc
CFLAGS ?= -std=c11 -Wall -Wextra -Werror -g
CPPFLAGS ?=
LDFLAGS ?=
LDLIBS ?=

SRC_DIR = src
INC_DIR = include
BUILD_DIR = build
SOURCES = $(sort $(wildcard $(SRC_DIR)/*.c))
HEADERS = $(wildcard $(INC_DIR)/*.h)
TARGETS = $(SOURCES:$(SRC_DIR)/%.c=$(BUILD_DIR)/%)

ifeq ($(strip $(SOURCES)),)
all:
	@echo "No source files found in $(SRC_DIR). Nothing to build."
else
all: $(TARGETS)
endif

dir: | $(BUILD_DIR)

$(BUILD_DIR):
	mkdir -p $@

$(BUILD_DIR)/%: $(SRC_DIR)/%.c $(HEADERS) | $(BUILD_DIR)
	$(CC) $(CPPFLAGS) $(CFLAGS) -I$(INC_DIR) $(LDFLAGS) $< $(LDLIBS) -o $@

# Remove only our known executables; retain unrelated files in build/.
clean:
	rm -f -- $(TARGETS)
	@rmdir -- $(BUILD_DIR) 2>/dev/null || :

.PHONY: all clean dir
