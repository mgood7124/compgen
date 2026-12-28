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

static int run(struct vm *v) {
    for (;;) {
        size_t at = v->pc;
        if (v->pc >= v->size) return error(at, "execution fell off program");
        const struct cgvm_instruction *in = decode(v->code[v->pc++]);
        if (!in) return error(at, "unknown opcode");
        if (in->operand_bytes > v->size - v->pc) return error(at, "truncated operand");
        const uint8_t *p = v->code + v->pc;
        v->pc += in->operand_bytes;
        int32_t a, b;
        switch (in->operation) {
        case CGVM_OP_HALT: return 0;
        case CGVM_OP_CONST_I32: {
            uint32_t u = read_u32le(p);
            if (!push(v, (int32_t)u)) return error(at, "stack overflow");
            break;
        }
        case CGVM_OP_ADD: case CGVM_OP_SUB: case CGVM_OP_MUL:
        case CGVM_OP_DIV_S: case CGVM_OP_EQ:
            if (!pop(v, &b) || !pop(v, &a)) return error(at, "stack underflow");
            if (in->operation == CGVM_OP_ADD) a = (int32_t)((uint32_t)a + (uint32_t)b);
            else if (in->operation == CGVM_OP_SUB) a = (int32_t)((uint32_t)a - (uint32_t)b);
            else if (in->operation == CGVM_OP_MUL) a = (int32_t)((uint32_t)a * (uint32_t)b);
            else if (in->operation == CGVM_OP_EQ) a = (a == b);
            else {
                if (!b) return error(at, "division by zero");
                if (a == INT32_MIN && b == -1) return error(at, "division overflow");
                a /= b;
            }
            if (!push(v, a)) return error(at, "stack overflow");
            break;
        case CGVM_OP_DUP:
            if (!v->sp) return error(at, "stack underflow");
            if (!push(v, v->stack[v->sp - 1])) return error(at, "stack overflow");
            break;
        case CGVM_OP_DROP:
            if (!pop(v, &a)) return error(at, "stack underflow");
            break;
        case CGVM_OP_LOAD_LOCAL:
            if (p[0] >= CGVM_LOCAL_LIMIT) return error(at, "local index out of range");
            if (!push(v, v->locals[p[0]])) return error(at, "stack overflow");
            break;
        case CGVM_OP_STORE_LOCAL:
            if (p[0] >= CGVM_LOCAL_LIMIT) return error(at, "local index out of range");
            if (!pop(v, &v->locals[p[0]])) return error(at, "stack underflow");
            break;
        case CGVM_OP_JMP: case CGVM_OP_JZ: {
            int take = 1;
            if (in->operation == CGVM_OP_JZ) {
                if (!pop(v, &a)) return error(at, "stack underflow");
                take = (a == 0);
            }
            if (take) {
                int16_t d = (int16_t)((uint16_t)p[0] | (uint16_t)p[1] << 8);
                int64_t dest = (int64_t)v->pc + d;
                if (dest < 0 || (uint64_t)dest >= v->size)
                    return error(at, "branch out of range");
                v->pc = (size_t)dest;
            }
            break;
        }
        default: return error(at, "unimplemented generated operation");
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
