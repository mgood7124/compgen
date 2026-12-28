#!/bin/sh
set -eux
mkdir -p build
grep -q 'CG_A64_MOVZ_W' build/a64-encodings.h
grep -q 'CG_A64_MOVK_W' build/a64-encodings.h
grep -q 'CG_A64_RET' build/a64-encodings.h
build/cg-termux --source examples/android-aarch64/hello.c --assembly build/termux-smoke.S --object build/termux-smoke.o --cdir build/termux-smoke.json
grep -q 'movz w0' build/termux-smoke.S
readelf -h build/termux-smoke.o | grep -q 'REL (Relocatable file)'
readelf -h build/termux-smoke.o | grep -q 'AArch64'
readelf -s build/termux-smoke.o | grep -q ' main'
readelf -S build/termux-smoke.o | grep -q '.text'

# Exercise the standalone native assembler and verify exact little-endian A64 words.
cat > build/termux-assembler.S <<'EOF'
.text
.global main
.type main, %function
main:
    movz w0, #22136
    movk w0, #4660, lsl #16
    ret
.size main, .-main
EOF
build/cg-termux --assemble build/termux-assembler.S --object build/termux-assembler.o
readelf -h build/termux-assembler.o | grep -q 'AArch64'
readelf -x .text build/termux-assembler.o | grep -q '00cf8a52'
readelf -x .text build/termux-assembler.o | grep -q '8046a272'
readelf -x .text build/termux-assembler.o | grep -q 'c0035fd6'
# External BL references are represented by ELF64 RELA records.
cat > build/termux-reloc.S <<'EOF'
.text
.global main
.type main, %function
main:
    bl external_function
    ret
.size main, .-main
EOF
build/cg-termux --assemble build/termux-reloc.S --object build/termux-reloc.o
readelf -r build/termux-reloc.o | grep -q 'R_AARCH64_CALL26'
readelf -s build/termux-reloc.o | grep -q 'external_function'
build/cg-ld-reloc build/termux-reloc.o build/termux-reloc-linked.o
readelf -r build/termux-reloc-linked.o | grep -q 'R_AARCH64_CALL26'
# Forward local labels are resolved directly; the resulting object has no CALL26 relocation.
cat > build/termux-local-branch.S <<'EOF'
.text
.global main
.type main, %function
main:
    bl helper
    ret
helper:
    ret
EOF
build/cg-termux --assemble build/termux-local-branch.S --object build/termux-local-branch.o
if readelf -r build/termux-local-branch.o | grep -q 'R_AARCH64_CALL26'; then
  echo 'local branch unexpectedly retained a relocation' >&2
  exit 1
fi
readelf -x .text build/termux-local-branch.o | grep -q '02000094'
# Internal labels must remain local; only explicitly exported symbols are global.
readelf -s build/termux-local-branch.o | grep -Eq 'LOCAL[[:space:]]+DEFAULT[[:space:]]+[0-9]+[[:space:]]+helper'
readelf -s build/termux-local-branch.o | grep -Eq 'GLOBAL[[:space:]]+DEFAULT[[:space:]]+[0-9]+[[:space:]]+main'
# Exercise initialized data and zero-filled BSS sections and their symbols.
cat > build/termux-data-bss.S <<'EOF'
.text
.global main
main:
    ret
.data
.balign 8
message:
    .byte 65, 66, 67, -1
value:
    .word 305419896, -1
.bss
.balign 16
scratch:
    .zero 32
EOF
build/cg-termux --assemble build/termux-data-bss.S --object build/termux-data-bss.o
readelf -S build/termux-data-bss.o | grep -q '.data'
readelf -S build/termux-data-bss.o | grep -q '.bss'
readelf -s build/termux-data-bss.o | grep -q 'message'
readelf -s build/termux-data-bss.o | grep -q 'value'
readelf -s build/termux-data-bss.o | grep -q 'scratch'
# Data/BSS labels are local unless explicitly exported; sizes cover bytes up to the next label.\nreadelf -s build/termux-data-bss.o | grep -Eq 'LOCAL[[:space:]]+DEFAULT[[:space:]]+[0-9]+[[:space:]]+message'\nreadelf -s build/termux-data-bss.o | grep -Eq 'LOCAL[[:space:]]+DEFAULT[[:space:]]+[0-9]+[[:space:]]+scratch'\nreadelf -s build/termux-data-bss.o | grep -Eq 'messagereadelf -x .data build/termux-data-bss.o | grep -q '414243ff'
readelf -x .data build/termux-data-bss.o | grep -q 'ffffffff'
readelf -S build/termux-data-bss.o | grep -Eq '\\.bss.*NOBITS'
# Export declarations apply even when they follow the corresponding label.
cat > build/termux-late-global.S <<'EOF'
.text
main:
    ret
.global main
helper:
    ret
EOF
build/cg-termux --assemble build/termux-late-global.S --object build/termux-late-global.o
readelf -s build/termux-late-global.o | grep -Eq 'GLOBAL[[:space:]]+DEFAULT[[:space:]]+[0-9]+[[:space:]]+main'
readelf -s build/termux-late-global.o | grep -Eq 'LOCAL[[:space:]]+DEFAULT[[:space:]]+[0-9]+[[:space:]]+helper'
cat > build/termux-undefined-global.S <<'EOF'
.text
.global missing_symbol
main:
    ret
EOF
if build/cg-termux --assemble build/termux-undefined-global.S --object build/termux-undefined-global.o; then
  echo 'assembler accepted an exported symbol without a label' >&2
  exit 1
fi
cat > build/termux-duplicate-global.S <<'EOF'
.text
.global main
.global main
main:
    ret
EOF
if build/cg-termux --assemble build/termux-duplicate-global.S --object build/termux-duplicate-global.o; then
  echo 'assembler accepted a duplicate export declaration' >&2
  exit 1
fi
# Merge two objects and resolve an external call against a definition in the second.
cat > build/termux-caller.S <<'EOF'
.text
.global main
.type main, %function
main:
    bl helper
    ret
EOF
cat > build/termux-callee.S <<'EOF'
.text
.global helper
.type helper, %function
helper:
    ret
EOF
build/cg-termux --assemble build/termux-caller.S --object build/termux-caller.o
build/cg-termux --assemble build/termux-callee.S --object build/termux-callee.o
build/cg-ld-merge --merge build/termux-merged.o build/termux-caller.o build/termux-callee.o
if readelf -r build/termux-merged.o | grep -q 'R_AARCH64_CALL26'; then
  echo 'cross-object call unexpectedly retained a relocation' >&2
  exit 1
fi
readelf -s build/termux-merged.o | grep -q ' helper'
readelf -x .text build/termux-merged.o | grep -q '02000094'
printf '.text\\nmain:\\n    unsupported w0\\n' > build/termux-invalid.S
if build/cg-termux --assemble build/termux-invalid.S --object build/termux-invalid.o; then
  echo 'assembler accepted an unsupported instruction' >&2
  exit 1
fi
printf 'int main(void) { return 305419896; }\n' > build/termux-wide.c
build/cg-termux --source build/termux-wide.c --assembly build/termux-wide.S --object build/termux-wide.o
grep -q 'movk w0' build/termux-wide.S
readelf -s build/termux-wide.o | grep -q ' main'
grep -Eq '"architecture"[[:space:]]*:[[:space:]]*"aarch64"' build/termux-smoke.json
if [ "${TERMUX_NATIVE_LINK_TEST:-0}" = 1 ] && [ "$(uname -m)" = aarch64 ] && [ -n "${PREFIX:-}" ] && command -v clang >/dev/null 2>&1; then
  build/cg-termux --source examples/android-aarch64/hello.c --assembly build/termux-link.S --link --output build/termux-smoke
  test -x build/termux-smoke
  readelf -h build/termux-smoke >/dev/null 2>&1
  build/cg-termux --link-objects --input-object build/termux-smoke.o --output build/termux-object-link
  test -x build/termux-object-link
  readelf -h build/termux-object-link >/dev/null 2>&1
fi
echo "Termux driver smoke tests passed"
\ncat > build/termux-exported-data.S <<'EOF'\n.text\nmain:\n    ret\n.data\nexported_value:\n    .word 42\n.global exported_value\nEOF\nbuild/cg-termux --assemble build/termux-exported-data.S --object build/termux-exported-data.o\nreadelf -s build/termux-exported-data.o | grep -Eq 'GLOBAL[[:space:]]+DEFAULT[[:space:]]+[0-9]+[[:space:]]+exported_value'\nreadelf -s build/termux-exported-data.o | grep -Eq 'Size[[:space:]]+Type'\nreadelf -x .data build/termux-data-bss.o | grep -q '414243ff'
readelf -x .data build/termux-data-bss.o | grep -q 'ffffffff'
readelf -S build/termux-data-bss.o | grep -Eq '\\.bss.*NOBITS'
# Export declarations apply even when they follow the corresponding label.
cat > build/termux-late-global.S <<'EOF'
.text
main:
    ret
.global main
helper:
    ret
EOF
build/cg-termux --assemble build/termux-late-global.S --object build/termux-late-global.o
readelf -s build/termux-late-global.o | grep -Eq 'GLOBAL[[:space:]]+DEFAULT[[:space:]]+[0-9]+[[:space:]]+main'
readelf -s build/termux-late-global.o | grep -Eq 'LOCAL[[:space:]]+DEFAULT[[:space:]]+[0-9]+[[:space:]]+helper'
cat > build/termux-undefined-global.S <<'EOF'
.text
.global missing_symbol
main:
    ret
EOF
if build/cg-termux --assemble build/termux-undefined-global.S --object build/termux-undefined-global.o; then
  echo 'assembler accepted an exported symbol without a label' >&2
  exit 1
fi
cat > build/termux-duplicate-global.S <<'EOF'
.text
.global main
.global main
main:
    ret
EOF
if build/cg-termux --assemble build/termux-duplicate-global.S --object build/termux-duplicate-global.o; then
  echo 'assembler accepted a duplicate export declaration' >&2
  exit 1
fi
# Merge two objects and resolve an external call against a definition in the second.
cat > build/termux-caller.S <<'EOF'
.text
.global main
.type main, %function
main:
    bl helper
    ret
EOF
cat > build/termux-callee.S <<'EOF'
.text
.global helper
.type helper, %function
helper:
    ret
EOF
build/cg-termux --assemble build/termux-caller.S --object build/termux-caller.o
build/cg-termux --assemble build/termux-callee.S --object build/termux-callee.o
build/cg-ld-merge --merge build/termux-merged.o build/termux-caller.o build/termux-callee.o
if readelf -r build/termux-merged.o | grep -q 'R_AARCH64_CALL26'; then
  echo 'cross-object call unexpectedly retained a relocation' >&2
  exit 1
fi
readelf -s build/termux-merged.o | grep -q ' helper'
readelf -x .text build/termux-merged.o | grep -q '02000094'
printf '.text\\nmain:\\n    unsupported w0\\n' > build/termux-invalid.S
if build/cg-termux --assemble build/termux-invalid.S --object build/termux-invalid.o; then
  echo 'assembler accepted an unsupported instruction' >&2
  exit 1
fi
printf 'int main(void) { return 305419896; }\n' > build/termux-wide.c
build/cg-termux --source build/termux-wide.c --assembly build/termux-wide.S --object build/termux-wide.o
grep -q 'movk w0' build/termux-wide.S
readelf -s build/termux-wide.o | grep -q ' main'
grep -Eq '"architecture"[[:space:]]*:[[:space:]]*"aarch64"' build/termux-smoke.json
if [ "${TERMUX_NATIVE_LINK_TEST:-0}" = 1 ] && [ "$(uname -m)" = aarch64 ] && [ -n "${PREFIX:-}" ] && command -v clang >/dev/null 2>&1; then
  build/cg-termux --source examples/android-aarch64/hello.c --assembly build/termux-link.S --link --output build/termux-smoke
  test -x build/termux-smoke
  readelf -h build/termux-smoke >/dev/null 2>&1
  build/cg-termux --link-objects --input-object build/termux-smoke.o --output build/termux-object-link
  test -x build/termux-object-link
  readelf -h build/termux-object-link >/dev/null 2>&1
fi
echo "Termux driver smoke tests passed"
