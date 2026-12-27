# Roadmap

## Phase 0 — Bootstrap infrastructure

- [x] C generator skeleton and JSON spec loader.
- [x] Tiny MiniC return-literal compiler prototype.
- [x] Non-optimizing policy guard.
- [x] Linux ptrace debugger proof of concept.
- [ ] Execute and record smoke tests in CI.

## Phase 1 — Native Termux AArch64 target

- [ ] Establish Termux-native ELF, ABI, dynamic loader and system-library target definition.
- [ ] Remove NDK assumptions from the primary target and build/test path.
- [ ] Discover system include/library/startup paths from Termux environment and pkg-config.
- [ ] Implement TOML, EBNF and CGDL parsers.
- [ ] Define typed CDIR, deterministic JSON serialization/deserialization and schema validation.
- [ ] Add imports, source locations, diagnostics and dependency validation.

## Phase 2 — Compiler front end and object generation

- [ ] Parse a documented MiniC subset with typed AST/CDIR.
- [ ] Generate AArch64 machine instructions from ISA/register specifications.
- [ ] Generate ELF64 relocatable objects and relocation records.
- [ ] Implement symbol tables, sections, string/symbol tables and diagnostics.
- [ ] Add ABI-conforming stack frames, calls, parameters and returns.
- [ ] Keep code generation deterministic and non-optimizing.

## Phase 3 — Native linker and system libraries

- [ ] Implement ELF symbol resolution and supported AArch64 relocations.
- [ ] Support static archives and shared-library dependencies.
- [ ] Read system startup objects and link against installed Termux libc and other shared libraries.
- [ ] Resolve default search paths from Termux environment/configuration; never hardcode a prefix.
- [ ] Support conventional include/library flags and pkg-config metadata.
- [ ] Generate native PIE executables with correct ELF interpreter and dynamic section.
- [ ] Test execution and dynamic loading on Termux AArch64.

## Phase 4 — Remaining generated tools

- [ ] Generate assembler from ISA definitions.
- [ ] Generate archive, symbol, object inspection and disassembly utilities.
- [ ] Define staged self-hosting bootstrap and reproducible rebuild tests.
- [ ] Do not make external assembler/linker wrappers the final generated tools.

## Phase 5 — Native debugger

- [ ] Emit symbols and source/line mapping; add DWARF support.
- [ ] Implement process/thread control using Termux-available OS interfaces.
- [ ] Generate register descriptions and breakpoint/watchpoint capabilities from specs.
- [ ] Implement register/memory access, breakpoints, stepping and backtraces.
- [ ] Test ptrace behavior on real Termux devices and document SELinux/kernel restrictions.

## Non-goals

- Optimizing compiler passes.
- Implementing or bundling libc, a dynamic loader, or replacement system libraries.
- NDK cross compilation as the primary target.
- Full ISO C conformance in the first release.
- C++ or additional architectures before the native AArch64 target is useful.
