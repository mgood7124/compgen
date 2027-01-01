#include <inttypes.h>
#include <limits.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "vm-spec.h"

struct vm {
    int32_t *stack;
    int32_t *locals;
    size_t sp, pc, size;
    const uint8_t *code;
};

static uint32_t read_u32le(const uint8_t *p);

static const struct cgvm_instruction *decode(uint8_t op) {
    for (size_t i = 0; i < CGVM_INSTRUCTION_COUNT; i++)
        if (cgvm_instructions[i].opcode == op) return &cgvm_instructions[i];
    return NULL;
}

static int error(size_t pc, const char *s) {
    fprintf(stderr, "cg-vm: code offset %zu: %s\n", pc, s);
    return 1;
}

static int pop(struct vm *v, int32_t *x) {
    if (!v->sp) return 0;
    *x = v->stack[--v->sp];
    return 1;
}

static int push(struct vm *v, int32_t x) {
    if (v->sp == CGVM_STACK_LIMIT) return 0;
    v->stack[v->sp++] = x;
    return 1;
}

/* Generic semantic-program interpreter. The program vocabulary is deliberately
 * independent of VM opcodes and operation IDs; specifications compose these
 * reusable state and arithmetic primitives into each semantic operation. */
static int eval_semantic_program(struct vm *v, const char *program,
                                 const uint8_t *operand, size_t at) {
    int32_t values[16], lhs = 0, rhs = 0;
    size_t count = 0;
    int operands_loaded = 0;
    const char *p = program;
    while (*p) {
        while (*p == ' ' || *p == '\t' || *p == '\n') ++p;
        if (!*p) break;
        const char *begin = p;
        while (*p && *p != ' ' && *p != '\t' && *p != '\n') ++p;
        size_t n = (size_t)(p - begin);
        if (n == 3 && (!memcmp(begin, "lhs", 3) ||
                       !memcmp(begin, "rhs", 3))) {
            if (!operands_loaded) {
                if (!pop(v, &rhs) || !pop(v, &lhs))
                    return error(at, "stack underflow");
                operands_loaded = 1;
            }
            if (count == 16) return error(at, "semantic expression stack overflow");
            values[count++] = begin[0] == 'l' ? lhs : rhs;
        } else if (n == 3 && !memcmp(begin, "add", 3)) {
            if (count < 2) return error(at, "semantic expression stack underflow");
            int32_t right = values[--count], left = values[--count];
            values[count++] = (int32_t)((uint32_t)left + (uint32_t)right);
        } else if (n == 3 && !memcmp(begin, "sub", 3)) {
            if (count < 2) return error(at, "semantic expression stack underflow");
            int32_t right = values[--count], left = values[--count];
            values[count++] = (int32_t)((uint32_t)left - (uint32_t)right);
        } else if (n == 3 && !memcmp(begin, "mul", 3)) {
            if (count < 2) return error(at, "semantic expression stack underflow");
            int32_t right = values[--count], left = values[--count];
            values[count++] = (int32_t)((uint32_t)left * (uint32_t)right);
        } else if (n == 5 && !memcmp(begin, "div_s", 5)) {
            if (count < 2) return error(at, "semantic expression stack underflow");
            int32_t right = values[--count], left = values[--count];
            if (!right || (left == INT32_MIN && right == -1))
                return error(at, "invalid signed division");
            values[count++] = left / right;
        } else if (n == 2 && !memcmp(begin, "eq", 2)) {
            if (count < 2) return error(at, "semantic expression stack underflow");
            int32_t right = values[--count], left = values[--count];
            values[count++] = left == right;
        } else if (n == 4 && !memcmp(begin, "halt", 4)) {
            return 2;
        } else if (n == 16 && !memcmp(begin, "push_i32_operand", 16)) {
            if (!push(v, (int32_t)read_u32le(operand)))
                return error(at, "stack overflow");
        } else if (n == 9 && !memcmp(begin, "duplicate", 9)) {
            if (!v->sp) return error(at, "stack underflow");
            if (!push(v, v->stack[v->sp - 1]))
                return error(at, "stack overflow");
        } else if (n == 7 && !memcmp(begin, "discard", 7)) {
            int32_t ignored;
            if (!pop(v, &ignored)) return error(at, "stack underflow");
        } else if (n == 13 && !memcmp(begin, "load_local_u8", 13)) {
            if (!push(v, v->locals[operand[0]]))
                return error(at, "stack overflow");
        } else if (n == 14 && !memcmp(begin, "store_local_u8", 14)) {
            if (!pop(v, &v->locals[operand[0]]))
                return error(at, "stack underflow");
        } else if (n == 10 && !memcmp(begin, "branch_i16", 10)) {
            int16_t displacement =
                (int16_t)((uint16_t)operand[0] | (uint16_t)operand[1] << 8);
            int64_t destination = (int64_t)v->pc + displacement;
            if (destination < 0 || (uint64_t)destination >= v->size)
                return error(at, "branch out of range");
            v->pc = (size_t)destination;
        } else if (n == 15 && !memcmp(begin, "branch_zero_i16", 15)) {
            int32_t condition;
            if (!pop(v, &condition)) return error(at, "stack underflow");
            if (condition == 0) {
                int16_t displacement =
                    (int16_t)((uint16_t)operand[0] | (uint16_t)operand[1] << 8);
                int64_t destination = (int64_t)v->pc + displacement;
                if (destination < 0 || (uint64_t)destination >= v->size)
                    return error(at, "branch out of range");
                v->pc = (size_t)destination;
            }
        } else {
            return error(at, "unknown semantic primitive");
        }
    }
    if (count) {
        if (count != 1) return error(at, "semantic program left an invalid expression stack");
        if (!push(v, values[0])) return error(at, "stack overflow");
    }
    return 0;
}

static const char *operator_expression(uint8_t operation, uint8_t argument) {
    for (size_t i = 0; i < CGVM_OPERATOR_PROGRAM_COUNT; ++i)
        if (cgvm_operator_programs[i].operation == operation &&
            cgvm_operator_programs[i].argument == argument)
            return cgvm_operator_programs[i].expression;
    return NULL;
}

static uint32_t read_u32le(const uint8_t *p) {
    return (uint32_t)p[0] | (uint32_t)p[1] << 8 |
           (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24;
}

static int load_container(const uint8_t *file, size_t file_size,
                          const uint8_t **code, size_t *code_size, size_t *entry) {
    static const uint8_t magic[4] = CGVM_MAGIC_BYTES;
    if (file_size < CGVM_HEADER_SIZE) {
        fprintf(stderr, "cg-vm: truncated container header\n");
        return 0;
    }
    if (memcmp(file, magic, sizeof magic) != 0) {
        fprintf(stderr, "cg-vm: invalid container magic\n");
        return 0;
    }
    if (file[4] != CGVM_FORMAT_VERSION || file[5] != 0) {
        fprintf(stderr, "cg-vm: unsupported container version\n");
        return 0;
    }
    if (file[6] != (CGVM_FLAGS & 0xffu) || file[7] != (CGVM_FLAGS >> 8)) {
        fprintf(stderr, "cg-vm: unsupported container flags\n");
        return 0;
    }
    uint32_t n = read_u32le(file + 8);
    uint32_t start = read_u32le(file + 12);
    if ((uint64_t)n != file_size - CGVM_HEADER_SIZE || n == 0) {
        fprintf(stderr, "cg-vm: container code size mismatch\n");
        return 0;
    }
    if (start >= n) {
        fprintf(stderr, "cg-vm: entry point outside code section\n");
        return 0;
    }
    *code = file + CGVM_HEADER_SIZE;
    *code_size = n;
    *entry = start;
    return 1;
}

/* Validate the complete instruction stream before execution. This prevents
 * branches and entry points from landing in operand bytes. */
static int verify_code(const uint8_t *code, size_t size, size_t entry) {
    uint8_t *boundary = calloc(size, 1);
    if (!boundary) {
        perror("calloc");
        return 0;
    }
    size_t pc = 0;
    while (pc < size) {
        size_t at = pc;
        boundary[at] = 1;
        const struct cgvm_instruction *in = decode(code[pc++]);
        if (!in) {
            error(at, "unknown opcode during verification");
            free(boundary);
            return 0;
        }
        if (in->operand_bytes > size - pc) {
            error(at, "truncated operand during verification");
            free(boundary);
            return 0;
        }
        pc += in->operand_bytes;
    }
    if (entry >= size || !boundary[entry]) {
        error(entry, "entry point is not an instruction boundary");
        free(boundary);
        return 0;
    }
    pc = 0;
    while (pc < size) {
        size_t at = pc;
        const struct cgvm_instruction *in = decode(code[pc++]);
        const uint8_t *operand = code + pc;
        pc += in->operand_bytes;
        if (in->control_flow == CGVM_FLOW_RELATIVE_I16 ||
            in->control_flow == CGVM_FLOW_CONDITIONAL_RELATIVE_I16) {
            int16_t displacement = (int16_t)(
                (uint16_t)operand[0] | (uint16_t)operand[1] << 8);
            int64_t destination = (int64_t)pc + displacement;
            if (destination < 0 || (uint64_t)destination >= size ||
                !boundary[(size_t)destination]) {
                error(at, "branch target is not an instruction boundary");
                free(boundary);
                return 0;
            }
        }
    }
    free(boundary);
    return 1;
}

static int run(struct vm *v) {
    size_t executed = 0;
    for (;;) {
        size_t at = v->pc;
        if (++executed > CGVM_INSTRUCTION_LIMIT)
            return error(at, "instruction limit exceeded");
        if (v->pc >= v->size) return error(at, "execution fell off program");
        const struct cgvm_instruction *in = decode(v->code[v->pc++]);
        if (!in) return error(at, "unknown opcode");
        if (in->operand_bytes > v->size - v->pc)
            return error(at, "truncated operand");
        const uint8_t *operand = v->code + v->pc;
        v->pc += in->operand_bytes;
        for (size_t i = 0; i < in->semantic_count; i++) {
            const struct cgvm_semantic *semantic =
                &cgvm_semantics[in->semantic_offset + i];
            const char *program =
                operator_expression(semantic->operation, semantic->argument);
            if (!program) return error(at, "missing generated semantic program");
            int status = eval_semantic_program(v, program, operand, at);
            if (status == 2) return 0;
            if (status != 0) return 1;
        }
    }
}

int main(int argc, char **argv) {
    if (argc != 2) {
        fprintf(stderr, "usage: cg-vm PROGRAM.cgvm\n");
        return 2;
    }
    FILE *f = fopen(argv[1], "rb");
    if (!f) { perror(argv[1]); return 2; }
    if (fseek(f, 0, SEEK_END)) { perror("seek"); fclose(f); return 2; }
    long n = ftell(f);
    if (n < 0 || fseek(f, 0, SEEK_SET)) {
        fprintf(stderr, "cg-vm: unreadable program\n");
        fclose(f);
        return 2;
    }
    if ((uintmax_t)n > SIZE_MAX) {
        fprintf(stderr, "cg-vm: program too large\n");
        fclose(f);
        return 2;
    }
    size_t file_size = (size_t)n;
    uint8_t *file = malloc(file_size ? file_size : 1);
    if (!file) { perror("malloc"); fclose(f); return 2; }
    if (fread(file, 1, file_size, f) != file_size) {
        perror("read"); free(file); fclose(f); return 2;
    }
    fclose(f);

    const uint8_t *code;
    size_t code_size, entry;
    if (!load_container(file, file_size, &code, &code_size, &entry)) {
        free(file);
        return 2;
    }
    if (!verify_code(code, code_size, entry)) {
        free(file);
        return 2;
    }
    struct vm v = {0};
    v.stack = calloc(CGVM_STACK_LIMIT, sizeof *v.stack);
    v.locals = calloc(CGVM_LOCAL_LIMIT, sizeof *v.locals);
    if (!v.stack || !v.locals) {
        perror("calloc"); free(v.stack); free(v.locals); free(file); return 2;
    }
    v.code = code;
    v.size = code_size;
    v.pc = entry;
    int rc = run(&v);
    if (!rc && v.sp) printf("%" PRId32 "\n", v.stack[v.sp - 1]);
    free(v.stack);
    free(v.locals);
    free(file);
    return rc;
}
