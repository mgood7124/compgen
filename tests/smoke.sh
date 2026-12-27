#!/bin/sh
set -eu
./build/compgen --spec-dir specs --check
./build/compgen --spec-dir specs --source examples/hello.mc --output build/hello.s
cc -no-pie build/hello.s -o build/hello
set +e
./build/hello
status=$?
set -e
[ "$status" -eq 42 ] || { echo "expected exit 42, got $status" >&2; exit 1; }
echo "smoke test passed"
