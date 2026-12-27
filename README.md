# CompGen

CompGen is a specification-driven compiler and native toolchain generator. Its authored inputs are definition/specification files; JSON is the **serialization and interchange format** for the canonical CompGen Definition IR (CDIR), not the preferred authoring language.

## First target: Android AArch64

The first implementation target is Android on AArch64 (ARM64), using the Android NDK toolchain for bootstrap assembly/linking while CompGen grows its own generated toolchain components. Target details are explicit: Android ELF, AAPCS64, Android API level, linker/runtime requirements and debugger transport.

The initial language is a deliberately small, non-optimizing C subset ("MiniC"). The first vertical slice should compile and link a C source file for Android ARM64, then run it on an ARM64 device or emulator.

### Initial C subset

The first milestones support, in order:

1. Integer types: `int`, `unsigned int`, `long`, `unsigned long`, `char`.
2. Function definitions and calls; `main(void)` and arguments.
3. Local scalar variables, assignment and block scope.
4. Integer expressions and explicit C integer conversions.
5. `if`, `while`, `for`, `return`.
6. Pointers, arrays and strings.
7. A small, documented subset of declarations and headers.

Unsupported syntax must produce diagnostics rather than silently miscompile. Floating point, variadic functions, preprocessor compatibility, full hosted C, and C++ are out of scope for the first slice.

## Design rules

- Authored definitions use suitable formats: TOML for project/target configuration, EBNF for grammar, and CGDL for typed semantic, IR, ISA, ABI and debugger declarations.
- Parsers lower those inputs into a versioned, typed CDIR.
- JSON serialization of CDIR is deterministic, schema-versioned, and suitable for caching, interchange and tooling. It is not the source of truth.
- No optimization passes. The pipeline preserves source evaluation order and emits straightforward code.
- Target-specific facts live in target definitions; generator code provides generic mechanisms, not hidden language policy.
- The native debugger is part of the generated toolchain. Android's LLDB remote protocol / lldb-server is the initial integration boundary; a self-hosted debugger backend can replace it incrementally.

## Current bootstrap status

The earlier bootstrap is a Linux x86-64 proof of concept with a tiny MiniC parser, GNU assembly output and a ptrace debugger foundation. It is **not** an Android compiler and does not yet implement the authoring formats/CDIR design described above. The Android files added here establish the target and language design; they do not claim that Android code generation is already working.

See [docs/design.md](docs/design.md), [ROADMAP.md](ROADMAP.md), and the starter authoring files under `specs/android-aarch64/`.

## Linux bootstrap (legacy)

The current C bootstrap still requires C11, GNU make, GNU binutils and json-c. Build and test it with:

```sh
make
make test
```

Its current executable only accepts the original Linux x86-64 JSON specs. Do not pass the Android authoring files to that executable yet.
