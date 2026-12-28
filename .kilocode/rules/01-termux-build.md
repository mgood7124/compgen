# Build and test across Ubuntu proot and Termux

Kilo runs inside Ubuntu proot. The compiler's intended native runtime and target are Android Termux on AArch64. Use the `tsh` bridge to execute commands in the real Termux environment.

## Identify the two environments

Ubuntu-side commands run normally:
```sh
uname -a
clang --version
```

Termux-side commands run through `tsh`:
```sh
tsh 'uname -a'
tsh 'uname -m'
tsh 'printf "%s\\n" "$PREFIX"'
tsh 'clang --version'
```

Never use Ubuntu's `uname`, compiler, libc, linker, or filesystem paths as evidence of the Termux environment.

## Install Termux dependencies

Use Termux's package manager through the bridge:
```sh
tsh 'apt update'
tsh 'apt upgrade'
tsh 'apt install git clang make python binutils'
```

Do not run plain Ubuntu `apt` when the intention is to install Termux packages. Plain `apt` inside proot manages Ubuntu packages.

## Build and test in Ubuntu

Ubuntu builds are useful for host-side portability, static analysis, and CI-like checks. They do not prove native Termux ABI compatibility.
```sh
make clean
make CC=clang
make test-termux CC=clang
```

Use Ubuntu GCC as an additional host compiler where installed:
```sh
make clean
make CC=gcc
make test-termux CC=gcc
```

## Build and test in native Termux

Run the actual native commands through `tsh`. First ensure the repository is accessible from Termux. If the shared path differs, determine the real Termux-visible path; do not guess or silently copy the repository to a different checkout.
```sh
tsh 'uname -m'
tsh 'clang --version'
tsh 'make clean'
tsh 'make CC=clang'
tsh 'make test-termux CC=clang'
```

If the bridge cannot preserve the current working directory, pass the verified repository path explicitly, for example:
```sh
tsh sh -lc 'cd "$HOME/compgen" && make clean && make CC=clang && make test-termux CC=clang'
```
Replace `$HOME/compgen` only with a path confirmed to exist in Termux. Do not assume Ubuntu and Termux home directories are the same.

For a native execution test, verify that the produced executable is an AArch64 Android/Termux binary and actually run it through the Termux environment. Record whether it was executed on-device.

## Native linking constraints
- Use the Termux compiler driver and installed system toolchain/runtime.
- Link against the installed Bionic libc and Termux system libraries.
- Use the existing system startup objects and dynamic loader.
- Do not download or require the Android NDK.
- Do not bundle or create a private libc, CRT, or dynamic loader.
- Do not hardcode library paths that are not discovered from the active Termux installation.
- Preserve PIE/PIC and ABI requirements established by the target specifications.

## Test discipline
- Distinguish Ubuntu host tests, GitHub Actions tests, and native Termux device tests in every report.
- A successful Ubuntu build does not prove native Termux linking or execution.
- Add tests to the existing harness rather than relying only on manual demonstrations.
- Test malformed ELF inputs and unsupported relocations as well as successful cases.
- Keep CI tests deterministic and safe to run on ordinary Linux.
- Gate device-only tests explicitly and skip them with a clear reason when not running on Termux AArch64.
- Treat compiler warnings as defects; follow the Makefile's strict warning policy.


## Non-negotiable execution rule
Kilo's interactive shell is Ubuntu proot. A Termux-looking working-directory path does not make commands execute in Termux. For every operation intended to use Termux packages, compilers, headers, libraries, linker, or runtime, prefix the command with tsh. Do not run the native operation bare and then infer the environment from its output.

| Intent | Required invocation |
|---|---|
| Termux compiler identity | tsh 'clang --version' |
| Termux package install | tsh 'apt install <package>' |
| Termux pkg-config | tsh 'pkg-config --cflags --libs <package>' |
| Native Termux build | tsh 'make CC=clang' |
| Native Termux test | tsh 'make test-termux CC=clang' |
| Run Termux binary | tsh ./path/to/program |

Before building, compare both environments using commands that actually execute in each shell:
```sh
uname -a
tsh 'uname -a'
tsh sh -lc 'printf "PREFIX=%s\\n" "$PREFIX"; command -v clang; clang --version; command -v pkg-config'
```
A printed /data/data/com.termux/... path, pkg-config output, or repository location is not proof by itself. The decisive fact is whether the command was invoked through tsh.

If the current directory is not available through the bridge, find and verify the checkout path from Termux before continuing. Use tsh sh -lc 'cd /verified/termux/path && make ...'; never guess the path and never silently substitute an Ubuntu build for a requested native build. Keep Ubuntu host builds separate and label them as such.

## Note on `/reload` and these rule files
`/reload` does NOT reload `.kilocode/rules/*.md` (or AGENTS.md). Verified against Kilo 7.11.3 source: the config loader only scans `command`/`commands`, `agent`/`agents`, `mode`/`modes`, and JSON config files under `.kilo`/`.kilocode`; it never scans a `rules/` subdirectory, and AGENTS.md/CLAUDE.md/CONTEXT.md are read per-session via `Instruction.systemSources()` rather than on reload. Therefore editing THIS file or AGENTS.md requires a Kilo restart (full session exit) to take effect. `/reload` only re-reads Kilo config JSON, commands, agents, modes, skills, plugins, MCP, and providers. Do not assume `/reload` picked up changes to this file.

## Note on `tsh` command invocation
` tsh` itself accepts a single argument string. Multi-word commands and pipelines must be quoted as one string, e.g. `tsh 'wgetpaste -q -l text file'`. Complex commands with pipes or redirections should use `tsh sh -lc '...'`. The working directory is NOT preserved through the bridge in all cases; use full verified Termux paths (e.g. `/data/data/com.termux/files/home/compgen`) rather than relative paths. Verify the file is visible from Termux before invoking commands on it.
