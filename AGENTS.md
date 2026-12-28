# Agent instructions for compgen

This file applies to coding agents working anywhere in this repository. Kilo CLI-specific persistent rules are in `.kilocode/rules/`.

## Mandatory branch
Develop on `spec-driven-toolchain`. Do not use `main` as the development branch. Check branch and working-tree state before making changes. Never discard user changes or force-push.

## Purpose
Build a complete native AArch64 compiler toolchain for Android Termux. Generated programs use the installed Termux/Bionic libc, startup objects, dynamic loader, and system libraries. This is not a cross compiler and must not depend on the Android NDK or ship replacements for system runtime components.

## Design
- JSON is the canonical CDIR serialization/interchange format.
- Human-authored specifications use TOML, EBNF, and CGDL.
- Keep implementation driven by the specifications.
- MiniC is the initial language subset.
- Avoid optimizations; transformations are for correctness and ABI/code-generation requirements only.

## Workflow
1. Inspect the current implementation and roadmap before editing.
2. Implement the requested behavior in the repository.
3. Add regression tests and update relevant specifications/documentation.
4. Run `git diff --check`, builds, and relevant tests.
5. Report only tests actually run and their real outcomes.
6. Keep changes scoped and reviewable.
7. Commit to `spec-driven-toolchain`; never force-push.
8. Preserve GitHub Actions concurrency cancellation (`cancel-in-progress: true`).

Do not claim prototype components are complete general-purpose compiler, assembler, linker, archive, or debugger implementations. State limitations explicitly.

## Termux build
Typical native Termux setup:
```sh
pkg install git clang make python binutils
make clean
make CC=clang
make test-termux CC=clang
```

Native device tests must be distinguished from Linux CI tests.