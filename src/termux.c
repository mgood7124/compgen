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
typedef struct {
    const char *name;
    size_t offset;
    size_t size;
    unsigned char binding;
} DataSymbol;
typedef struct {
    const char *name;
    size_t offset;
    size_t size;
    unsigned char binding;
    unsigned char type;
} TextSymbol;

static int is_power_of_two(size_t value) {
    return value && (value & (value - 1u)) == 0;
}

static int checked_add(size_t a, size_t b, size_t *out) {
    if (a > SIZE_MAX - b) return -1;
    *out = a + b;
    return 0;
}

static int checked_align(size_t value, size_t alignment, size_t *out) {
    size_t extra;
    if (!is_power_of_two(alignment)) return -1;
    extra = alignment - 1u;
    if (value > SIZE_MAX - extra) return -1;
    *out = (value + extra) & ~extra;
    return 0;
}

static int emit_words_object(const char *path, const uint32_t *words, size_t word_count,
                             const A64Relocation *relocs, size_t reloc_count,
                             const TextSymbol *text_syms, size_t text_sym_count,
                             const uint8_t *data, size_t data_size, size_t data_align,
                             const DataSymbol *data_syms, size_t data_sym_count,
                             size_t bss_size, size_t bss_align,
                             const DataSymbol *bss_syms, size_t bss_sym_count)
{
    if (!word_count || word_count > 65536u || reloc_count > 4096u ||
        text_sym_count > 4096u || data_sym_count > 4096u ||
        bss_sym_count > 4096u || (data_size && !data) ||
        (text_sym_count && !text_syms) || (data_sym_count && !data_syms) ||
        (bss_sym_count && !bss_syms)) return -1;
    size_t da = data_align ? data_align : 1u;
    size_t ba = bss_align ? bss_align : 1u;
    if (!is_power_of_two(da) || !is_power_of_two(ba)) return -1;
    size_t code_size = word_count * 4u;
    unsigned char *code = calloc(code_size, 1);
    if (!code) return -1;
    for (size_t i = 0; i < word_count; ++i) put32le(code + i * 4u, words[i]);

    size_t str_size = 1; /* leading null for STN_UNDEF */
    for (size_t i = 0; i < text_sym_count; ++i) {
        if (!text_syms[i].name || !*text_syms[i].name ||
            text_syms[i].offset > code_size || text_syms[i].size > code_size - text_syms[i].offset ||
            (text_syms[i].binding != STB_LOCAL && text_syms[i].binding != STB_GLOBAL) ||
            text_syms[i].type > STT_FUNC ||
            checked_add(str_size, strlen(text_syms[i].name) + 1u, &str_size)) { free(code); return -1; }
    }
    for (size_t i = 0; i < data_sym_count; ++i) {
        if (!data_syms[i].name || !*data_syms[i].name ||
            data_syms[i].offset > data_size || data_syms[i].size > data_size - data_syms[i].offset ||
            checked_add(str_size, strlen(data_syms[i].name) + 1u, &str_size)) { free(code); return -1; }
    }
    for (size_t i = 0; i < bss_sym_count; ++i) {
        if (!bss_syms[i].name || !*bss_syms[i].name ||
            bss_syms[i].offset > bss_size || bss_syms[i].size > bss_size - bss_syms[i].offset ||
            checked_add(str_size, strlen(bss_syms[i].name) + 1u, &str_size)) { free(code); return -1; }
    }
    for (size_t i = 0; i < reloc_count; ++i) {
        if (!relocs[i].symbol || !*relocs[i].symbol ||
            relocs[i].offset > code_size || code_size - relocs[i].offset < 4u ||
            relocs[i].type != R_AARCH64_CALL26 ||
            (str_size > UINT32_MAX)) { free(code); return -1; }
        if (checked_add(str_size, strlen(relocs[i].symbol) + 1u, &str_size)) { free(code); return -1; }
    }
    char *strings = calloc(str_size, 1);
    if (!strings) { free(code); return -1; }
    size_t str_cursor = 1; /* skip leading null */

    size_t text_off = sizeof(Elf64_Ehdr), rela_size, rela_off, data_off, bss_off;
    size_t sym_off, sym_count, sym_size, str_off, shstr_off, shoff, total, cursor;
    static const char shstrings[] = "\0.text\0.rela.text\0.data\0.bss\0.symtab\0.strtab\0.shstrtab\0";
    if (reloc_count > SIZE_MAX / sizeof(Elf64_Rela)) { free(strings); free(code); return -1; }
    rela_size = reloc_count * sizeof(Elf64_Rela);
    if (checked_add(text_off, code_size, &cursor) || checked_align(cursor, 8u, &rela_off) ||
        checked_add(rela_off, rela_size, &cursor) || checked_align(cursor, da, &data_off) ||
        checked_add(data_off, data_size, &cursor) || checked_align(cursor, ba, &bss_off) ||
        checked_add(bss_off, bss_size, &cursor) || checked_align(cursor, 8u, &sym_off) ||
        text_sym_count > SIZE_MAX - data_sym_count ||
        text_sym_count + data_sym_count > SIZE_MAX - bss_sym_count - reloc_count - 1u) {
        free(strings); free(code); return -1;
    }
    sym_count = 1u + text_sym_count + data_sym_count + bss_sym_count + reloc_count;
    if (sym_count > SIZE_MAX / sizeof(Elf64_Sym)) { free(strings); free(code); return -1; }
    sym_size = sym_count * sizeof(Elf64_Sym);
    if (str_size > UINT32_MAX || checked_add(sym_off, sym_size, &str_off) || checked_add(str_off, str_size, &shstr_off) ||
        checked_add(shstr_off, sizeof(shstrings), &cursor) || checked_align(cursor, 8u, &shoff) ||
        checked_add(shoff, 8u * sizeof(Elf64_Shdr), &total)) {
        free(strings); free(code); return -1;
    }
    unsigned char *image = calloc(total, 1);
    if (!image) { free(strings); free(code); return -1; }
    memcpy(image + text_off, code, code_size);
    if (data && data_size) memcpy(image + data_off, data, data_size);
    memcpy(image + shstr_off, shstrings, sizeof(shstrings));
    Elf64_Ehdr *eh = (Elf64_Ehdr *)(void *)image;
    memcpy(eh->e_ident, ELFMAG, SELFMAG);
    eh->e_ident[EI_CLASS] = ELFCLASS64; eh->e_ident[EI_DATA] = ELFDATA2LSB;
    eh->e_ident[EI_VERSION] = EV_CURRENT; eh->e_ident[EI_OSABI] = ELFOSABI_NONE;
    eh->e_type = ET_REL; eh->e_machine = EM_AARCH64; eh->e_version = EV_CURRENT;
    eh->e_ehsize = sizeof(*eh); eh->e_shoff = shoff;
    eh->e_shentsize = sizeof(Elf64_Shdr); eh->e_shnum = 8; eh->e_shstrndx = 7;
    Elf64_Shdr *sh = (Elf64_Shdr *)(void *)(image + shoff);
    sh[1].sh_name = 1;  sh[1].sh_type = SHT_PROGBITS;
    sh[1].sh_flags = SHF_ALLOC | SHF_EXECINSTR; sh[1].sh_offset = text_off;
    sh[1].sh_size = code_size; sh[1].sh_addralign = 4;
    sh[2].sh_name = 7;  sh[2].sh_type = SHT_RELA;
    sh[2].sh_offset = rela_off; sh[2].sh_size = rela_size;
    sh[2].sh_link = 5; sh[2].sh_info = 1;
    sh[2].sh_addralign = 8; sh[2].sh_entsize = sizeof(Elf64_Rela);
    sh[3].sh_name = 18; sh[3].sh_type = SHT_PROGBITS;
    sh[3].sh_flags = SHF_ALLOC | SHF_WRITE; sh[3].sh_offset = data_off;
    sh[3].sh_size = data_size; sh[3].sh_addralign = da;
    sh[4].sh_name = 24; sh[4].sh_type = SHT_NOBITS;
    sh[4].sh_flags = SHF_ALLOC | SHF_WRITE; sh[4].sh_offset = bss_off;
    sh[4].sh_size = bss_size; sh[4].sh_addralign = ba;
    sh[5].sh_name = 29; sh[5].sh_type = SHT_SYMTAB;
    sh[5].sh_offset = sym_off; sh[5].sh_size = sym_size;
    size_t first_global = 1u;
    for (size_t i = 0; i < text_sym_count; ++i)
        if (text_syms[i].binding == STB_LOCAL) ++first_global;
    for (size_t i = 0; i < data_sym_count; ++i)
        if (data_syms[i].binding == STB_LOCAL) ++first_global;
    for (size_t i = 0; i < bss_sym_count; ++i)
        if (bss_syms[i].binding == STB_LOCAL) ++first_global;
    sh[5].sh_link = 6; sh[5].sh_info = first_global;
    sh[5].sh_addralign = 8; sh[5].sh_entsize = sizeof(Elf64_Sym);
    sh[6].sh_name = 37; sh[6].sh_type = SHT_STRTAB;
    sh[6].sh_offset = str_off; sh[6].sh_size = str_size; sh[6].sh_addralign = 1;
    sh[7].sh_name = 45; sh[7].sh_type = SHT_STRTAB;
    sh[7].sh_offset = shstr_off; sh[7].sh_size = sizeof(shstrings); sh[7].sh_addralign = 1;
    Elf64_Sym *syms = (Elf64_Sym *)(void *)(image + sym_off);
    syms[0].st_shndx = SHN_UNDEF;
    size_t sym_idx = 1;
    for (size_t i = 0; i < text_sym_count; ++i) {
        size_t name_len = strlen(text_syms[i].name) + 1u;
        syms[sym_idx].st_name = (Elf64_Word)str_cursor;
        syms[sym_idx].st_info = ELF64_ST_INFO(text_syms[i].binding, text_syms[i].type);
        syms[sym_idx].st_other = STV_DEFAULT;
        syms[sym_idx].st_shndx = 1;
        syms[sym_idx].st_value = (Elf64_Addr)text_syms[i].offset;
        syms[sym_idx].st_size = (Elf64_Xword)text_syms[i].size;
        memcpy(strings + str_cursor, text_syms[i].name, name_len);
        str_cursor += name_len;
        ++sym_idx;
    }
    for (size_t i = 0; i < data_sym_count; ++i) {
        size_t name_len = strlen(data_syms[i].name) + 1u;
        syms[sym_idx].st_name = (Elf64_Word)str_cursor;
        syms[sym_idx].st_info = ELF64_ST_INFO(data_syms[i].binding, STT_OBJECT);
        syms[sym_idx].st_other = STV_DEFAULT;
        syms[sym_idx].st_shndx = 3;
        syms[sym_idx].st_value = (Elf64_Addr)data_syms[i].offset;
        syms[sym_idx].st_size = (Elf64_Xword)data_syms[i].size;
        memcpy(strings + str_cursor, data_syms[i].name, name_len);
        str_cursor += name_len;
        ++sym_idx;
    }
    for (size_t i = 0; i < bss_sym_count; ++i) {
        size_t name_len = strlen(bss_syms[i].name) + 1u;
        syms[sym_idx].st_name = (Elf64_Word)str_cursor;
        syms[sym_idx].st_info = ELF64_ST_INFO(bss_syms[i].binding, STT_OBJECT);
        syms[sym_idx].st_other = STV_DEFAULT;
        syms[sym_idx].st_shndx = 4;
        syms[sym_idx].st_value = (Elf64_Addr)bss_syms[i].offset;
        syms[sym_idx].st_size = (Elf64_Xword)bss_syms[i].size;
        memcpy(strings + str_cursor, bss_syms[i].name, name_len);
        str_cursor += name_len;
        ++sym_idx;
    }
    Elf64_Rela *rela = (Elf64_Rela *)(void *)(image + rela_off);
    for (size_t i = 0; i < reloc_count; ++i) {
        size_t sym_index = sym_idx++;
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
    size_t code_size = count * 4u;
    TextSymbol ts = { "main", 0, code_size, STB_GLOBAL, STT_FUNC };
    return emit_words_object(path, words, count, NULL, 0, &ts, 1, NULL, 0, 1, NULL, 0, 0, 1, NULL, 0);
}

static int assemble_file(const char *assembly, const char *object) {
    char *src = read_file(assembly);
    if (!src) return -1;
    uint32_t words[65536]; size_t count = 0;
    uint8_t data[65536]; size_t data_size = 0, data_align = 1;
    size_t bss_size = 0, bss_align = 1;
    DataSymbol data_syms[4096], bss_syms[4096];
    size_t data_sym_count = 0, bss_sym_count = 0;
    int section = 0; /* 0=.text, 1=.data, 2=.bss */
    A64Relocation relocs[4096]; size_t reloc_count = 0;
    struct { char *name; uint32_t offset; } labels[4096]; size_t label_count = 0;
    char *global_names[4096]; size_t global_count = 0;
    TextSymbol text_syms[4096]; size_t text_sym_count = 0;
    char *save = NULL;
    for (char *line = strtok_r(src, "\n", &save); line; line = strtok_r(NULL, "\n", &save)) {
        while (*line == ' ' || *line == '\t' || *line == '\r') ++line;
        size_t line_len = strlen(line);
        while (line_len && (line[line_len - 1] == ' ' || line[line_len - 1] == '\t' || line[line_len - 1] == '\r')) line[--line_len] = '\0';
        if (!*line || *line == '/' || *line == '#') continue;
        if (!strncmp(line, ".global ", 8) || !strncmp(line, ".globl ", 7)) {
            char *name = line + (line[1] == 'g' && line[2] == 'l' && line[3] == 'o' && line[4] == 'b' && line[5] == 'a' ? 8 : 7);
            while (*name == ' ' || *name == '\t') ++name;
            size_t n = strlen(name);
            while (n && (name[n-1] == ' ' || name[n-1] == '\t' || name[n-1] == '\r')) name[--n] = '\0';
            if (!n || global_count == 4096u) { free(src); return -1; }
            global_names[global_count] = strdup(name);
            if (!global_names[global_count]) { free(src); return -1; }
            ++global_count;
            continue;
        }
        if (!strcmp(line, ".text")) { section = 0; continue; }
        if (!strcmp(line, ".data") || !strcmp(line, ".section .data")) { section = 1; continue; }
        if (!strcmp(line, ".bss") || !strcmp(line, ".section .bss")) { section = 2; continue; }
        if (!strncmp(line, ".section ", 9)) { free(src); return -1; }
        if (!strncmp(line, ".balign ", 8) || !strncmp(line, ".p2align ", 9)) {
            int power = line[1] == 'p';
            char *end = NULL; unsigned long v = strtoul(line + (power ? 9 : 8), &end, 0);
            if (!end || *end || v > 16u || (power && v > 16u)) { free(src); return -1; }
            size_t alignment = power ? ((size_t)1u << v) : (size_t)v;
            if (!is_power_of_two(alignment)) { free(src); return -1; }
            size_t *used = section == 1 ? &data_size : section == 2 ? &bss_size : NULL;
            if (used) { size_t next; if (checked_align(*used, alignment, &next) || next > 65536u) { free(src); return -1; } *used = next; }
            if (section == 1 && alignment > data_align) data_align = alignment;
            if (section == 2 && alignment > bss_align) bss_align = alignment;
            continue;
        }
        if (!strncmp(line, ".byte ", 6) || !strncmp(line, ".word ", 6) ||
            !strncmp(line, ".zero ", 6) || !strncmp(line, ".space ", 7)) {
            if (section == 0) { free(src); return -1; }
            int is_byte = line[1] == 'b';
            int is_zero = line[1] == 'z' || line[1] == 's';
            const char *p = line + (is_byte || line[1] == 'w' ? 6 : line[1] == 'z' ? 6 : 7);
            if (is_zero) {
                char *end = NULL; unsigned long n = strtoul(p, &end, 0);
                if (!end || *end || n > 65536u) { free(src); return -1; }
                size_t *used = section == 1 ? &data_size : &bss_size;
                if (n > 65536u - *used) { free(src); return -1; }
                if (section == 1) memset(data + data_size, 0, n);
                *used += n;
            } else {
                for (;;) {
                    while (*p == ' ' || *p == '\\t') ++p;
                    char *end = NULL; errno = 0; long v = strtol(p, &end, 0);
                    long min = is_byte ? -128 : INT32_MIN, max = is_byte ? 255 : UINT32_MAX;
                    if (errno || end == p || v < min || (v >= 0 && (unsigned long)v > (unsigned long)max)) { free(src); return -1; }
                    size_t width = is_byte ? 1u : 4u;
                    size_t *used = section == 1 ? &data_size : &bss_size;
                    if (section == 2 || width > 65536u - *used) { free(src); return -1; }
                    if (is_byte) data[data_size++] = (uint8_t)v;
                    else { put32le(data + data_size, (uint32_t)v); data_size += 4u; }
                    p = end; while (*p == ' ' || *p == '\\t') ++p;
                    if (!*p) break;
                    if (*p++ != ',') { free(src); return -1; }
                }
            }
            continue;
        }
        if (*line == '.') continue;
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
            if (section != 0) {
                DataSymbol *list = section == 1 ? data_syms : bss_syms;
                size_t *n = section == 1 ? &data_sym_count : &bss_sym_count;
                if (*n == 4096u) { free(src); return -1; }
                list[*n].name = strdup(line);
                if (!list[*n].name) { free(src); return -1; }
                list[*n].offset = section == 1 ? data_size : bss_size;
                list[*n].size = 0; list[*n].binding = STB_LOCAL; ++*n;
                continue;
            }
            labels[label_count].name = strdup(line);
            if (!labels[label_count].name) { free(src); return -1; }
            labels[label_count].offset = (uint32_t)(count * 4u);
            ++label_count;
            /* Binding is assigned after parsing so .global/.globl works
               regardless of whether it appears before or after the label. */
            if (text_sym_count == 4096u) { free(src); return -1; }
            text_syms[text_sym_count].name = labels[label_count - 1].name;
            text_syms[text_sym_count].offset = labels[label_count - 1].offset;
            text_syms[text_sym_count].size = 0;
            text_syms[text_sym_count].binding = STB_LOCAL;
            text_syms[text_sym_count].type = STT_NOTYPE;
            ++text_sym_count;
            continue;
        }
        if (section != 0) { free(src); return -1; }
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
    /* Apply exports after parsing: assembler directives are not required to
       precede their labels. Reject misspelled/undefined export names. */
    for (size_t g = 0; g < global_count; ++g) {
        size_t i;
        for (i = 0; i < text_sym_count; ++i)
            if (!strcmp(global_names[g], text_syms[i].name)) break;
        if (i == text_sym_count) {
            int found_data = 0;
            for (size_t j = 0; j < data_sym_count; ++j)
                if (!strcmp(global_names[g], data_syms[j].name)) found_data = 1;
            for (size_t j = 0; j < bss_sym_count; ++j)
                if (!strcmp(global_names[g], bss_syms[j].name)) found_data = 1;
            if (found_data) {
                for (size_t j = 0; j < data_sym_count; ++j)
                    if (!strcmp(global_names[g], data_syms[j].name)) data_syms[j].binding = STB_GLOBAL;
                for (size_t j = 0; j < bss_sym_count; ++j)
                    if (!strcmp(global_names[g], bss_syms[j].name)) bss_syms[j].binding = STB_GLOBAL;
                continue;
            }
            fprintf(stderr, "cg-as: exported symbol has no label: %s\\n", global_names[g]);
            for (size_t k = 0; k < reloc_count; ++k) free((void *)relocs[k].symbol);
            for (size_t k = 0; k < label_count; ++k) free(labels[k].name);
            for (size_t k = 0; k < global_count; ++k) free(global_names[k]);
            return -1;
        }
        text_syms[i].binding = STB_GLOBAL;
        text_syms[i].type = STT_FUNC;
    }
    /* Reject duplicate export declarations rather than silently emitting them. */
    for (size_t g = 0; g < global_count; ++g)
        for (size_t h = 0; h < g; ++h)
            if (!strcmp(global_names[g], global_names[h])) {
                fprintf(stderr, "cg-as: duplicate export declaration: %s\\n", global_names[g]);
                for (size_t k = 0; k < reloc_count; ++k) free((void *)relocs[k].symbol);
                for (size_t k = 0; k < label_count; ++k) free(labels[k].name);
                for (size_t k = 0; k < global_count; ++k) free(global_names[k]);
                return -1;
            }
    /* Infer object sizes from the next label in each section, or section end. */
    for (size_t i = 0; i < data_sym_count; ++i) {
        size_t end = data_size;
        for (size_t j = 0; j < data_sym_count; ++j)
            if (data_syms[j].offset > data_syms[i].offset && data_syms[j].offset < end) end = data_syms[j].offset;
        data_syms[i].size = end - data_syms[i].offset;
    }
    for (size_t i = 0; i < bss_sym_count; ++i) {
        size_t end = bss_size;
        for (size_t j = 0; j < bss_sym_count; ++j)
            if (bss_syms[j].offset > bss_syms[i].offset && bss_syms[j].offset < end) end = bss_syms[j].offset;
        bss_syms[i].size = end - bss_syms[i].offset;
    }
    /* ELF requires all local symbols to precede global/weak symbols. */
    size_t local_count = 0;
    for (size_t i = 0; i < text_sym_count; ++i)
        if (text_syms[i].binding == STB_LOCAL) ++local_count;
    TextSymbol ordered_syms[4096];
    DataSymbol ordered_data[4096], ordered_bss[4096];
    size_t data_local = 0, bss_local = 0;
    for (size_t i = 0; i < data_sym_count; ++i) if (data_syms[i].binding == STB_LOCAL) ++data_local;
    for (size_t i = 0; i < bss_sym_count; ++i) if (bss_syms[i].binding == STB_LOCAL) ++bss_local;
    size_t dl = 0, dg = data_local, bl = 0, bg = bss_local;
    for (size_t i = 0; i < data_sym_count; ++i) ordered_data[data_syms[i].binding == STB_LOCAL ? dl++ : dg++] = data_syms[i];
    for (size_t i = 0; i < bss_sym_count; ++i) ordered_bss[bss_syms[i].binding == STB_LOCAL ? bl++ : bg++] = bss_syms[i];
    size_t local_at = 0, global_at = local_count;
    for (size_t i = 0; i < text_sym_count; ++i) {
        if (text_syms[i].binding == STB_LOCAL) ordered_syms[local_at++] = text_syms[i];
        else ordered_syms[global_at++] = text_syms[i];
    }
    int result = emit_words_object(object, words, count, relocs, external_count,
                                   ordered_syms, text_sym_count,
                                   data, data_size, data_align, ordered_data, data_sym_count,
                                   bss_size, bss_align, ordered_bss, bss_sym_count);
    for (size_t i = 0; i < label_count; ++i) free(labels[i].name);
    for (size_t i = 0; i < global_count; ++i) free(global_names[i]);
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
