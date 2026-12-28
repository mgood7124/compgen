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

/* Generic RPN expression evaluator used by specification-authored operator
 * programs. It knows values and arithmetic primitives, not VM instruction IDs. */
static int eval_expression(const char *expression, int32_t lhs, int32_t rhs,
                           int32_t *result) {
    int32_t values[16];
    size_t count = 0;
    const char *p = expression;
    while (*p) {
        while (*p == ' ') ++p;
        if (!*p) break;
        const char *begin = p;
        while (*p && *p != ' ') ++p;
        size_t n = (size_t)(p - begin);
        if ((n == 3 && !memcmp(begin, "lhs", 3)) ||
            (n == 3 && !memcmp(begin, "rhs", 3))) {
            if (count == 16) return 0;
            values[count++] = begin[0] == 'l' ? lhs : rhs;
            continue;
        }
        if (count < 2) return 0;
        int32_t right = values[--count], left = values[--count];
        if (n == 3 && !memcmp(begin, "add", 3))
            values[count++] = (int32_t)((uint32_t)left + (uint32_t)right);
        else if (n == 3 && !memcmp(begin, "sub", 3))
            values[count++] = (int32_t)((uint32_t)left - (uint32_t)right);
        else if (n == 3 && !memcmp(begin, "mul", 3))
            values[count++] = (int32_t)((uint32_t)left * (uint32_t)right);
        else if (n == 5 && !memcmp(begin, "div_s", 5)) {
            if (!right || (left == INT32_MIN && right == -1)) return 0;
            values[count++] = left / right;
        } else if (n == 2 && !memcmp(begin, "eq", 2))
            values[count++] = (left == right);
        else return 0;
    }
    if (count != 1) return 0;
    *result = values[0];
    return 1;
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

typedef int (*semantic_handler)(struct vm *, const struct cgvm_semantic *,
                                const uint8_t *, size_t);

static int semantic_halt(struct vm *v, const struct cgvm_semantic *s,
                         const uint8_t *operand, size_t at) {
    (void)v; (void)s; (void)operand; (void)at;
    return 2;
}

static int semantic_push_operand(struct vm *v, const struct cgvm_semantic *s,
                                  const uint8_t *operand, size_t at) {
    (void)s;
    if (!push(v, (int32_t)read_u32le(operand)))
        return error(at, "stack overflow");
    return 0;
}

static int semantic_binary(struct vm *v, const struct cgvm_semantic *s,
                           const uint8_t *operand, size_t at) {
    (void)operand;
    int32_t lhs, rhs, result;
    if (!pop(v, &rhs) || !pop(v, &lhs))
        return error(at, "stack underflow");
    const char *expression = operator_expression(s->operation, s->argument);
    if (!expression || !eval_expression(expression, lhs, rhs, &result))
        return error(at, "invalid or failed semantic expression");
    if (!push(v, result)) return error(at, "stack overflow");
    return 0;
}

static int semantic_stack(struct vm *v, const struct cgvm_semantic *s,
                          const uint8_t *operand, size_t at) {
    (void)operand;
    if (s->argument == CGVM_STACK_DUPLICATE) {
        if (!v->sp) return error(at, "stack underflow");
        if (!push(v, v->stack[v->sp - 1]))
            return error(at, "stack overflow");
    } else if (s->argument == CGVM_STACK_DISCARD) {
        int32_t ignored;
        if (!pop(v, &ignored)) return error(at, "stack underflow");
    } else return error(at, "unknown stack operation");
    return 0;
}

static int semantic_local(struct vm *v, const struct cgvm_semantic *s,
                          const uint8_t *operand, size_t at) {
    if (s->argument == CGVM_LOCAL_LOAD) {
        if (!push(v, v->locals[operand[0]]))
            return error(at, "stack overflow");
    } else if (s->argument == CGVM_LOCAL_STORE) {
        if (!pop(v, &v->locals[operand[0]]))
            return error(at, "stack underflow");
    } else return error(at, "unknown local operation");
    return 0;
}

static int semantic_branch(struct vm *v, const struct cgvm_semantic *s,
                           const uint8_t *operand, size_t at) {
    int take;
    if (s->argument == CGVM_BRANCH_ALWAYS) {
        take = 1;
    } else if (s->argument == CGVM_BRANCH_ZERO) {
        int32_t condition;
        if (!pop(v, &condition)) return error(at, "stack underflow");
        take = condition == 0;
    } else return error(at, "unknown branch operation");
    if (take) {
        int16_t displacement =
            (int16_t)((uint16_t)operand[0] | (uint16_t)operand[1] << 8);
        int64_t destination = (int64_t)v->pc + displacement;
        if (destination < 0 || (uint64_t)destination >= v->size)
            return error(at, "branch out of range");
        v->pc = (size_t)destination;
    }
    return 0;
}

/* This table is the generic runtime's primitive vocabulary. The generated
 * semantic operation IDs select handlers; VM opcode IDs never appear here. */
static const semantic_handler semantic_handlers[256] = {
    [CGVM_PRIM_HALT] = semantic_halt,
    [CGVM_PRIM_PUSH_OPERAND] = semantic_push_operand,
    [CGVM_PRIM_BINARY] = semantic_binary,
    [CGVM_PRIM_STACK] = semantic_stack,
    [CGVM_PRIM_LOCAL] = semantic_local,
    [CGVM_PRIM_BRANCH] = semantic_branch
};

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
            semantic_handler handler = semantic_handlers[semantic->operation];
            if (!handler) return error(at, "unknown generic semantic operation");
            int status = handler(v, semantic, operand, at);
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
