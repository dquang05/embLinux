CC = gcc
CFLAGS ?= -std=c17 -Wall -Wextra -Werror -g -O0
SOURCES := $(wildcard src/*.c)
LABS := $(patsubst src/%.c,build/%,$(SOURCES))

all: $(LABS)

build:
	@mkdir -p $@

build/04_thread_lab: override CFLAGS += -pthread
build/%: src/%.c | build
	$(CC) $(CPPFLAGS) $(CFLAGS) $< $(LDFLAGS) $(LDLIBS) -o $@

clean:
	rm -rf -- ./build

.PHONY: all clean
