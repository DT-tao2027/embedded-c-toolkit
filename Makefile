# 适用于 GCC / Clang / MinGW；MSVC 构建命令见 README.md
CC      ?= gcc
CFLAGS  ?= -std=c99 -Wall -Wextra -Werror -O2 -g
CPPFLAGS += -Iinclude

BUILD := build
SRC   := $(wildcard src/*.c)
HDR   := $(wildcard include/*.h)

.PHONY: all test demo clean

all: $(BUILD)/test_all $(BUILD)/demo_uart

$(BUILD):
	mkdir -p $(BUILD)

$(BUILD)/test_all: $(SRC) tests/test_all.c $(HDR) | $(BUILD)
	$(CC) $(CFLAGS) $(CPPFLAGS) $(SRC) tests/test_all.c -o $@

$(BUILD)/demo_uart: $(SRC) examples/demo_uart_ringbuf.c $(HDR) | $(BUILD)
	$(CC) $(CFLAGS) $(CPPFLAGS) $(SRC) examples/demo_uart_ringbuf.c -o $@

test: $(BUILD)/test_all
	./$(BUILD)/test_all

demo: $(BUILD)/demo_uart
	./$(BUILD)/demo_uart

clean:
	rm -rf $(BUILD)
