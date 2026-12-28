# Bare-metal target specification contract

A bare-metal target is a hardware execution profile, not an OS profile with libc disabled. It must explicitly describe the hardware execution contract and must not inherit hosted defaults.

A concrete profile selects:
- machine/ISA and endianness;
- CGOM object model and a separately selected container or image format;
- memory regions (origin, length, permissions, address space and load/run relationship);
- reset/startup sequence and hardware entry point;
- stack region and initial stack pointer;
- interrupt/vector table layout where applicable;
- peripheral/device register descriptions where applicable;
- relocation and linker placement policy;
- optional boot protocol, debug transport and runtime support.

The generic schema in target-environments.toml defines the required fields. Concrete board profiles belong in their own directories and must reference exact machine, memory-map, startup, ABI and container specifications. No generic memory addresses, reset vectors or peripheral addresses are assumed.

Bare-metal builds do not implicitly link libc, CRT, an OS loader or dynamic libraries. A target may explicitly supply a freestanding runtime, but that runtime is a separate target component and is not silently bundled.
