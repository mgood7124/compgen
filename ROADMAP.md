# Roadmap

## Phase 0 — Linux bootstrap (existing, limited)

- [x] C generator skeleton and JSON spec loader.
- [x] Tiny MiniC return-literal compiler for Linux x86-64.
- [x] Non-optimizing policy guard.
- [x] ptrace-based debugger proof of concept.
- [ ] Execute and record the smoke test in CI.

## Phase 1 — Android AArch64 target definition

- [x] Establish Android AArch64 target, ELF, API-level and AAPCS64 authoring definitions.
- [x] Define a small C-subset grammar and initial ISA/ABI/debugger declarations.
- [ ] Implement TOML, EBNF and CGDL parsers.
- [ ] Define and implement the versioned canonical CompGen Definition IR (CDIR).
- [ ] Add deterministic JSON CDIR serialization/deserialization and schema validation.
- [ ] Add import resolution, diagnostics, source locations and dependency graph validation.

## Phase 2 — First Android C vertical slice

- [ ] NDK discovery and toolchain configuration (clang, llvm-as/llvm-mc where applicable, ld.lld, llvm-ar).
- [ ] Parse translation unit containing `int main(void) { return constant; }`.
- [ ] Generate AArch64 assembly using declarative instruction/register definitions.
- [ ] Link an Android PIE ELF with the correct interpreter, ABI and minimum API level.
- [ ] Run on Android ARM64 emulator/device and verify exit status.
- [ ] Add reproducible integration tests using a pinned NDK/API level.

## Phase 3 — Useful MiniC

- [ ] Scalar types, conversions, expressions and local variables.
- [ ] Function calls, parameters, stack frames and calling convention.
- [ ] Control flow and labels.
- [ ] Pointers, arrays and strings.
- [ ] Diagnostics and source mapping.
- [ ] No optimizer: explicitly test that generated instruction order follows the specified lowering rules.

## Phase 4 — Native debugging

- [ ] Emit symbols and line/source mapping.
- [ ] Integrate Android lldb-server remote transport for device/emulator debugging.
- [ ] Generate target register descriptions and breakpoint/watchpoint capabilities from specs.
- [ ] Implement debugger core: process/thread model, register access, memory access, breakpoints, stepping and backtraces.
- [ ] Add DWARF emission/reading and validate against LLDB.
- [ ] Replace external debugger dependencies only when the generated debugger reaches feature parity for the supported subset.

## Phase 5 — Generated toolchain components

- [ ] Generate assembler encoder from ISA definitions.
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
- Supporting multiple architectures before Android AArch64 is useful and tested.
