#!/bin/sh
set -eu
mkdir -p build
python3 tools/gen-vm.py specs/vm/stack8.toml build/vm-spec.h
grep -q 'CGVM_CONST_I32 = 1' build/vm-spec.h
${CC:-cc} -std=c11 -Wall -Wextra -Wpedantic -Werror -Ibuild src/vm.c -o build/cg-vm
python3 - <<'PY'
from pathlib import Path
Path("build/vm-add.cgvm").write_bytes(bytes([1,19,0,0,0,1,23,0,0,0,2,0]))
Path("build/vm-local.cgvm").write_bytes(bytes([1,7,0,0,0,9,0,8,0,1,6,0,0,0,4,0]))
Path("build/vm-divzero.cgvm").write_bytes(bytes([1,1,0,0,0,1,0,0,0,0,5,0]))
Path("build/vm-invalid.cgvm").write_bytes(bytes([255]))
Path("build/vm-truncated.cgvm").write_bytes(bytes([1,1,0]))
PY
test "$(build/cg-vm build/vm-add.cgvm)" = 42
test "$(build/cg-vm build/vm-local.cgvm)" = 42
for p in build/vm-divzero.cgvm build/vm-invalid.cgvm build/vm-truncated.cgvm; do
 if build/cg-vm "$p" >/dev/null 2>&1; then echo "unexpected success: $p" >&2; exit 1; fi
done
echo "VM smoke tests passed"
