#!/bin/sh
set -eu
mkdir -p build
# Copied specs resolve their sibling semantic-machine file from build/.
cp specs/vm/semantic-machine.toml build/semantic-machine.toml
python3 tools/gen-vm.py specs/vm/stack8.toml build/vm-spec.h
python3 tools/gen-vm-assembler.py specs/vm/stack8.toml specs/vm/assembler.toml build/vm-assembler.json
grep -q 'CGVM_CONST_I32 = 1' build/vm-spec.h
grep -q 'CGVM_HEADER_SIZE 16u' build/vm-spec.h
python3 tools/gen-vm-assembler.py specs/vm/stack8.toml specs/vm/assembler.toml build/vm-assembler-repeat.json
cmp build/vm-assembler.json build/vm-assembler-repeat.json
python3 tools/gen-vm.py specs/vm/stack8.toml build/vm-spec-repeat.h
cmp build/vm-spec.h build/vm-spec-repeat.h
grep -q 'struct cgvm_semantic { uint8_t operation, argument; }' build/vm-spec.h
grep -q 'CGVM_PRIM_BINARY' build/vm-spec.h
# The execution loop dispatches generated semantic IDs through generic handlers,
# rather than maintaining an operation-ID switch.
grep -q 'eval_semantic_program(v, program, operand, at)' src/vm.c
if grep -Eq 'semantic_handlers|switch \(semantic->operation\)' src/vm.c; then
    echo "VM runtime still dispatches through operation-specific handlers" >&2
    exit 1
fi
# Semantic names are specification aliases, not runtime dispatch identifiers.
python3 - <<'PY'
from pathlib import Path
import subprocess
spec = Path("specs/vm/stack8.toml").read_text()
renamed = spec.replace('"binary_add"', '"generic_sum"')
Path("build/vm-renamed-semantic.toml").write_text(renamed)
subprocess.run(["python3", "tools/gen-vm.py", "build/vm-renamed-semantic.toml",
                "build/vm-renamed-semantic.h"], check=True)
assert Path("build/vm-renamed-semantic.h").read_bytes() == Path("build/vm-spec.h").read_bytes()
invalid = spec.replace('operator = "add"', 'operator = "not-an-operation"')
Path("build/vm-invalid-semantic.toml").write_text(invalid)
result = subprocess.run(["python3", "tools/gen-vm.py", "build/vm-invalid-semantic.toml",
                         "build/vm-invalid-semantic.h"], stdout=subprocess.DEVNULL,
                        stderr=subprocess.DEVNULL)
assert result.returncode != 0, "generator accepted an unknown semantic operator"

machine = Path("specs/vm/semantic-machine.toml").read_text()
Path("build/semantic-machine.toml").write_text(machine.replace("add = 1", "add = 9"))
Path("build/vm-custom-machine.toml").write_text(spec)
subprocess.run(["python3", "tools/gen-vm.py", "build/vm-custom-machine.toml",
                "build/vm-custom-machine.h"], check=True)
generated = Path("build/vm-custom-machine.h").read_text()
assert "CGVM_BINARY_ADD = 9" in generated
assert "{2, 9}" in generated, "semantic program did not use machine-defined operator ID"

bad_machine = machine.replace('version = 1', 'version = 99', 1)
Path("build/semantic-machine.toml").write_text(bad_machine)
result = subprocess.run(["python3", "tools/gen-vm.py", "build/vm-custom-machine.toml",
                         "build/vm-bad-machine.h"], stdout=subprocess.DEVNULL,
                        stderr=subprocess.DEVNULL)
assert result.returncode != 0, "generator accepted unsupported semantic machine version"

# Malformed RPN programs are rejected during specification validation.
bad_program = machine.replace('add = "lhs rhs add"', 'add = "lhs add"')
Path("build/semantic-machine.toml").write_text(bad_program)
Path("build/vm-custom-machine.toml").write_text(spec)
result = subprocess.run(["python3", "tools/gen-vm.py", "build/vm-custom-machine.toml",
                         "build/vm-bad-expression.h"], stdout=subprocess.DEVNULL,
                        stderr=subprocess.DEVNULL)
assert result.returncode != 0, "generator accepted an expression with stack underflow"

# TOML booleans are Python integers by subclassing; schema integer fields
# must reject booleans rather than silently treating true as 1.
for old, new, label in [
    ("id = 0", "id = true", "boolean operation ID"),
    ("operand_bytes = 0", "operand_bytes = true", "boolean operand width"),
]:
    Path("build/semantic-machine.toml").write_text(machine.replace(old, new, 1))
    Path("build/vm-invalid-type.toml").write_text(spec)
    result = subprocess.run(["python3", "tools/gen-vm.py", "build/vm-invalid-type.toml",
                             "build/vm-invalid-type.h"], stdout=subprocess.DEVNULL,
                            stderr=subprocess.DEVNULL)
    assert result.returncode != 0, f"generator accepted {label}"

Path("build/semantic-machine.toml").write_text(machine)
for old, new, label in [
    ("pops = 0", "pops = true", "boolean stack effect"),
]:
    Path("build/vm-invalid-type.toml").write_text(spec.replace(old, new, 1))
    result = subprocess.run(["python3", "tools/gen-vm.py", "build/vm-invalid-type.toml",
                             "build/vm-invalid-type.h"], stdout=subprocess.DEVNULL,
                            stderr=subprocess.DEVNULL)
    assert result.returncode != 0, f"generator accepted {label}"

oversized = spec.replace("pops = 0", "pops = 256", 1)
Path("build/vm-oversized-effect.toml").write_text(oversized)
result = subprocess.run(["python3", "tools/gen-vm.py", "build/vm-oversized-effect.toml",
                         "build/vm-oversized-effect.h"], stdout=subprocess.DEVNULL,
                        stderr=subprocess.DEVNULL)
assert result.returncode != 0, "generator accepted stack effect outside emitted field width"
PY
python3 - <<'PY'
from pathlib import Path
import tomllib
root = Path.cwd()
target_path = root / "specs/vm/target.toml"
target = tomllib.loads(target_path.read_text())
object_model = (target_path.parent / target["target"]["object_model"]).resolve()
container = (target_path.parent / target["target"]["container_definition"]).resolve()
assert object_model.is_file(), object_model
assert container.is_file(), container
model = tomllib.loads(object_model.read_text())
assert model["schema"] == "CGOM"
assert model["container"]["format_is_independent_of_object_model"] is True
assert target["target"]["object_format"] == "cgvm"
environment = tomllib.loads((target_path.parent / target["target"]["environment_specification"]).resolve().read_text())
assert target["target"]["execution_environment"] == "hosted"
assert set(("hosted", "freestanding", "bare_metal")) <= set(environment["environment"])
bare = environment["profile_requirements"]["bare_metal_required"]
assert set(("memory_map", "startup_definition", "entry_point", "stack")) == set(bare)
PY
python3 tools/validate-target.py specs/vm/target.toml
cat > build/bare-metal-memory.toml <<'EOF'
[[region]]
name = "RAM"
origin = 0
length = 4096
permissions = ["read", "write", "execute"]
EOF
cat > build/bare-metal-startup.toml <<'EOF'
entry = "_reset"
stack_region = "RAM"
EOF
cat > build/bare-metal-image.toml <<'EOF'
format = "raw"
EOF
cat > build/bare-metal-target.toml <<'EOF'
[target]
name = "validator-fixture"
architecture = "test-architecture"
endianness = "little"
execution_environment = "bare_metal"
environment_specification = "../specs/target-environments.toml"
object_model = "../specs/object-model.toml"
container_definition = "bare-metal-image.toml"
memory_map = "bare-metal-memory.toml"
startup_definition = "bare-metal-startup.toml"
entry_point = "_reset"
stack = { region = "RAM", initial_value = "RAM.end" }
EOF
python3 tools/validate-target.py build/bare-metal-target.toml
sed '/^stack = /d' build/bare-metal-target.toml > build/bare-metal-invalid.toml
if python3 tools/validate-target.py build/bare-metal-invalid.toml >/dev/null 2>&1; then
    echo "bare-metal validator accepted missing stack" >&2
    exit 1
fi
# The machine specification owns operator behaviour: changing its RPN
# program changes execution without changing the runtime or generator source.
mkdir -p build/custom
python3 - <<'PY'
from pathlib import Path
machine = Path("specs/vm/semantic-machine.toml").read_text()
changed = machine.replace('add = "lhs rhs add"', 'add = "lhs rhs sub"')
assert changed != machine
Path("build/custom/semantic-machine.toml").write_text(changed)
spec = Path("specs/vm/stack8.toml").read_text()
Path("build/custom/stack8.toml").write_text(spec)
PY
python3 tools/gen-vm.py build/custom/stack8.toml build/custom/vm-spec.h
${CC:-cc} -std=c11 -Wall -Wextra -Wpedantic -Werror -Ibuild/custom src/vm.c -o build/cg-vm-custom
# Stateful operations are programs too: changing DUP to DISCARD changes execution.
python3 - <<'PY'
from pathlib import Path
machine = Path("specs/vm/semantic-machine.toml").read_text()
changed = machine.replace('duplicate = "duplicate"', 'duplicate = "discard"')
assert changed != machine
Path("build/custom/semantic-machine.toml").write_text(changed)
PY
python3 tools/gen-vm.py build/custom/stack8.toml build/custom/vm-spec.h
${CC:-cc} -std=c11 -Wall -Wextra -Wpedantic -Werror -Ibuild/custom src/vm.c -o build/cg-vm-custom-stack
cat > build/semantic-stack.asm <<'EOF'
CONST_I32 42
DUP
HALT
EOF
python3 tools/asm-vm.py build/vm-assembler.json build/semantic-stack.asm build/semantic-stack.cgvm
${CC:-cc} -std=c11 -Wall -Wextra -Wpedantic -Werror -Ibuild src/vm.c -o build/cg-vm
python3 tools/asm-vm.py build/vm-assembler.json examples/vm/add.asm build/assembled-add.cgvm
python3 cg-vm/generate.py examples/vm/answer.mc build/compiled-answer.cgvm
python3 cg-vm/generate.py examples/vm/control.mc build/compiled-control.cgvm
python3 - <<'PY'
from pathlib import Path
import struct
source = """; jump over a dead constant
.entry start
start:
    CONST_I32 42
    JMP done
    CONST_I32 0
done:
    HALT
"""
Path("build/branch.asm").write_text(source)
Path("build/invalid.asm").write_text("NOT_AN_OPCODE\n")
PY
python3 tools/asm-vm.py build/vm-assembler.json build/branch.asm build/branch.cgvm
cat > build/infinite.asm <<'EOF'
.entry loop
loop:
    JMP loop
EOF
python3 tools/asm-vm.py build/vm-assembler.json build/infinite.asm build/infinite.cgvm
if python3 tools/asm-vm.py build/vm-assembler.json build/invalid.asm build/invalid.cgvm >/dev/null 2>&1; then
    echo "assembler accepted unknown instruction" >&2
    exit 1
fi
python3 - <<'PY'
from pathlib import Path
import struct

def container(code, *, magic=b"CGVM", version=1, flags=0, size=None, entry=0):
    n = len(code) if size is None else size
    return magic + struct.pack("<HHII", version, flags, n, entry) + code

Path("build/vm-add.cgvm").write_bytes(container(bytes([1,19,0,0,0,1,23,0,0,0,2,0])))
Path("build/vm-local.cgvm").write_bytes(container(bytes([1,7,0,0,0,9,0,8,0,1,6,0,0,0,4,0])))
Path("build/vm-divzero.cgvm").write_bytes(container(bytes([1,1,0,0,0,1,0,0,0,0,5,0])))
Path("build/vm-invalid-op.cgvm").write_bytes(container(bytes([255])))
Path("build/vm-truncated-op.cgvm").write_bytes(container(bytes([1,1,0])))
Path("build/vm-bad-magic.cgvm").write_bytes(container(bytes([0]), magic=b"NOPE"))
Path("build/vm-bad-version.cgvm").write_bytes(container(bytes([0]), version=2))
Path("build/vm-bad-flags.cgvm").write_bytes(container(bytes([0]), flags=1))
Path("build/vm-bad-size.cgvm").write_bytes(container(bytes([0]), size=2))
Path("build/vm-bad-entry.cgvm").write_bytes(container(bytes([0]), entry=1))
Path("build/vm-short-header.cgvm").write_bytes(b"CGVM")
Path("build/vm-branch-into-operand.cgvm").write_bytes(container(bytes([10,0xfe,0xff,0])))
Path("build/compiled-expression.mc").write_text(
    "int main() { return -2 + 3 * 4 == 10; }\n")
Path("build/compiled-invalid.mc").write_text(
    "int main() { return 1 + ; }\n")
Path("build/compiled-overflow.mc").write_text(
    "int main() { return 2147483648; }\n")
Path("build/compiled-undeclared.mc").write_text(
    "int main() { return missing; }\n")
local_declarations = "\n".join(
    f"int value{index} = 0;" for index in range(257)
)
Path("build/compiled-too-many-locals.mc").write_text(
    f"int main() {{ {local_declarations} return 0; }}\n"
)
PY
test "$(build/cg-vm build/vm-add.cgvm)" = 42
test "$(build/cg-vm-custom build/vm-add.cgvm)" = -4
test "$(build/cg-vm-custom-stack build/semantic-stack.cgvm)" = ""
test "$(build/cg-vm build/assembled-add.cgvm)" = 42
test "$(build/cg-vm build/compiled-answer.cgvm)" = 42
test "$(build/cg-vm build/compiled-control.cgvm)" = 42
test "$(build/cg-vm build/branch.cgvm)" = 42
test "$(build/cg-vm build/vm-local.cgvm)" = 42
python3 cg-vm/generate.py build/compiled-expression.mc build/compiled-expression.cgvm
test "$(build/cg-vm build/compiled-expression.cgvm)" = 1
for source in build/compiled-invalid.mc build/compiled-overflow.mc \
              build/compiled-undeclared.mc build/compiled-too-many-locals.mc; do
    if python3 cg-vm/generate.py "$source" build/should-not-exist.cgvm >/dev/null 2>&1; then
        echo "VM compiler accepted invalid source: $source" >&2
        exit 1
    fi
done
if build/cg-vm build/infinite.cgvm >/dev/null 2>&1; then
    echo "VM accepted an infinite loop beyond its fuel limit" >&2
    exit 1
fi
for p in build/vm-divzero.cgvm build/vm-invalid-op.cgvm build/vm-truncated-op.cgvm \
         build/vm-bad-magic.cgvm build/vm-bad-version.cgvm build/vm-bad-flags.cgvm \
         build/vm-bad-size.cgvm build/vm-bad-entry.cgvm build/vm-short-header.cgvm \
         build/vm-branch-into-operand.cgvm; do
    if build/cg-vm "$p" >/dev/null 2>&1; then
        echo "unexpected success: $p" >&2
        exit 1
    fi
done
# Stateful semantic programs use specification-authored stack contracts.
python3 - <<'PY'
from pathlib import Path
import subprocess
machine = Path("specs/vm/semantic-machine.toml").read_text()
spec = Path("specs/vm/stack8.toml").read_text()
for old, new, label in [
    ('execute = "halt"', 'execute = "halt discard"', "primitive after terminator"),
    ('pops = 1', 'pops = -1', "negative primitive stack contract"),
]:
    Path("build/semantic-machine.toml").write_text(machine.replace(old, new))
    Path("build/vm-invalid-program.toml").write_text(spec)
    result = subprocess.run(["python3", "tools/gen-vm.py", "build/vm-invalid-program.toml",
                             "build/vm-invalid-program.h"], stdout=subprocess.DEVNULL,
                            stderr=subprocess.DEVNULL)
    assert result.returncode != 0, f"generator accepted {label}"
Path("build/semantic-machine.toml").write_text(machine)
PY
echo "VM smoke tests passed"
