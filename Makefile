.DEFAULT_GOAL := all
CC ?= cc
CPPFLAGS += -Iinclude
PROFILE ?= debug
ifeq ($(PROFILE),release)
CFLAGS ?= -O2 -g0 -pipe
else ifeq ($(PROFILE),debug)
CFLAGS ?= -O2 -g
else
$(error Unsupported PROFILE '$(PROFILE)'; choose debug or release)
endif
CFLAGS += -std=c11 -Wall -Wextra -Wpedantic -Werror
JSON_CFLAGS := $(shell pkg-config --cflags json-c 2>/dev/null)
JSON_LIBS := $(shell pkg-config --libs json-c 2>/dev/null)
BUILD := build

clean: ; rm -rf $(BUILD)

.PHONY: all clean test test-android test-termux test-vm termux-elf-clean
all: $(BUILD)/compgen $(BUILD)/cgdb $(BUILD)/cg-android $(BUILD)/cg-termux $(BUILD)/cg-ld-reloc $(BUILD)/cg-ld-merge $(BUILD)/cg-vm termux-elf-clean

termux-elf-clean: $(BUILD)/compgen $(BUILD)/cgdb $(BUILD)/cg-android $(BUILD)/cg-termux $(BUILD)/cg-ld-reloc $(BUILD)/cg-ld-merge
	@if command -v termux-elf-cleaner >/dev/null 2>&1; then \
		for f in $^; do termux-elf-cleaner "$$f" || exit 1; done; \
	else echo "termux-elf-cleaner not found; skipping ELF cleanup"; fi

$(BUILD):
	mkdir -p $@

$(BUILD)/compgen: src/compgen.c src/spec.c src/compiler.c include/compgen.h include/spec.h | $(BUILD)
	$(CC) $(CPPFLAGS) $(CFLAGS) $(JSON_CFLAGS) src/compgen.c src/spec.c src/compiler.c -o $@ $(JSON_LIBS)

$(BUILD)/cgdb: src/cgdb.c | $(BUILD)
	$(CC) $(CPPFLAGS) $(CFLAGS) src/cgdb.c -o $@

$(BUILD)/cg-android: src/android.c | $(BUILD)
	$(CC) $(CPPFLAGS) $(CFLAGS) $(JSON_CFLAGS) src/android.c -o $@ $(JSON_LIBS)

test: all
	sh tests/smoke.sh
	sh tests/android-smoke.sh
	sh tests/termux-smoke.sh
	sh tests/vm-smoke.sh

$(BUILD)/vm-spec.h: specs/vm/stack8.toml specs/vm/semantic-machine.toml tools/gen-vm.py | $(BUILD)
	python3 tools/gen-vm.py $< $@

$(BUILD)/vm-assembler.json: specs/vm/stack8.toml specs/vm/assembler.toml tools/gen-vm-assembler.py | $(BUILD)
	python3 tools/gen-vm-assembler.py specs/vm/stack8.toml specs/vm/assembler.toml $@

$(BUILD)/cg-vm: src/vm.c $(BUILD)/vm-spec.h | $(BUILD)
	$(CC) $(CPPFLAGS) $(CFLAGS) -I$(BUILD) src/vm.c -o $@

test-vm: $(BUILD)/cg-vm $(BUILD)/vm-assembler.json
	python3 tools/asm-vm.py $(BUILD)/vm-assembler.json examples/vm/add.asm $(BUILD)/add.cgvm
	python3 cg-vm/generate.py examples/vm/control.mc $(BUILD)/control.cgvm
	sh tests/vm-smoke.sh

$(BUILD)/a64-encodings.h: specs/termux-aarch64/isa.cgdl tools/gen-a64-encodings.py | $(BUILD)
	python3 tools/gen-a64-encodings.py $< $@

$(BUILD)/cg-termux: src/termux.c $(BUILD)/a64-encodings.h | $(BUILD)
	$(CC) $(CPPFLAGS) $(CFLAGS) $(JSON_CFLAGS) -I$(BUILD) src/termux.c -o $@ $(JSON_LIBS)

$(BUILD)/elf-spec.h: specs/termux-aarch64/elf64.toml tools/gen-elf-spec.py | $(BUILD)
	python3 tools/gen-elf-spec.py $< $@

$(BUILD)/cg-ld-reloc: src/reloc-link.c $(BUILD)/elf-spec.h | $(BUILD)
	$(CC) $(CPPFLAGS) $(CFLAGS) -I$(BUILD) src/reloc-link.c -o $@

$(BUILD)/cg-ld-merge: src/reloc-merge.c | $(BUILD)
	$(CC) $(CPPFLAGS) $(CFLAGS) src/reloc-merge.c -o $@

test-termux: $(BUILD)/cg-termux $(BUILD)/cg-ld-reloc $(BUILD)/cg-ld-merge
	sh tests/termux-smoke.sh

test-android: $(BUILD)/cg-android
	@test -n "$(ANDROID_CLANG)" || (echo "Set ANDROID_CLANG to the NDK target clang executable" >&2; exit 2)
	$(BUILD)/cg-android --source examples/android-aarch64/hello.c --assembly $(BUILD)/hello.S --cdir $(BUILD)/hello.cdir.json
	$(BUILD)/cg-android --source examples/android-aarch64/hello.c --assembly $(BUILD)/hello-link.S --link --clang "$(ANDROID_CLANG)" --output $(BUILD)/hello-android
