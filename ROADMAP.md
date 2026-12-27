# Roadmap

## Phase 0 — Linux bootstrap (existing, limited)

- [x] C generator skeleton and JSON spec loader.
- [x] Tiny MiniC return-literal compiler for Linux x86-64.
- [x] Non-optimizing policy guard.
- [x] ptrace-based debugger proof of concept.
- [ ] Execute and record the smoke test in CI.

## Phase 1 — Android AArch64 first vertical slice

- [x] Android AArch64 target, ELF, API-level and AAPCS64 authoring definitions.
- [x] MiniC example and host-built C11 compiler driver.
- [x] Parse `int main(void) { return integer-literal; }`.
- [x] Emit AArch64 assembly using the AAPCS64 integer return register.
- [x] Optional NDK clang PIE link step.
- [x] Host-side smoke tests for valid and rejected input.
- [ ] Run generated ELF on an Android ARM64 emulator/device.
- [ ] Add pinned NDK/API integration CI.

## Phase 2 — Definitions and canonical IR

- [ ] Implement TOML, EBNF and CGDL parsers.
- [ ] Define typed, source-located CDIR nodes and import/dependency resolution.
- [ ] Implement deterministic JSON CDIR serialization/deserialization.
- [ ] Make target/ABI/ISA definitions drive validation and code emission.
- [ ] Add round-trip and invalid-spec tests.

## Phase 3 — Useful MiniC

- [ ] Scalar types, conversions, expressions and local variables.
- [ ] Function calls, parameters, stack frames and calling convention.
- [ ] Control flow: blocks, if/else, while and for.
- [ ] Pointers, arrays and strings.
- [ ] Diagnostics with file/line/column locations.
- [ ] No optimizer: test preservation of observable evaluation order.

## Phase 4 — Native debugging

- [ ] Integrate Android lldb-server remote protocol.
- [ ] Emit DWARF symbols and line/source mapping.
- [ ] Generate target register descriptions from ISA/ABI definitions.
- [ ] Debugger core: threads, registers, memory, breakpoints, stepping and backtraces.
- [ ] Validate interoperability with LLDB.
- [ ] Replace external debugger dependencies only after feature parity for MiniC.

## Phase 5 — Generated toolchain components

- [ ] Generate AArch64 assembler encoder from ISA definitions.
- [ ] Generate ELF object writer and relocation handling.
- [ ] Generate static linker for the supported Android ELF subset.
- [ ] Generate archive and symbol utilities.
- [ ] Generate runtime/startup objects from ABI and runtime definitions.
- [ ] Keep host tools separate from target artifacts.

## Non-goals for the first release

- Optimizing compiler passes.
- Full ISO C conformance or libc reimplementation.
- Android Java/Kotlin compilation.
- C++.
- Multiple architectures before Android AArch64 is useful and tested.
