# Agent instructions for compgen

These instructions apply to coding agents throughout this repository. Kilo-specific persistent rules are in `.kilocode/rules/`.

## Environment topology

Kilo CLI and its full TUI run inside an Ubuntu proot. The actual target environment is the separate Android Termux installation. The `tsh` command bridges from Ubuntu proot into Termux and executes its arguments as the Termux user.

Examples:
```sh
tsh 'apt update'
tsh 'apt install clang make binutils'
tsh 'uname -m'
tsh 'clang --version'
```

Use normal commands for Ubuntu-side repository editing, Git operations, host builds, and static analysis. Use `tsh` for Termux package management, native compiler/toolchain discovery, native builds, native linking, and execution tests.

Do not confuse the environments:
- Plain `apt` is Ubuntu's package manager; `tsh 'apt ...'` is Termux's.
- Plain `clang` is the Ubuntu compiler; `tsh 'clang ...'` is the Termux compiler.
- Ubuntu's libc, linker, headers, sysroot, architecture report, and paths do not establish Termux/Bionic behavior.
- Kilo itself runs in Ubuntu; do not invoke Kilo through `tsh`.
- Confirm the Termux-visible repository path before running commands that need the checkout. The two environments may have different home directories or path views.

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

## Current development priorities
Inspect `ROADMAP.md` and the actual source/tests before choosing work. Repository inspection identified the next concrete implementation milestone as ELF `.data` and `.bss` sections, alignment, and correct symbol/section handling. Also reconcile roadmap checkboxes with existing target/ABI specifications; do not repeat completed work or mark a milestone complete without implementation and test evidence.

Subsequent priorities include robust multi-object symbol resolution, archive support, object inspection utilities, a broader specification-driven AArch64 assembler, expanded MiniC semantics, and native Termux linking/execution tests.

## Workflow
1. Check `git status --short --branch` and `git branch --show-current`.
2. Fetch updates and fast-forward only when safe.
3. Inspect the roadmap, specifications, source, tests, Makefile, README, and CI before editing.
4. Implement the requested behavior in the repository.
5. Add regression tests and update relevant specifications/documentation.
6. Run `git diff --check`, builds, and relevant tests.
7. Report Ubuntu host, GitHub Actions, and Termux-native results separately.
8. Keep changes scoped and reviewable.
9. Commit to `spec-driven-toolchain`; never force-push.
10. Preserve GitHub Actions concurrency cancellation (`cancel-in-progress: true`).

Do not claim prototype components are complete general-purpose compiler, assembler, linker, archive, or debugger implementations. State limitations explicitly.

## Build examples

Ubuntu host build:
```sh
make clean
make CC=clang
make test-termux CC=clang
```

Native Termux build from Ubuntu proot, assuming the checkout is visible at the verified path:
```sh
tsh 'uname -m'
tsh 'clang --version'
tsh 'make clean'
tsh 'make CC=clang'
tsh 'make test-termux CC=clang'
```

If `tsh` does not preserve the working directory, use `tsh sh -lc 'cd /verified/termux/path && ...'`. Never invent that path.

## Mandatory shell command routing
This rule is mandatory for every agent and overrides assumptions based on the working-directory path or tool output. Kilo runs in Ubuntu proot. Native Termux commands must be executed through the tsh bridge. A shared checkout path such as /data/data/com.termux/files/home/compgen does not establish that the current shell is Termux.

Before each shell command, decide which environment the operation requires:
- Ubuntu: Git, editing, Kilo, host-only builds/tests, Python generators, static analysis.
- Termux: package installation, Termux compiler and tool discovery, Termux pkg-config, native compilation, linking, and execution. Prefix these commands with tsh.

Correct native commands:
```sh
tsh 'apt update'
tsh 'apt install clang make python binutils'
tsh 'clang --version'
tsh 'pkg-config --cflags --libs json-c'
tsh 'make clean'
tsh 'make CC=clang'
tsh 'make test-termux CC=clang'
tsh ./build/cg-termux
```

Incorrect for a native Termux task (these execute in Ubuntu):
```sh
apt install json-c
clang --version
pkg-config --cflags --libs json-c
make CC=clang
./build/cg-termux
```

Do not run a native operation bare and then rationalize it as Termux because its output contains Termux paths or package names. Verify the bridge explicitly:
```sh
printf 'Ubuntu: '; uname -a
printf 'Termux: '; tsh 'uname -a'
tsh sh -lc 'printf "PREFIX=%s\\n" "$PREFIX"; command -v clang; clang --version'
```

If tsh cannot access the current checkout directory, determine the real Termux-visible path first and use tsh sh -lc 'cd /verified/path && ...'. Do not guess, silently fall back to Ubuntu, or create another checkout without checking the filesystem arrangement. In task reports, label every result as Ubuntu host, GitHub Actions, or native Termux; a bare make is never evidence of a Termux build.
