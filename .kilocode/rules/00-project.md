# Compgen project rules

## Project identity
This repository is `mgood7124/compgen`, the Compiler generator project.

## Git safety and branch policy
- The active development branch is `spec-driven-toolchain`.
- Before editing, run `git status --short --branch` and `git branch --show-current`.
- Fetch with `git fetch --all --prune`.
- Update the development branch with `git pull --ff-only origin spec-driven-toolchain` when safe.
- Do not develop on `main`; do not create a replacement branch unless explicitly requested.
- Never discard, reset, overwrite, or clean uncommitted user work.
- Do not force-push. Push changes to `origin spec-driven-toolchain`.
- If the current branch is not `spec-driven-toolchain`, stop and explain before switching if there are uncommitted changes.

## Project objective
Build a complete native AArch64 compiler toolchain that runs inside Android Termux. It is a native compiler/toolchain, not a cross compiler.

Generated programs must use the installed Termux/Bionic system environment:
- Link against system Bionic libc and installed system libraries.
- Use existing system startup/runtime objects and dynamic loader.
- Do not bundle or reimplement libc, CRT, or the dynamic loader.
- Do not introduce an Android NDK dependency.

## Architecture
- JSON is the canonical serialized/interchange representation (CDIR), not the human authoring language.
- Human-authored specifications use TOML, EBNF, and CGDL.
- Keep implementation specification-driven and update specifications alongside implementation.
- MiniC is the initial source-language subset.
- Do not add optimizations; only perform transformations required for correctness, ABI conformance, and code generation.

## Engineering requirements
- Inspect relevant source, specifications, tests, Makefile, README, and CI before changing architecture.
- Implement working repository changes; do not stop at a design proposal when implementation is requested.
- Prefer small, coherent, reviewable changes.
- Add regression tests for every new behavior and failure mode.
- Build with Clang and GCC where supported.
- Run relevant tests locally. Do not claim tests passed unless they were actually run.
- Keep GitHub Actions enabled and preserve workflow concurrency with `cancel-in-progress: true`.
- Document current limitations accurately. Do not describe a limited prototype as a complete compiler, assembler, or linker.
- Avoid unrelated rewrites and unnecessary dependencies.

## Current implementation context
Inspect the repository for the authoritative current state. Existing components include:
- `src/termux.c`: initial MiniC compiler, AArch64 relocatable-object emitter, limited assembler, and native system-linker interface.
- `src/reloc-link.c`: limited AArch64 ELF relocation processing.
- `src/reloc-merge.c`: limited multi-object `.text` merging and CALL26 resolution.
- `specs/termux-aarch64/`: target, ABI, ISA, debugger, and language specifications.
- `tests/`: smoke and specification tests.
- `.github/workflows/termux-aarch64.yml`: CI builds/tests.

These components are incremental. Verify the current tree rather than assuming this list is exhaustive or unchanged.

## Development priorities
Work from the existing roadmap and repository state. Important next milestones include:
1. ELF `.data` and `.bss` sections, alignment, and correct symbol/section handling.
2. Robust symbol resolution across multiple object files.
3. Archive support and a native `cg-ar`.
4. Object inspection tools such as `cg-nm` and `cg-objdump`.
5. A broader, specification-driven AArch64 assembler.
6. MiniC expressions, types, functions, control flow, and code generation.
7. Native linking that continues to use Termux system runtime components and libraries.
8. End-to-end tests that compile, link, and execute programs on native Termux AArch64.

## Completion checklist
Before finishing a task:
1. Review `git diff --check` and `git diff`.
2. Build and run relevant tests.
3. Update docs/specifications/tests as appropriate.
4. Report exact commands and actual outcomes.
5. Commit coherent changes on `spec-driven-toolchain` with a descriptive message.
6. Push only to `origin spec-driven-toolchain` when authorized by the task/context.
7. If CI is triggered, inspect the actual workflow run and report its URL and conclusion.