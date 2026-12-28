# Compgen project rules

## Project identity
This repository is `mgood7124/compgen`, the Compiler generator project.

## Development environment: Ubuntu proot plus Termux
Kilo CLI is launched and runs inside an Ubuntu proot. The native target environment is the separate Android Termux installation. The `tsh` command is a bridge that executes its arguments in the real Termux environment as the Termux user.

Examples, when `tsh` is available:
```sh
tsh 'apt update'
tsh 'apt install clang make binutils'
tsh 'uname -m'
tsh 'clang --version'
```

Important distinctions:
- Running `apt`, `clang`, `make`, or other commands normally inside Ubuntu uses Ubuntu's environment.
- Prefixing a command with `tsh` runs that command in Termux, not Ubuntu.
- Use Ubuntu tools for agent-side editing, Git operations, static analysis, and host-side tests where appropriate.
- Use `tsh` for Termux package management, Termux compiler/toolchain discovery, native builds, native linking, and execution tests.
- Do not assume Ubuntu's libc, headers, linker, sysroot, or paths represent Termux/Bionic.
- Do not install or invoke the Android NDK. This is a native Termux toolchain project.
- Kilo and its TUI remain in Ubuntu proot; do not try to launch Kilo through `tsh`.

Before native tests, establish the actual Termux environment:
```sh
tsh 'uname -m'
tsh 'printf "%s\\n" "$PREFIX"'
tsh 'clang --version'
```
If a command is unavailable through `tsh`, inspect the bridge's documented invocation rather than silently running the Ubuntu equivalent.

## Git safety and branch policy
- The active development branch is `spec-driven-toolchain`.
- Before editing, run `git status --short --branch` and `git branch --show-current` in the repository's Git environment.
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
Work from the existing roadmap and repository state. The next concrete implementation priority identified during repository inspection is:
1. ELF `.data` and `.bss` sections, alignment, and correct symbol/section handling.
2. Reconcile existing Termux-native ELF/ABI/dynamic-loader/system-library specifications with roadmap checkboxes; mark work complete only when supported by implementation and tests.
3. Robust symbol resolution across multiple object files.
4. Archive support and a native `cg-ar`.
5. Object inspection tools such as `cg-nm` and `cg-objdump`.
6. A broader, specification-driven AArch64 assembler.
7. MiniC expressions, types, functions, control flow, and code generation.
8. Native linking that continues to use Termux system runtime components and libraries.
9. End-to-end tests that compile, link, and execute programs on native Termux AArch64.

## Completion checklist
Before finishing a task:
1. Review `git diff --check` and `git diff`.
2. Build and run relevant Ubuntu-host and/or Termux-native tests, clearly distinguishing them.
3. Update docs/specifications/tests as appropriate.
4. Report exact commands and actual outcomes.
5. Commit coherent changes on `spec-driven-toolchain` with a descriptive message.
6. Push only to `origin spec-driven-toolchain` when authorized by the task/context.
7. If CI is triggered, inspect the actual workflow run and report its URL and conclusion.

## Mandatory command-routing protocol (highest priority)
Before running any shell command, classify it as Ubuntu-side or Termux-side. Kilo's current shell is Ubuntu proot. The fact that the checkout is under a /data/data/com.termux/... path, or that output mentions Termux paths, does not change the shell's execution environment.

**Default rule: native-target operations MUST be explicitly invoked through tsh. Never run them bare.** This includes clang/cc/gcc when intended as the Termux compiler, make for a native Termux build, pkg-config for Termux dependencies, apt/pkg for Termux packages, native linkers/binutils, and execution of Android/Termux test binaries.

Correct commands from the Ubuntu Kilo shell:
```sh
tsh 'uname -m'
tsh 'clang --version'
tsh 'pkg-config --cflags --libs json-c'
tsh 'make clean'
tsh 'make CC=clang'
tsh ./build/cg-termux
```

Ubuntu-side operations may run directly: Kilo, Git, source editing, host-only compiler/build tests, Python source generators, static analysis, and CI orchestration. If a build is intended to validate native Termux output, it is not an Ubuntu-side build even if the repository path is shared.

Before the first native build in a session, explicitly verify both environments:
```sh
printf 'Ubuntu shell: '; uname -a
printf 'Termux shell: '; tsh 'uname -a'
tsh sh -lc 'printf "PREFIX=%s\\n" "$PREFIX"; command -v clang; clang --version; command -v make'
```
Do not use Ubuntu's compiler, package database, headers, libraries, or pkg-config results to satisfy Termux dependencies. Do not infer environment identity from path strings or package installation messages; verify command execution through tsh.

If tsh make cannot see the checkout or does not preserve the working directory, determine the actual Termux-visible checkout path. Then execute a single Termux shell command using that verified path, for example: tsh sh -lc 'cd /verified/path/to/compgen && make CC=clang'. Never guess the path, silently fall back to bare Ubuntu commands, or create a second checkout without checking the shared filesystem.

When reporting a build, state explicitly whether it ran in Ubuntu proot or native Termux. A successful bare make is an Ubuntu host build and MUST NOT be reported as a Termux build.

## Note on `/reload` and these rule files
`/reload` does NOT reload `.kilocode/rules/*.md` (or AGENTS.md). Verified against Kilo 7.11.3 source: the config loader only scans `command`/`commands`, `agent`/`agents`, `mode`/`modes`, and JSON config files under `.kilo`/`.kilocode`; it never scans a `rules/` subdirectory, and AGENTS.md/CLAUDE.md/CONTEXT.md are read per-session via `Instruction.systemSources()` rather than on reload. Therefore editing THIS file or AGENTS.md requires a Kilo restart (full session exit) to take effect. `/reload` only re-reads Kilo config JSON, commands, agents, modes, skills, plugins, MCP, and providers. Do not assume `/reload` picked up changes to these rule files.

## Note on `tsh` command invocation
`tsh` itself accepts a single argument string. Multi-word commands and pipelines must be quoted as one string, e.g. `tsh 'wgetpaste -q -l text file'`. Complex commands with pipes or redirections should use `tsh sh -lc '...'`. The working directory is NOT preserved through the bridge in all cases; use full verified Termux paths (e.g. `/data/data/com.termux/files/home/compgen`) rather than relative paths. Verify the file is visible from Termux before invoking commands on it.
