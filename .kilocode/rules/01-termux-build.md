# Termux build and test guidance

The intended native environment is Android Termux on AArch64.

## Dependencies
Use Termux packages where available:
```sh
pkg update
pkg install git clang make python binutils
```

Confirm the target before native-only tests:
```sh
uname -m
clang --version
```

## Build
From the repository root:
```sh
make clean
make CC=clang
```

Run the project tests:
```sh
make test-termux CC=clang
```

Inspect available outputs:
```sh
find build -maxdepth 1 -type f -print
```

Use GCC as an additional compiler where installed and supported:
```sh
make clean
make CC=gcc
make test-termux CC=gcc
```

Do not assume a host Linux test proves native Termux linking works. Native linking/execution checks must be run on an actual compatible Termux AArch64 device and their environment prerequisites must be stated.

## Native linking constraints
- Use the Termux compiler driver and installed system toolchain/runtime where appropriate.
- Do not download or require the Android NDK.
- Do not create a private libc, CRT, or dynamic loader.
- Do not hardcode library paths that are not discovered from the active Termux installation.
- Preserve PIE/PIC and ABI requirements established by the target specifications.

## Test discipline
- Add tests to the existing test harness rather than relying only on manual demonstrations.
- Test malformed ELF inputs and unsupported relocations as well as successful cases.
- Keep tests deterministic and safe to run on ordinary Linux CI.
- Gate device-only tests explicitly and skip them with a clear reason when not running in Termux AArch64.
- Treat compiler warnings as defects; follow the Makefile's strict warning policy.
