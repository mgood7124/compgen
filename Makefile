CC ?= cc
CPPFLAGS += -Iinclude
CFLAGS ?= -O2 -g
CFLAGS += -std=c11 -Wall -Wextra -Wpedantic -Werror
JSON_CFLAGS := $(shell pkg-config --cflags json-c 2>/dev/null)
JSON_LIBS := $(shell pkg-config --libs json-c 2>/dev/null)
BUILD := build

.PHONY: all clean test
all: $(BUILD)/compgen $(BUILD)/cgdb

$(BUILD):
	mkdir -p $@

$(BUILD)/compgen: src/compgen.c src/spec.c src/compiler.c include/compgen.h include/spec.h | $(BUILD)
	$(CC) $(CPPFLAGS) $(CFLAGS) $(JSON_CFLAGS) src/compgen.c src/spec.c src/compiler.c -o $@ $(JSON_LIBS)

$(BUILD)/cgdb: src/cgdb.c | $(BUILD)
	$(CC) $(CPPFLAGS) $(CFLAGS) src/cgdb.c -o $@

test: all
	sh tests/smoke.sh

clean:
	rm -rf $(BUILD)
