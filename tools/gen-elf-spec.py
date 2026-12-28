#!/usr/bin/env python3
"""Generate ELF ABI assertions and relocation descriptors from target TOML."""
import pathlib
import sys
import tomllib

if len(sys.argv) != 3:
    raise SystemExit("usage: gen-elf-spec.py SPEC.toml OUTPUT.h")
src, dst = map(pathlib.Path, sys.argv[1:])
data = tomllib.loads(src.read_text())
elf = data["elf"]
required = ("class", "data", "machine", "header_size",
            "section_header_size", "symbol_size", "rela_size")
for key in required:
    if not isinstance(elf.get(key), int) or elf[key] <= 0:
        raise SystemExit(f"{src}: elf.{key} must be a positive integer")
if elf["class"] != 2 or elf["data"] != 1:
    raise SystemExit(f"{src}: this generator currently supports ELF64 little-endian")

lines = [
    "/* Generated from specs/termux-aarch64/elf64.toml; do not edit. */",
    "#ifndef CG_ELF_SPEC_H", "#define CG_ELF_SPEC_H",
    "#include <elf.h>", "#include <stdint.h>", "#include <stddef.h>",
    f"#define CG_ELF_CLASS {elf['class']}",
    f"#define CG_ELF_DATA {elf['data']}",
    f"#define CG_ELF_MACHINE {elf['machine']}",
    f"#define CG_ELF_HEADER_SIZE {elf['header_size']}",
    f"#define CG_ELF_SECTION_HEADER_SIZE {elf['section_header_size']}",
    f"#define CG_ELF_SYMBOL_SIZE {elf['symbol_size']}",
    f"#define CG_ELF_RELA_SIZE {elf['rela_size']}",
    "_Static_assert(sizeof(Elf64_Ehdr) == CG_ELF_HEADER_SIZE, \"ELF header layout mismatch\");",
    "_Static_assert(sizeof(Elf64_Shdr) == CG_ELF_SECTION_HEADER_SIZE, \"ELF section layout mismatch\");",
    "_Static_assert(sizeof(Elf64_Sym) == CG_ELF_SYMBOL_SIZE, \"ELF symbol layout mismatch\");",
    "_Static_assert(sizeof(Elf64_Rela) == CG_ELF_RELA_SIZE, \"ELF RELA layout mismatch\");",
    "typedef struct { uint32_t type; const char *name; const char *kind; uint32_t instruction_mask; uint32_t instruction_value; uint32_t field_mask; uint8_t field_shift; uint8_t scale; uint8_t signed_bits; uint8_t alignment; const char *expression; } CgElfRelocation;",
]
entries = data.get("relocations", {})
if not entries:
    raise SystemExit(f"{src}: no relocations declared")
lines.append("static const CgElfRelocation cg_elf_relocations[] = {")
for name, item in entries.items():
    if not isinstance(item.get("number"), int) or item["number"] < 0:
        raise SystemExit(f"{src}: {name}.number must be non-negative")
    kind = item.get("kind")
    if kind not in ("none", "pc_relative"):
        raise SystemExit(f"{src}: unsupported relocation kind {kind!r}")
    if kind == "pc_relative":
        for key in ("instruction_mask", "instruction_value", "field_mask",
                    "field_shift", "scale", "signed_bits", "alignment"):
            if not isinstance(item.get(key), int):
                raise SystemExit(f"{src}: {name}.{key} must be an integer")
        if item["scale"] <= 0 or item["alignment"] <= 0 or not 1 <= item["signed_bits"] <= 63:
            raise SystemExit(f"{src}: invalid range/alignment metadata for {name}")
        if item.get("expression") != "S+A-P":
            raise SystemExit(f"{src}: {name}: only S+A-P is currently executable")
    lines.append(
        "    { %d, \"%s\", \"%s\", UINT32_C(%d), UINT32_C(%d), UINT32_C(%d), %d, %d, %d, %d, \"%s\" }," %
        (item["number"], name, kind, item.get("instruction_mask", 0),
         item.get("instruction_value", 0), item.get("field_mask", 0),
         item.get("field_shift", 0), item.get("scale", 1),
         item.get("signed_bits", 0), item.get("alignment", 1),
         item.get("expression", "")))
lines += [
    "};",
    f"#define CG_ELF_RELOCATION_COUNT {len(entries)}",
    "static inline const CgElfRelocation *cg_elf_relocation(uint32_t type) {",
    "    for (size_t i = 0; i < CG_ELF_RELOCATION_COUNT; ++i)",
    "        if (cg_elf_relocations[i].type == type) return &cg_elf_relocations[i];",
    "    return NULL;", "}",
    "#endif",
]
# NULL is supplied by stddef.h.
dst.parent.mkdir(parents=True, exist_ok=True)
dst.write_text("\n".join(lines) + "\n")
print(f"generated ELF ABI and {len(entries)} relocation descriptors")
