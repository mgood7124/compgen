#!/usr/bin/env python3
"""Generate C AArch64 encoding macros from restricted CGDL encoding clauses."""
from pathlib import Path
import re
import sys

source = Path(sys.argv[1])
output = Path(sys.argv[2])
text = source.read_text()
blocks = re.findall(r"instruction\s+([A-Z][A-Z0-9_]*)\s*\{(.*?)\n\s*\}", text, re.S)
if not blocks:
    raise SystemExit(f"{source}: no instruction declarations found")

macros = []
for name, body in blocks:
    match = re.search(r"\bencoding\s*:\s*(.*?)\s*;", body, re.S)
    if not match:
        continue
    expr = match.group(1).strip()
    params = list(dict.fromkeys(re.findall(
        r"(?<![0-9A-Za-z_])([A-Za-z_][A-Za-z0-9_]*)(?![A-Za-z0-9_])", expr)))
    if not params or any(not re.fullmatch(r"[a-z][a-z0-9_]*", p) for p in params):
        raise SystemExit(f"{name}: invalid encoding operands: {params}")
    if not re.fullmatch(r"[A-Za-z0-9_xX()|<>+\-\s]+", expr):
        raise SystemExit(f"{name}: unsupported encoding expression: {expr}")
    for p in sorted(params, key=len, reverse=True):
        expr = re.sub(rf"\b{p}\b", f"(uint32_t)({p})", expr)
    macros.append(f"#define CG_A64_{name}({', '.join(params)}) ((uint32_t)({expr}))")

if not macros:
    raise SystemExit(f"{source}: no concrete encoding clauses found")
output.parent.mkdir(parents=True, exist_ok=True)
output.write_text(
    "/* Generated from specs/termux-aarch64/isa.cgdl; do not edit. */\n"
    "#ifndef CG_A64_ENCODINGS_H\n#define CG_A64_ENCODINGS_H\n"
    "#include <stdint.h>\n" + "\n".join(macros) + "\n#endif\n")
print(f"generated {len(macros)} AArch64 instruction encodings")
