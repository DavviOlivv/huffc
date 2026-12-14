CC ?= gcc

CFLAGS_COMMON  := -std=c17 -Wall -Wextra -Werror -pedantic -Iinclude
CFLAGS_RELEASE := $(CFLAGS_COMMON) -O2
CFLAGS_DEBUG   := $(CFLAGS_COMMON) -g -O0 -fsanitize=address,undefined
LDFLAGS_DEBUG  := -fsanitize=address,undefined

TARGET := huffc

LIB_SRCS := src/huff_error.c \
            src/freq.c \
            src/minheap.c \
            src/huff_tree.c \
            src/bitstream.c \
            src/header.c \
            src/huff_codec.c

CLI_SRC  := src/main.c

RELEASE_OBJS := $(patsubst src/%.c,build/release/%.o,$(LIB_SRCS) $(CLI_SRC))
DEBUG_OBJS   := $(patsubst src/%.c,build/debug/%.o,$(LIB_SRCS) $(CLI_SRC))
TEST_LIB_OBJS := $(patsubst src/%.c,build/test/%.o,$(LIB_SRCS))

TEST_UNIT_BIN := build/test/test_unit
TEST_INT_BIN  := build/test/test_integration

.PHONY: all debug test clean

all: $(TARGET)

$(TARGET): $(RELEASE_OBJS)
	$(CC) $(CFLAGS_RELEASE) -o $@ $^

debug: $(DEBUG_OBJS)
	$(CC) $(CFLAGS_DEBUG) $(LDFLAGS_DEBUG) -o $(TARGET) $^

build/release/%.o: src/%.c
	@mkdir -p $(dir $@)
	$(CC) $(CFLAGS_RELEASE) -c -o $@ $<

build/debug/%.o: src/%.c
	@mkdir -p $(dir $@)
	$(CC) $(CFLAGS_DEBUG) -c -o $@ $<

build/test/%.o: src/%.c
	@mkdir -p $(dir $@)
	$(CC) $(CFLAGS_DEBUG) -c -o $@ $<

$(TEST_UNIT_BIN): tests/test_unit.c $(TEST_LIB_OBJS) tests/test_framework.h
	@mkdir -p $(dir $@)
	$(CC) $(CFLAGS_DEBUG) $(LDFLAGS_DEBUG) -o $@ tests/test_unit.c $(TEST_LIB_OBJS)

$(TEST_INT_BIN): tests/test_integration.c $(TEST_LIB_OBJS) tests/test_framework.h
	@mkdir -p $(dir $@)
	$(CC) $(CFLAGS_DEBUG) $(LDFLAGS_DEBUG) -o $@ tests/test_integration.c $(TEST_LIB_OBJS)

test: $(TEST_UNIT_BIN) $(TEST_INT_BIN)
	./$(TEST_UNIT_BIN)
	./$(TEST_INT_BIN)

clean:
	rm -rf build $(TARGET)
