# Kilo CLI development

This repository includes persistent Kilo Code / Kilo CLI project rules in `.kilocode/rules/` and repository-wide agent guidance in `AGENTS.md`.

## Open the project

From Termux:
```sh
cd ~/compgen
kilo .
```

If Kilo CLI is not installed, install it using the official instructions for the Kilo CLI distribution you use. The project rules do not install or configure the CLI itself.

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
git fetch --all --prune
git switch spec-driven-toolchain
git pull --ff-only origin spec-driven-toolchain
```

List all fetched remote branches:
```sh
git branch -r
```

Do not switch branches with uncommitted work unless it is safely committed or stashed. Do not discard local changes to resolve conflicts.

## Build and test

On native Termux AArch64:
```sh
pkg update
pkg install git clang make python binutils
make clean
make CC=clang
make test-termux CC=clang
```

Check the working tree before and after Kilo changes:
```sh
git status --short --branch
git diff --check
git diff
```

## Commit and push

After reviewing and testing the changes:
```sh
git add <files>
git commit -m "Describe the implemented change"
git push origin spec-driven-toolchain
```

Push only the intended files. Do not use `git add .` blindly if generated artifacts or unrelated user files are present.

## Recommended first prompt

Ask Kilo to inspect the current branch, working tree, roadmap, specifications, source, tests, Makefile, and CI. Then have it identify the next small roadmap milestone, implement it with tests and documentation, run the available builds/tests, and summarize exact changes and test results. Require it to preserve the native Termux/Bionic design and work only on `spec-driven-toolchain`.
