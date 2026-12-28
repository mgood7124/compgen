# Kilo CLI development

## Environment layout

Kilo CLI (including the full TUI) runs inside an Ubuntu proot. The project target is the separate native Android Termux environment. From inside Ubuntu, `tsh` is the bridge that executes commands in Termux as the Termux user.

| Invocation from Ubuntu proot | Environment |
|---|---|
| `apt ...` | Ubuntu |
| `clang ...` | Ubuntu |
| `tsh 'apt ...'` | Termux |
| `tsh 'clang ...'` | Termux |
| `tsh 'make ...'` | Termux |

Use Ubuntu for Kilo, repository editing, Git, host builds, and static analysis. Use Termux via `tsh` for Termux package installation, native compiler discovery, native builds, Bionic linking, and device execution tests. Do not infer Termux behavior from Ubuntu tools or paths.

## Open the project

Launch Kilo inside Ubuntu proot, not through `tsh`:
```sh
cd ~/compgen
kilo .
```

The repository may be in a shared path or a different path from Termux's perspective. Before running native build commands, verify that the same checkout is accessible from Termux. Do not assume that Ubuntu's `$HOME` and Termux's `$HOME` are identical.

## Clone and select the development branch

For a fresh checkout:
```sh
git clone https://github.com/mgood7124/compgen.git
cd compgen
git fetch --all --prune
git switch --track origin/spec-driven-toolchain
```

For an existing checkout:
```sh
git status --short --branch
git fetch --all --prune
git switch spec-driven-toolchain
git pull --ff-only origin spec-driven-toolchain
```

List fetched remote branches:
```sh
git branch -a
```

Do not switch branches with uncommitted work unless it is safely committed or stashed. Never discard local changes to resolve conflicts. Development continues on `spec-driven-toolchain`, not `main`.

## Termux package management from Ubuntu

Use `tsh` so package operations target Termux rather than Ubuntu:
```sh
tsh 'apt update'
tsh 'apt upgrade'
tsh 'apt install git clang make python binutils'
```

For example, these query the actual Termux environment:
```sh
tsh 'uname -m'
tsh 'printf "%s\\n" "$PREFIX"'
tsh 'clang --version'
```

## Build and test

Ubuntu host build:
```sh
make clean
make CC=clang
make test-termux CC=clang
```

Native Termux build (only after confirming the checkout path is visible to Termux):
```sh
tsh 'uname -m'
tsh 'clang --version'
tsh 'make clean'
tsh 'make CC=clang'
tsh 'make test-termux CC=clang'
```

If `tsh` does not preserve the current working directory, use a verified Termux-visible path:
```sh
tsh sh -lc 'cd /verified/termux/path && make clean && make CC=clang && make test-termux CC=clang'
```

Do not copy or create a second checkout merely to make a command work without first checking the shared filesystem arrangement. Native tests must use the Termux toolchain and Bionic runtime, not Ubuntu's.

## Test reporting

Clearly label results as:
- Ubuntu proot host build/test.
- GitHub Actions build/test.
- Native Termux AArch64 build/link/run.

A host build or GitHub Actions pass does not prove native Android linking or execution. Report the exact commands and environment for tests actually performed.

## Commit and push

After reviewing and testing:
```sh
git status --short --branch
git diff --check
git diff
git add <intended-files>
git commit -m "Describe the implemented change"
git push origin spec-driven-toolchain
```

Stage only intended files. Do not use `git add .` blindly if generated artifacts or unrelated user files are present. Never force-push.

## Recommended first prompt

Ask Kilo to inspect the current branch, working tree, roadmap, specifications, source, tests, Makefile, and CI. Have it reconcile roadmap checkboxes against existing implementation and test evidence, then implement the next small unfinished milestone. The current concrete priority is ELF `.data`/`.bss` sections, alignment, and correct symbol/section handling. Require tests in Ubuntu where useful and native Termux tests through `tsh` where possible, with the results reported separately. Preserve the native Termux/Bionic design.

## Mandatory command-routing checklist
Kilo's shell runs in Ubuntu proot. The repository can be visible at a Termux-looking path while commands still execute in Ubuntu. **The working-directory path does not select the execution environment.**

For any operation meant to use Termux's package manager, compiler, headers, libraries, pkg-config, linker, or runtime, invoke it through tsh. Never run the command bare and assume it reached Termux.

| Task | Correct command from Kilo's Ubuntu shell |
|---|---|
| Check Termux architecture | tsh 'uname -m' |
| Check Termux compiler | tsh 'clang --version' |
| Install Termux dependency | tsh 'apt install <package>' |
| Query Termux dependency flags | tsh 'pkg-config --cflags --libs <package>' |
| Build for native Termux | tsh 'make CC=clang' |
| Run native Termux test | tsh 'make test-termux CC=clang' |
| Execute native binary | tsh ./build/program |

Ubuntu commands (no tsh) are appropriate for Git, source editing, Kilo, host-only builds, Python generators, and static analysis. Termux operations (with tsh) are mandatory for native target validation.

At the start of a native build session, compare environments:
```sh
printf 'Ubuntu: '; uname -a
printf 'Termux: '; tsh 'uname -a'
tsh sh -lc 'printf "PREFIX=%s\\n" "$PREFIX"; command -v clang; clang --version; command -v pkg-config'
```
Do not treat /data/data/com.termux/... in a path, compiler diagnostic, or package output as proof that a command ran in Termux. The command must have been invoked through tsh.

If the bridge cannot see the current working directory, find the checkout path from Termux and verify it before use. Then run tsh sh -lc 'cd /verified/termux/path && make ...'. Never guess the path or silently replace a native build with a host build. Report Ubuntu host tests, CI tests, and on-device Termux tests separately.
