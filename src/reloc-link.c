#define _POSIX_C_SOURCE 200809L
#include <elf.h>
#include <errno.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int range_ok(size_t size, uint64_t off, uint64_t len) {
    return off <= size && len <= size - (size_t)off;
}
static uint32_t get32(const unsigned char *p) {
    return (uint32_t)p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24;
}
static void put32(unsigned char *p, uint32_t v) {
    p[0]=(unsigned char)v; p[1]=(unsigned char)(v>>8);
    p[2]=(unsigned char)(v>>16); p[3]=(unsigned char)(v>>24);
}
static int fail(const char *s) { fprintf(stderr, "cg-ld-reloc: %s\n", s); return 1; }

int main(int argc, char **argv) {
    if (argc != 3) {
        fprintf(stderr, "usage: cg-ld-reloc INPUT.o OUTPUT.o\n");
        return 2;
    }
    FILE *in=fopen(argv[1],"rb");
    if(!in){perror(argv[1]);return 1;}
    if(fseek(in,0,SEEK_END)){fclose(in);return fail("cannot seek input");}
    long ln=ftell(in);
    if(ln<(long)sizeof(Elf64_Ehdr)||fseek(in,0,SEEK_SET)){fclose(in);return fail("invalid input size");}
    size_t size=(size_t)ln;
    unsigned char *b=malloc(size);
    if(!b){fclose(in);return fail("out of memory");}
    if(fread(b,1,size,in)!=size){fclose(in);free(b);return fail("cannot read input");}
    fclose(in);
    Elf64_Ehdr *eh=(Elf64_Ehdr *)b;
    if(memcmp(eh->e_ident,ELFMAG,SELFMAG)||eh->e_ident[EI_CLASS]!=ELFCLASS64||
       eh->e_ident[EI_DATA]!=ELFDATA2LSB||eh->e_machine!=EM_AARCH64||eh->e_type!=ET_REL||
       eh->e_shentsize!=sizeof(Elf64_Shdr)||!eh->e_shnum||
       !range_ok(size,eh->e_shoff,(uint64_t)eh->e_shnum*sizeof(Elf64_Shdr))) {
        free(b);return fail("expected a valid little-endian AArch64 ELF64 relocatable object");
    }
    Elf64_Shdr *sh=(Elf64_Shdr *)(b+eh->e_shoff);
    if(eh->e_shstrndx>=eh->e_shnum){free(b);return fail("invalid section-name table");}
    Elf64_Shdr *text=NULL,*symsec=NULL,*strsec=NULL,*relsec=NULL;
    for(unsigned i=0;i<eh->e_shnum;i++){
        if(sh[i].sh_type==SHT_PROGBITS && sh[i].sh_flags&SHF_EXECINSTR) text=&sh[i];
        if(sh[i].sh_type==SHT_SYMTAB) symsec=&sh[i];
        if(sh[i].sh_type==SHT_RELA && sh[i].sh_info<eh->e_shnum && sh[sh[i].sh_info].sh_flags&SHF_EXECINSTR) relsec=&sh[i];
    }
    if(!text||!symsec||symsec->sh_link>=eh->e_shnum||symsec->sh_entsize!=sizeof(Elf64_Sym)||
       !range_ok(size,text->sh_offset,text->sh_size)||!range_ok(size,symsec->sh_offset,symsec->sh_size)) {
        free(b);return fail("object lacks supported executable section or symbol table");
    }
    strsec=&sh[symsec->sh_link];
    if(!range_ok(size,strsec->sh_offset,strsec->sh_size)||symsec->sh_size%symsec->sh_entsize) {
        free(b);return fail("invalid symbol string table");
    }
    Elf64_Sym *syms=(Elf64_Sym *)(b+symsec->sh_offset);
    const char *strings=(const char *)(b+strsec->sh_offset);
    size_t nsyms=symsec->sh_size/sizeof(*syms), applied=0, unresolved=0;
    if(relsec){
        if(relsec->sh_entsize!=sizeof(Elf64_Rela)||relsec->sh_link>=eh->e_shnum||
           !range_ok(size,relsec->sh_offset,relsec->sh_size)||relsec->sh_size%sizeof(Elf64_Rela)){
            free(b);return fail("invalid RELA section");
        }
        Elf64_Rela *rs=(Elf64_Rela *)(b+relsec->sh_offset);
        size_t nr=relsec->sh_size/sizeof(*rs);
        for(size_t i=0;i<nr;i++){
            uint32_t type=(uint32_t)ELF64_R_TYPE(rs[i].r_info);
            size_t si=(size_t)ELF64_R_SYM(rs[i].r_info);
            if(type==R_AARCH64_NONE)continue;
            if(type!=R_AARCH64_CALL26||si>=nsyms||rs[i].r_offset+4>text->sh_size){
                free(b);return fail("unsupported or malformed relocation");
            }
            Elf64_Sym *sym=&syms[si];
            if(sym->st_shndx==SHN_UNDEF){unresolved++;continue;}
            if(sym->st_shndx>=eh->e_shnum||sym->st_shndx!=relsec->sh_info){
                free(b);return fail("CALL26 target is not defined in the relocated section");
            }
            int64_t delta=(int64_t)sym->st_value+rs[i].r_addend-(int64_t)rs[i].r_offset;
            if((delta&3)||delta<-(1LL<<27)||delta>((1LL<<27)-4)){
                free(b);return fail("CALL26 target is unaligned or out of range");
            }
            unsigned char *site=b+text->sh_offset+rs[i].r_offset;
            uint32_t insn=get32(site);
            if((insn&0xfc000000u)!=0x94000000u){free(b);return fail("CALL26 site is not a BL instruction");}
            put32(site,(insn&0xfc000000u)|((uint32_t)(delta>>2)&0x03ffffffu));
            rs[i].r_info=ELF64_R_INFO(0,R_AARCH64_NONE);
            rs[i].r_addend=0;
            applied++;
        }
    }
    FILE *out=fopen(argv[2],"wb");
    if(!out){perror(argv[2]);free(b);return 1;}
    int bad=fwrite(b,1,size,out)!=size||fclose(out)!=0;
    free(b);
    if(bad)return fail("cannot write output");
    printf("relocated %zu CALL26 reference(s); retained %zu unresolved reference(s)\n",applied,unresolved);
    return 0;
}
