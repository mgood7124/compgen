#!/bin/sh
set -eux
mkdir -p build
grep -q 'CG_A64_MOVZ_W' build/a64-encodings.h
grep -q 'CG_A64_MOVK_W' build/a64-encodings.h
grep -q 'CG_A64_RET' build/a64-encodings.h
grep -q 'cg_elf_relocations' build/elf-spec.h
grep -q 'R_AARCH64_CALL26' build/elf-spec.h
grep -q 'CG_ELF_MACHINE 183' build/elf-spec.h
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
    .byte 65,	66, 67, -1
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
# Data/BSS labels are local unless explicitly exported; sizes extend to next label.
readelf -sW build/termux-data-bss.o | awk '$8 == "message" { found=1; if ($3 != 4) exit 1 } END { if (!found) exit 1 }'
readelf -sW build/termux-data-bss.o | awk '$8 == "value" { found=1; if ($3 != 8) exit 1 } END { if (!found) exit 1 }'
readelf -sW build/termux-data-bss.o | awk '$8 == "scratch" { found=1; if ($3 != 32) exit 1 } END { if (!found) exit 1 }'
readelf -sW build/termux-data-bss.o | grep -Eq 'LOCAL[[:space:]]+DEFAULT[[:space:]]+[0-9]+[[:space:]]+message'
readelf -sW build/termux-data-bss.o | grep -Eq 'LOCAL[[:space:]]+DEFAULT[[:space:]]+[0-9]+[[:space:]]+scratch'
cat > build/termux-exported-data.S <<'EOF'
.text
main:
    ret
.data
exported_value:
    .word 42
.global exported_value
EOF
build/cg-termux --assemble build/termux-exported-data.S --object build/termux-exported-data.o
readelf -sW build/termux-exported-data.o | grep -Eq 'GLOBAL[[:space:]]+DEFAULT[[:space:]]+[0-9]+[[:space:]]+exported_value'
readelf -x .data build/termux-data-bss.o | grep -q '414243ff'
readelf -x .data build/termux-data-bss.o | grep -q 'ffffffff'
readelf -S build/termux-data-bss.o | grep -Eq '\.bss.*NOBITS'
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
# Merge initialized data and BSS from multiple objects, preserving local symbols.
cat > build/termux-data-a.S <<'EOF'
.text
.global entry_a
entry_a:
    ret
.data
.local shared_local
shared_local:
    .word 11
.global exported_a
exported_a:
    .word 22
.bss
.local scratch_local
scratch_local:
    .zero 16
EOF
cat > build/termux-data-b.S <<'EOF'
.text
.global entry_b
entry_b:
    ret
.data
.local shared_local
shared_local:
    .word 33
.bss
.local scratch_local
scratch_local:
    .zero 24
EOF
build/cg-termux --assemble build/termux-data-a.S --object build/termux-data-a.o
build/cg-termux --assemble build/termux-data-b.S --object build/termux-data-b.o
build/cg-ld-merge --merge build/termux-data-merged.o build/termux-data-a.o build/termux-data-b.o
readelf -S build/termux-data-merged.o | grep -q '.data'
readelf -S build/termux-data-merged.o | grep -q '.bss'
readelf -sW build/termux-data-merged.o | awk '$8 == "shared_local" { n++; if ($5 != "LOCAL") exit 1 } END { if (n != 2) exit 1 }'
readelf -sW build/termux-data-merged.o | awk '$8 == "scratch_local" { n++; if ($5 != "LOCAL") exit 1 } END { if (n != 2) exit 1 }'
readelf -sW build/termux-data-merged.o | awk '$8 == "shared_local" { if (n == 0 && $2 != "0000000000000000") exit 1; if (n == 1 && $2 != "0000000000000008") exit 1; n++ } END { if (n != 2) exit 1 }'
readelf -sW build/termux-data-merged.o | awk '$8 == "scratch_local" { if (n == 0 && $2 != "0000000000000000") exit 1; if (n == 1 && $2 != "0000000000000010") exit 1; n++ } END { if (n != 2) exit 1 }'
readelf -sW build/termux-data-merged.o | grep -Eq 'GLOBAL[[:space:]]+DEFAULT[[:space:]]+[0-9]+[[:space:]]+exported_a'
readelf -x .data build/termux-data-merged.o | grep -q '0b000000'
readelf -x .data build/termux-data-merged.o | grep -q '16000000'
readelf -x .data build/termux-data-merged.o | grep -q '21000000'
readelf -S build/termux-data-merged.o | grep -Eq '\.bss.*NOBITS'
# ELF local metadata symbols such as STT_FILE legitimately have an empty name.
python3 - <<'PY'
import struct
p = "build/termux-data-a.o"
b = bytearray(open(p, "rb").read())
shoff = struct.unpack_from("<Q", b, 40)[0]
shentsize, shnum = struct.unpack_from("<HH", b, 58)
symtab = None
for i in range(shnum):
    off = shoff + i * shentsize
    if struct.unpack_from("<I", b, off + 4)[0] == 2:
        symtab = (struct.unpack_from("<Q", b, off + 24)[0],
                  struct.unpack_from("<Q", b, off + 32)[0],
                  struct.unpack_from("<Q", b, off + 56)[0])
        break
assert symtab is not None
off, size, entsize = symtab
assert entsize == 24 and size >= 48
# Convert the first local symbol after the mandatory null symbol to STT_FILE.
struct.pack_into("<I", b, off + entsize, 0)
b[off + entsize + 4] = 4
struct.pack_into("<H", b, off + entsize + 6, 0xfff1)
struct.pack_into("<Q", b, off + entsize + 8, 0)
struct.pack_into("<Q", b, off + entsize + 16, 0)
open("build/termux-file-symbol.o", "wb").write(b)
PY
build/cg-ld-merge --merge build/termux-file-symbol-merged.o build/termux-file-symbol.o build/termux-data-b.o
readelf -sW build/termux-file-symbol-merged.o | grep -Eq 'FILE[[:space:]]+LOCAL.*ABS'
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
  set +e
  build/termux-smoke
  status=$?
  set -e
  test "$status" -eq 7
  build/cg-termux --link-objects --input-object build/termux-smoke.o --output build/termux-object-link
  test -x build/termux-object-link
  readelf -h build/termux-object-link >/dev/null 2>&1
  set +e
  build/termux-object-link
  status=$?
  set -e
  test "$status" -eq 7
fi
echo "Termux driver smoke tests passed"

