#define _POSIX_C_SOURCE 200809L
#include <errno.h>
#include <stdint.h>
#include <elf.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <unistd.h>
#include <json-c/json.h>
#include "a64-encodings.h"

static void usage(void) {
    puts("Usage: cg-termux --source FILE --assembly FILE [--object FILE] [--cdir FILE] [--link --output ELF] [--link-arg ARG ...]");
    puts("  or: cg-termux --assemble FILE --object FILE");
    puts("  or: cg-termux --link-objects --input-object FILE... --output ELF [--link-arg ARG ...]");
    puts("The native assembler accepts the initial MOVZ/MOVK/RET A64 subset.");
    puts("Linking uses $CC (default: clang) from the current Termux environment.");
}
static char *read_file(const char *path) {
    FILE *f = fopen(path, "rb");
    if (!f) { perror(path); return NULL; }
    if (fseek(f, 0, SEEK_END) != 0) { fclose(f); return NULL; }
    long n = ftell(f);
    if (n < 0 || fseek(f, 0, SEEK_SET) != 0) { fclose(f); return NULL; }
    char *p = malloc((size_t)n + 1);
    if (!p) { fclose(f); return NULL; }
    size_t got = fread(p, 1, (size_t)n, f);
    fclose(f);
    if (got != (size_t)n) { free(p); return NULL; }
    p[n] = '\0';
    return p;
}
static void skip_space(const char **p) {
    while (**p == ' ' || **p == '\t' || **p == '\r' || **p == '\n') ++*p;
}
static int token(const char **p, const char *word) {
    size_t n = strlen(word);
    if (strncmp(*p, word, n) != 0) return 0;
    *p += n;
    return 1;
}
static int parse_return(const char *src, uint32_t *value) {
    const char *p = src;
    skip_space(&p);
    if (!token(&p, "int")) return -1;
    if (!(*p == ' ' || *p == '\t' || *p == '\n')) return -1;
    skip_space(&p);
    if (!token(&p, "main")) return -1;
    skip_space(&p);
    if (!token(&p, "(void)")) return -1;
    skip_space(&p);
    if (*p++ != '{') return -1;
    skip_space(&p);
    if (!token(&p, "return")) return -1;
    if (!(*p == ' ' || *p == '\t')) return -1;
    skip_space(&p);
    errno = 0;
    char *end = NULL;
    long long v = strtoll(p, &end, 0);
    if (errno || end == p || v < INT32_MIN || v > INT32_MAX) return -1;
    p = end; skip_space(&p);
    if (*p++ != ';') return -1;
    skip_space(&p);
    if (*p++ != '}') return -1;
    skip_space(&p);
    if (*p != '\0') return -1;
    *value = (uint32_t)(int32_t)v;
    return 0;
}
static int emit_cdir(const char *path, const char *source, uint32_t value) {
    struct json_object *root = json_object_new_object();
    struct json_object *project = json_object_new_object();
    struct json_object *target = json_object_new_object();
    struct json_object *defs = json_object_new_array();
    struct json_object *def = json_object_new_object();
    struct json_object *attrs = json_object_new_object();
    struct json_object *origin = json_object_new_object();
    if (!root || !project || !target || !defs || !def || !attrs || !origin) return -1;
    json_object_object_add(root, "schema_version", json_object_new_int(1));
    json_object_object_add(project, "name", json_object_new_string("compgen-termux-aarch64"));
    json_object_object_add(project, "language", json_object_new_string("minic"));
    json_object_object_add(root, "project", project);
    json_object_object_add(target, "os", json_object_new_string("termux"));
    json_object_object_add(target, "architecture", json_object_new_string("aarch64"));
    json_object_object_add(target, "endianness", json_object_new_string("little"));
    json_object_object_add(target, "object_format", json_object_new_string("elf64"));
    json_object_object_add(target, "abi", json_object_new_string("AAPCS64_Linux"));
    json_object_object_add(root, "target", target);
    json_object_object_add(def, "id", json_object_new_string("function.main"));
    json_object_object_add(def, "kind", json_object_new_string("function_definition"));
    json_object_object_add(attrs, "name", json_object_new_string("main"));
    json_object_object_add(attrs, "return_type", json_object_new_string("int"));
    json_object_object_add(attrs, "return_value", json_object_new_int64((int32_t)value));
    json_object_object_add(attrs, "optimization", json_object_new_string("none"));
    json_object_object_add(def, "attributes", attrs);
    json_object_object_add(origin, "file", json_object_new_string(source));
    json_object_object_add(origin, "line", json_object_new_int(1));
    json_object_object_add(origin, "column", json_object_new_int(1));
    json_object_object_add(def, "origin", origin);
    json_object_array_add(defs, def);
    json_object_object_add(root, "definitions", defs);
    FILE *f = fopen(path, "w");
    if (!f) { perror(path); json_object_put(root); return -1; }
    fputs(json_object_to_json_string_ext(root, JSON_C_TO_STRING_PRETTY), f);
    fputc('\n', f);
    int failed = ferror(f);
    if (fclose(f) != 0) failed = 1;
    json_object_put(root);
    return failed ? -1 : 0;
}
static int emit(const char *path, uint32_t v) {
    FILE *f = fopen(path, "w");
    if (!f) { perror(path); return -1; }
    unsigned lo = v & 0xffffu, hi = (v >> 16) & 0xffffu;
    fprintf(f, "// Generated by CompGen; Termux AArch64; no optimization.\n"
               ".text\n.p2align 2\n.global main\n.type main, %%function\n"
               "main:\n    movz w0, #%u\n", lo);
    if (hi) fprintf(f, "    movk w0, #%u, lsl #16\n", hi);
    fprintf(f, "    ret\n.size main, .-main\n.section .note.GNU-stack,\"\",%%progbits\n");
    return fclose(f);
}

static void put32le(unsigned char *p, uint32_t v) {
    p[0] = (unsigned char)v; p[1] = (unsigned char)(v >> 8);
    p[2] = (unsigned char)(v >> 16); p[3] = (unsigned char)(v >> 24);
}
typedef struct {
    uint32_t offset;
    const char *symbol;
    uint32_t type;
} A64Relocation;

static int emit_words_object(const char *path, const uint32_t *words, size_t word_count,
                             const A64Relocation *relocs, size_t reloc_count) {
    if (!word_count || word_count > 65536u || reloc_count > 4096u) return -1;
    size_t code_size = word_count * 4u;
    unsigned char *code = calloc(code_size, 1);
    if (!code) return -1;
    for (size_t i = 0; i < word_count; ++i) put32le(code + i * 4u, words[i]);

    size_t str_size = sizeof("\0main\0");
    for (size_t i = 0; i < reloc_count; ++i) {
        if (!relocs[i].symbol || !*relocs[i].symbol ||
            relocs[i].offset + 4u > code_size ||
            relocs[i].type != R_AARCH64_CALL26) { free(code); return -1; }
        str_size += strlen(relocs[i].symbol) + 1u;
    }
    char *strings = calloc(str_size, 1);
    if (!strings) { free(code); return -1; }
    memcpy(strings, "\0main\0", sizeof("\0main\0"));
    size_t str_cursor = sizeof("\0main\0");
    size_t sym_count = 2u + reloc_count;
    size_t sym_size = sym_count * sizeof(Elf64_Sym);
    size_t rela_size = reloc_count * sizeof(Elf64_Rela);
    static const char shstrings[] = "\0.text\0.rela.text\0.symtab\0.strtab\0.shstrtab\0";
    const size_t text_off = sizeof(Elf64_Ehdr);
    const size_t rela_off = (text_off + code_size + 7u) & ~(size_t)7u;
    const size_t sym_off = (rela_off + rela_size + 7u) & ~(size_t)7u;
    const size_t str_off = sym_off + sym_size;
    const size_t shstr_off = str_off + str_size;
    const size_t shoff = (shstr_off + sizeof(shstrings) + 7u) & ~(size_t)7u;
    const size_t total = shoff + 6u * sizeof(Elf64_Shdr);
    unsigned char *image = calloc(total, 1);
    if (!image) { free(strings); free(code); return -1; }
    memcpy(image + text_off, code, code_size);
    Elf64_Sym *syms = (Elf64_Sym *)(void *)(image + sym_off);
    syms[1].st_name = 1; syms[1].st_info = ELF64_ST_INFO(STB_GLOBAL, STT_FUNC);
    syms[1].st_other = STV_DEFAULT; syms[1].st_shndx = 1;
    syms[1].st_value = 0; syms[1].st_size = code_size;
    Elf64_Rela *rela = (Elf64_Rela *)(void *)(image + rela_off);
    for (size_t i = 0; i < reloc_count; ++i) {
        size_t sym_index = 2u + i;
        size_t name_len = strlen(relocs[i].symbol) + 1u;
        syms[sym_index].st_name = (Elf64_Word)str_cursor;
        syms[sym_index].st_info = ELF64_ST_INFO(STB_GLOBAL, STT_NOTYPE);
        syms[sym_index].st_shndx = SHN_UNDEF;
        memcpy(strings + str_cursor, relocs[i].symbol, name_len);
        str_cursor += name_len;
        rela[i].r_offset = relocs[i].offset;
        rela[i].r_info = ELF64_R_INFO(sym_index, relocs[i].type);
        rela[i].r_addend = 0;
    }
    memcpy(image + str_off, strings, str_size);
    memcpy(image + shstr_off, shstrings, sizeof(shstrings));
    Elf64_Ehdr *eh = (Elf64_Ehdr *)(void *)image;
    memcpy(eh->e_ident, ELFMAG, SELFMAG);
    eh->e_ident[EI_CLASS] = ELFCLASS64; eh->e_ident[EI_DATA] = ELFDATA2LSB;
    eh->e_ident[EI_VERSION] = EV_CURRENT; eh->e_ident[EI_OSABI] = ELFOSABI_NONE;
    eh->e_type = ET_REL; eh->e_machine = EM_AARCH64; eh->e_version = EV_CURRENT;
    eh->e_ehsize = sizeof(*eh); eh->e_shoff = shoff;
    eh->e_shentsize = sizeof(Elf64_Shdr); eh->e_shnum = 6; eh->e_shstrndx = 5;
    Elf64_Shdr *sh = (Elf64_Shdr *)(void *)(image + shoff);
    sh[1].sh_name = 1; sh[1].sh_type = SHT_PROGBITS;
    sh[1].sh_flags = SHF_ALLOC | SHF_EXECINSTR; sh[1].sh_offset = text_off;
    sh[1].sh_size = code_size; sh[1].sh_addralign = 4;
    sh[2].sh_name = 7; sh[2].sh_type = SHT_RELA; sh[2].sh_offset = rela_off;
    sh[2].sh_size = rela_size; sh[2].sh_link = 3; sh[2].sh_info = 1;
    sh[2].sh_addralign = 8; sh[2].sh_entsize = sizeof(Elf64_Rela);
    sh[3].sh_name = 18; sh[3].sh_type = SHT_SYMTAB; sh[3].sh_offset = sym_off;
    sh[3].sh_size = sym_size; sh[3].sh_link = 4; sh[3].sh_info = 1;
    sh[3].sh_addralign = 8; sh[3].sh_entsize = sizeof(Elf64_Sym);
    sh[4].sh_name = 26; sh[4].sh_type = SHT_STRTAB;
    sh[4].sh_offset = str_off; sh[4].sh_size = str_size; sh[4].sh_addralign = 1;
    sh[5].sh_name = 34; sh[5].sh_type = SHT_STRTAB;
    sh[5].sh_offset = shstr_off; sh[5].sh_size = sizeof(shstrings); sh[5].sh_addralign = 1;
    FILE *out = fopen(path, "wb");
    if (!out) { perror(path); free(image); free(strings); free(code); return -1; }
    int failed = fwrite(image, 1, total, out) != total;
    if (fclose(out) != 0) failed = 1;
    free(image); free(strings); free(code);
    return failed ? -1 : 0;
}

static int emit_object(const char *path, uint32_t value) {
    uint32_t words[3];
    const uint32_t rd = 0u;
    size_t count = 0;
    uint32_t lo = value & 0xffffu, hi = (value >> 16) & 0xffffu;
    words[count++] = CG_A64_MOVZ_W(lo, rd);
    if (hi) words[count++] = CG_A64_MOVK_W(1u, hi, rd);
    words[count++] = CG_A64_RET(30u);
    return emit_words_object(path, words, count, NULL, 0);
}

static int assemble_file(const char *assembly, const char *object) {
    char *src = read_file(assembly);
    if (!src) return -1;
    uint32_t words[65536]; size_t count = 0;
    A64Relocation relocs[4096]; size_t reloc_count = 0;
    struct { char *name; uint32_t offset; } labels[4096]; size_t label_count = 0;
    char *save = NULL;
    for (char *line = strtok_r(src, "\n", &save); line; line = strtok_r(NULL, "\n", &save)) {
        while (*line == ' ' || *line == '\t' || *line == '\r') ++line;
        size_t line_len = strlen(line);
        while (line_len && (line[line_len - 1] == ' ' || line[line_len - 1] == '\t' || line[line_len - 1] == '\r')) line[--line_len] = '\0';
        if (!*line || *line == '.' || *line == '/' || *line == '#') continue;
        if (line_len && line[line_len - 1] == ':') {
            line[line_len - 1] = '\0';
            if (!*line || label_count == 4096u) { free(src); return -1; }
            for (const char *p = line; *p; ++p) {
                if (!( (*p >= 'a' && *p <= 'z') || (*p >= 'A' && *p <= 'Z') ||
                       (*p >= '0' && *p <= '9') || *p == '_' || *p == '.' || *p == '$')) {
                    free(src); return -1;
                }
            }
            for (size_t j = 0; j < label_count; ++j) {
                if (!strcmp(labels[j].name, line)) { free(src); return -1; }
            }
            labels[label_count].name = strdup(line);
            if (!labels[label_count].name) { free(src); return -1; }
            labels[label_count].offset = (uint32_t)(count * 4u);
            ++label_count;
            continue;
        }
        char mnemonic[16] = {0}, reg[256] = {0}, imm[32] = {0}, shift[32] = {0};
        int fields = sscanf(line, "%15s %255[^,], %31[^,], %31s", mnemonic, reg, imm, shift);
        uint32_t word = 0;
        if (!strcmp(mnemonic, "bl") && fields == 2) {
            char *symbol = strdup(reg);
            size_t len = strlen(symbol ? symbol : "");
            while (len && (symbol[len - 1] == ' ' || symbol[len - 1] == '\t' || symbol[len - 1] == '\r')) symbol[--len] = '\0';
            if (!symbol || !len || reloc_count == 4096u) {
                free(symbol);
                for (size_t j = 0; j < reloc_count; ++j) free((void *)relocs[j].symbol);
                free(src);
                return -1;
            }
            relocs[reloc_count].offset = (uint32_t)(count * 4u);
            relocs[reloc_count].symbol = symbol;
            relocs[reloc_count].type = R_AARCH64_CALL26;
            ++reloc_count;
            word = 0x94000000u;
        } else if (!strcmp(mnemonic, "ret")) {
            word = CG_A64_RET(30u);
        } else if ((!strcmp(mnemonic, "movz") || !strcmp(mnemonic, "movk")) && fields >= 3 &&
                   !strcmp(reg, "w0")) {
            char *end = NULL; unsigned long v;
            if (imm[0] != '#') { free(src); return -1; }
            errno = 0; v = strtoul(imm + 1, &end, 0);
            if (errno || !end || *end || v > 65535u) { free(src); return -1; }
            if (!strcmp(mnemonic, "movz")) word = CG_A64_MOVZ_W((uint32_t)v, 0u);
            else {
                if (!strstr(line, "lsl #16") && !strstr(line, "lsl#16")) { free(src); return -1; }
                word = CG_A64_MOVK_W(1u, (uint32_t)v, 0u);
            }
        } else { fprintf(stderr, "cg-as: unsupported instruction: %s\n", line); free(src); return -1; }
        if (count == sizeof(words)/sizeof(words[0])) { free(src); return -1; }
        words[count++] = word;
    }
    free(src);
    if (!count) {
        for (size_t i = 0; i < label_count; ++i) free(labels[i].name);
        return -1;
    }
    /* Resolve local and forward BL references before writing the ELF object.
       Only genuinely external references remain in the relocation section. */
    size_t external_count = 0;
    for (size_t i = 0; i < reloc_count; ++i) {
        size_t j;
        for (j = 0; j < label_count; ++j)
            if (!strcmp(relocs[i].symbol, labels[j].name)) break;
        if (j < label_count) {
            int64_t delta = (int64_t)labels[j].offset - (int64_t)relocs[i].offset;
            if ((delta & 3) != 0 || delta < -(INT64_C(1) << 27) ||
                delta > ((INT64_C(1) << 27) - 4)) {
                for (size_t k = 0; k < reloc_count; ++k) free((void *)relocs[k].symbol);
                for (size_t k = 0; k < label_count; ++k) free(labels[k].name);
                return -1;
            }
            words[relocs[i].offset / 4u] = 0x94000000u |
                ((uint32_t)(delta / 4) & 0x03ffffffu);
            free((void *)relocs[i].symbol);
        } else {
            if (external_count != i) relocs[external_count] = relocs[i];
            ++external_count;
        }
    }
    for (size_t i = 0; i < label_count; ++i) free(labels[i].name);
    int result = emit_words_object(object, words, count, relocs, external_count);
    for (size_t i = 0; i < external_count; ++i) free((void *)relocs[i].symbol);
    return result;
}

static int link_elf(const char *compiler, const char *assembly, const char *output,
                    char **extra, int extra_count) {
    int count = 7 + extra_count;
    char **args = calloc((size_t)count + 1, sizeof(*args));
    if (!args) return -1;
    int n = 0;
    args[n++] = (char *)compiler;
    args[n++] = "-fPIE";
    args[n++] = "-pie";
    args[n++] = (char *)assembly;
    args[n++] = "-o";
    args[n++] = (char *)output;
    for (int i = 0; i < extra_count; ++i) args[n++] = extra[i];
    args[n] = NULL;
    pid_t pid = fork();
    if (pid < 0) { perror("fork"); free(args); return -1; }
    if (pid == 0) { execvp(compiler, args); perror(compiler); _exit(127); }
    int status;
    if (waitpid(pid, &status, 0) < 0) { perror("waitpid"); free(args); return -1; }
    free(args);
    return WIFEXITED(status) && WEXITSTATUS(status) == 0 ? 0 : -1;
}


static int link_object_files(const char *compiler, char **objects, int object_count,
                             const char *output, char **extra, int extra_count) {
    if (object_count < 1 || !output) return -1;
    int count = 5 + object_count + extra_count;
    char **args = calloc((size_t)count + 1u, sizeof(*args));
    if (!args) return -1;
    int n = 0;
    args[n++] = (char *)compiler;
    args[n++] = "-fPIE";
    args[n++] = "-pie";
    for (int i = 0; i < object_count; ++i) args[n++] = objects[i];
    args[n++] = "-o";
    args[n++] = (char *)output;
    for (int i = 0; i < extra_count; ++i) args[n++] = extra[i];
    args[n] = NULL;
    pid_t pid = fork();
    if (pid < 0) { perror("fork"); free(args); return -1; }
    if (pid == 0) { execvp(compiler, args); perror(compiler); _exit(127); }
    int status;
    if (waitpid(pid, &status, 0) < 0) { perror("waitpid"); free(args); return -1; }
    free(args);
    return WIFEXITED(status) && WEXITSTATUS(status) == 0 ? 0 : -1;
}

int main(int argc, char **argv) {
    const char *source = NULL, *assembly = NULL, *compiler = getenv("CC");
    const char *output = NULL, *cdir = NULL, *object = NULL, *assemble = NULL;
    char *link_args[128];
    char *input_objects[128];
    int link_argc = 0, link = 0, link_objects = 0, input_object_count = 0;
    if (!compiler || !*compiler) compiler = "clang";
    for (int i = 1; i < argc; ++i) {
        if (!strcmp(argv[i], "--help") || !strcmp(argv[i], "-h")) { usage(); return 0; }
        if (!strcmp(argv[i], "--link")) { link = 1; continue; }
        if (!strcmp(argv[i], "--link-objects")) { link_objects = 1; continue; }
        if (!strcmp(argv[i], "--input-object") && i + 1 < argc) {
            if (input_object_count == 128) return 2;
            input_objects[input_object_count++] = argv[++i]; continue;
        }
        if (!strcmp(argv[i], "--link-arg") && i + 1 < argc) {
            if (link_argc == 128) return 2;
            link_args[link_argc++] = argv[++i]; continue;
        }
        if (i + 1 < argc && (!strcmp(argv[i], "--source") ||
            !strcmp(argv[i], "--assembly") || !strcmp(argv[i], "--output") ||
            !strcmp(argv[i], "--cdir") || !strcmp(argv[i], "--object") || !strcmp(argv[i], "--assemble"))) {
            const char *key = argv[i++], *val = argv[i];
            if (!strcmp(key, "--source")) source = val;
            else if (!strcmp(key, "--assembly")) assembly = val;
            else if (!strcmp(key, "--output")) output = val;
            else if (!strcmp(key, "--cdir")) cdir = val;
            else if (!strcmp(key, "--object")) object = val;
            else assemble = val;
        } else { fprintf(stderr, "cg-termux: invalid argument %s\\n", argv[i]); return 2; }
    }
    if (assemble) {
        if (!object || source || assembly || link || link_objects) { usage(); return 2; }
        return assemble_file(assemble, object) ? 1 : 0;
    }
    if (link_objects) {
        if (!input_object_count || !output || source || assembly || link || object || cdir) { usage(); return 2; }
        if (link_object_files(compiler, input_objects, input_object_count, output, link_args, link_argc)) {
            fprintf(stderr, "cg-termux: native object link failed\n"); return 1;
        }
        printf("linked native Termux executable from %d ELF object(s): %s\n", input_object_count, output);
        return 0;
    }
    if (!source || !assembly || (link && !output)) { usage(); return 2; }
    char *text = read_file(source);
    if (!text) return 1;
    uint32_t value;
    if (parse_return(text, &value)) {
        fprintf(stderr, "%s: unsupported MiniC syntax; expected int main(void) { return signed-int-literal; }\\n", source);
        free(text); return 1;
    }
    free(text);
    if (emit(assembly, value)) return 1;
    if (object && emit_object(object, value)) { fprintf(stderr, "cg-termux: failed to write AArch64 ELF object\\n"); return 1; }
    if (cdir && emit_cdir(cdir, source, value)) {
        fprintf(stderr, "cg-termux: failed to serialize CDIR\\n"); return 1;
    }
    printf("generated Termux AArch64 assembly: %s (return value %d)\\n", assembly, (int32_t)value);
    if (object) printf("wrote AArch64 ELF relocatable object: %s\\n", object);
    if (link) {
        if (link_elf(compiler, assembly, output, link_args, link_argc)) {
            fprintf(stderr, "cg-termux: native Termux link failed\\n"); return 1;
        }
        printf("linked native Termux executable: %s\\n", output);
    }
    return 0;
}
)) {
                    free(src); return -1;
                }
            }
            for (size_t j = 0; j < label_count; ++j) {
                if (!strcmp(labels[j].name, line)) { free(src); return -1; }
            }
            labels[label_count].name = strdup(line);
            if (!labels[label_count].name) { free(src); return -1; }
            labels[label_count].offset = (uint32_t)(count * 4u);
            ++label_count;
            continue;
        }
        char mnemonic[16] = {0}, reg[256] = {0}, imm[32] = {0}, shift[32] = {0};
        int fields = sscanf(line, "%15s %255[^,], %31[^,], %31s", mnemonic, reg, imm, shift);
        uint32_t word = 0;
        if (!strcmp(mnemonic, "bl") && fields == 2) {
            char *symbol = strdup(reg);
            size_t len = strlen(symbol ? symbol : "");
            while (len && (symbol[len - 1] == ' ' || symbol[len - 1] == '\t' || symbol[len - 1] == '\r')) symbol[--len] = '\0';
            if (!symbol || !len || reloc_count == 4096u) {
                free(symbol);
                for (size_t j = 0; j < reloc_count; ++j) free((void *)relocs[j].symbol);
                free(src);
                return -1;
            }
            relocs[reloc_count].offset = (uint32_t)(count * 4u);
            relocs[reloc_count].symbol = symbol;
            relocs[reloc_count].type = R_AARCH64_CALL26;
            ++reloc_count;
            word = 0x94000000u;
        } else if (!strcmp(mnemonic, "ret")) {
            word = CG_A64_RET(30u);
        } else if ((!strcmp(mnemonic, "movz") || !strcmp(mnemonic, "movk")) && fields >= 3 &&
                   !strcmp(reg, "w0")) {
            char *end = NULL; unsigned long v;
            if (imm[0] != '#') { free(src); return -1; }
            errno = 0; v = strtoul(imm + 1, &end, 0);
            if (errno || !end || *end || v > 65535u) { free(src); return -1; }
            if (!strcmp(mnemonic, "movz")) word = CG_A64_MOVZ_W((uint32_t)v, 0u);
            else {
                if (!strstr(line, "lsl #16") && !strstr(line, "lsl#16")) { free(src); return -1; }
                word = CG_A64_MOVK_W(1u, (uint32_t)v, 0u);
            }
        } else { fprintf(stderr, "cg-as: unsupported instruction: %s\n", line); free(src); return -1; }
        if (count == sizeof(words)/sizeof(words[0])) { free(src); return -1; }
        words[count++] = word;
    }
    free(src);
    if (!count) return -1;
    int result = emit_words_object(object, words, count, relocs, reloc_count);
    for (size_t i = 0; i < reloc_count; ++i) free((void *)relocs[i].symbol);
    return result;
}

static int link_elf(const char *compiler, const char *assembly, const char *output,
                    char **extra, int extra_count) {
    int count = 7 + extra_count;
    char **args = calloc((size_t)count + 1, sizeof(*args));
    if (!args) return -1;
    int n = 0;
    args[n++] = (char *)compiler;
    args[n++] = "-fPIE";
    args[n++] = "-pie";
    args[n++] = (char *)assembly;
    args[n++] = "-o";
    args[n++] = (char *)output;
    for (int i = 0; i < extra_count; ++i) args[n++] = extra[i];
    args[n] = NULL;
    pid_t pid = fork();
    if (pid < 0) { perror("fork"); free(args); return -1; }
    if (pid == 0) { execvp(compiler, args); perror(compiler); _exit(127); }
    int status;
    if (waitpid(pid, &status, 0) < 0) { perror("waitpid"); free(args); return -1; }
    free(args);
    return WIFEXITED(status) && WEXITSTATUS(status) == 0 ? 0 : -1;
}


static int link_object_files(const char *compiler, char **objects, int object_count,
                             const char *output, char **extra, int extra_count) {
    if (object_count < 1 || !output) return -1;
    int count = 5 + object_count + extra_count;
    char **args = calloc((size_t)count + 1u, sizeof(*args));
    if (!args) return -1;
    int n = 0;
    args[n++] = (char *)compiler;
    args[n++] = "-fPIE";
    args[n++] = "-pie";
    for (int i = 0; i < object_count; ++i) args[n++] = objects[i];
    args[n++] = "-o";
    args[n++] = (char *)output;
    for (int i = 0; i < extra_count; ++i) args[n++] = extra[i];
    args[n] = NULL;
    pid_t pid = fork();
    if (pid < 0) { perror("fork"); free(args); return -1; }
    if (pid == 0) { execvp(compiler, args); perror(compiler); _exit(127); }
    int status;
    if (waitpid(pid, &status, 0) < 0) { perror("waitpid"); free(args); return -1; }
    free(args);
    return WIFEXITED(status) && WEXITSTATUS(status) == 0 ? 0 : -1;
}

int main(int argc, char **argv) {
    const char *source = NULL, *assembly = NULL, *compiler = getenv("CC");
    const char *output = NULL, *cdir = NULL, *object = NULL, *assemble = NULL;
    char *link_args[128];
    char *input_objects[128];
    int link_argc = 0, link = 0, link_objects = 0, input_object_count = 0;
    if (!compiler || !*compiler) compiler = "clang";
    for (int i = 1; i < argc; ++i) {
        if (!strcmp(argv[i], "--help") || !strcmp(argv[i], "-h")) { usage(); return 0; }
        if (!strcmp(argv[i], "--link")) { link = 1; continue; }
        if (!strcmp(argv[i], "--link-objects")) { link_objects = 1; continue; }
        if (!strcmp(argv[i], "--input-object") && i + 1 < argc) {
            if (input_object_count == 128) return 2;
            input_objects[input_object_count++] = argv[++i]; continue;
        }
        if (!strcmp(argv[i], "--link-arg") && i + 1 < argc) {
            if (link_argc == 128) return 2;
            link_args[link_argc++] = argv[++i]; continue;
        }
        if (i + 1 < argc && (!strcmp(argv[i], "--source") ||
            !strcmp(argv[i], "--assembly") || !strcmp(argv[i], "--output") ||
            !strcmp(argv[i], "--cdir") || !strcmp(argv[i], "--object") || !strcmp(argv[i], "--assemble"))) {
            const char *key = argv[i++], *val = argv[i];
            if (!strcmp(key, "--source")) source = val;
            else if (!strcmp(key, "--assembly")) assembly = val;
            else if (!strcmp(key, "--output")) output = val;
            else if (!strcmp(key, "--cdir")) cdir = val;
            else if (!strcmp(key, "--object")) object = val;
            else assemble = val;
        } else { fprintf(stderr, "cg-termux: invalid argument %s\\n", argv[i]); return 2; }
    }
    if (assemble) {
        if (!object || source || assembly || link || link_objects) { usage(); return 2; }
        return assemble_file(assemble, object) ? 1 : 0;
    }
    if (link_objects) {
        if (!input_object_count || !output || source || assembly || link || object || cdir) { usage(); return 2; }
        if (link_object_files(compiler, input_objects, input_object_count, output, link_args, link_argc)) {
            fprintf(stderr, "cg-termux: native object link failed\n"); return 1;
        }
        printf("linked native Termux executable from %d ELF object(s): %s\n", input_object_count, output);
        return 0;
    }
    if (!source || !assembly || (link && !output)) { usage(); return 2; }
    char *text = read_file(source);
    if (!text) return 1;
    uint32_t value;
    if (parse_return(text, &value)) {
        fprintf(stderr, "%s: unsupported MiniC syntax; expected int main(void) { return signed-int-literal; }\\n", source);
        free(text); return 1;
    }
    free(text);
    if (emit(assembly, value)) return 1;
    if (object && emit_object(object, value)) { fprintf(stderr, "cg-termux: failed to write AArch64 ELF object\\n"); return 1; }
    if (cdir && emit_cdir(cdir, source, value)) {
        fprintf(stderr, "cg-termux: failed to serialize CDIR\\n"); return 1;
    }
    printf("generated Termux AArch64 assembly: %s (return value %d)\\n", assembly, (int32_t)value);
    if (object) printf("wrote AArch64 ELF relocatable object: %s\\n", object);
    if (link) {
        if (link_elf(compiler, assembly, output, link_args, link_argc)) {
            fprintf(stderr, "cg-termux: native Termux link failed\\n"); return 1;
        }
        printf("linked native Termux executable: %s\\n", output);
    }
    return 0;
}
