#define _POSIX_C_SOURCE 200809L
#include "compgen.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <errno.h>

enum tk { Eof,Ident,Number,LParen,RParen,LBrace,RBrace,Semi,Bad };
struct token { enum tk kind; char text[128]; unsigned line; };
struct lexer { const char *p; unsigned line; struct token t; };
static void next(struct lexer *l) {
    while(*l->p&&isspace((unsigned char)*l->p)) { if(*l->p=='\n') l->line++; l->p++; }
    l->t.line=l->line; l->t.text[0]=0; char c=*l->p++;
    if(!c) { l->t.kind=Eof; return; }
    if(isalpha((unsigned char)c)||c=='_') {
        size_t n=0; l->t.text[n++]=c;
        while(isalnum((unsigned char)*l->p)||*l->p=='_') { if(n+1<sizeof l->t.text) l->t.text[n++]=*l->p; l->p++; }
        l->t.text[n]=0; l->t.kind=Ident; return;
    }
    if(isdigit((unsigned char)c)) {
        size_t n=0; l->t.text[n++]=c;
        while(isdigit((unsigned char)*l->p)) { if(n+1<sizeof l->t.text) l->t.text[n++]=*l->p; l->p++; }
        l->t.text[n]=0; l->t.kind=Number; return;
    }
    switch(c) { case '(':l->t.kind=LParen;break; case ')':l->t.kind=RParen;break; case '{':l->t.kind=LBrace;break; case '}':l->t.kind=RBrace;break; case ';':l->t.kind=Semi;break; default:l->t.kind=Bad; }
}
static int take(struct lexer *l,enum tk k,const char *expected) {
    if(l->t.kind!=k) { fprintf(stderr,"compiler:%u: expected %s, got '%s'\n",l->t.line,expected,l->t.text); return -1; }
    if(k!=Eof) next(l);
    return 0;
}
int cg_compile_file(const struct cg_specs *s,const char *input,const char *output) {
    FILE *in=fopen(input,"rb"); if(!in) { perror(input); return -1; }
    if(fseek(in,0,SEEK_END)) { fclose(in); return -1; }
    long n=ftell(in); if(n<0) { fclose(in); return -1; } rewind(in);
    char *src=calloc((size_t)n+1,1); if(!src) { fclose(in); return -1; }
    if(fread(src,1,(size_t)n,in)!=(size_t)n) { perror("read"); free(src); fclose(in); return -1; }
    fclose(in);
    struct lexer l={.p=src,.line=1}; next(&l);
    const char *type=cg_string(s->language,"function_return_type");
    const char *entry=cg_string(s->language,"entry_function");
    const char *ret=cg_string(s->language,"return_keyword");
    if(!type||!entry||!ret) { free(src); return -1; }
    if(l.t.kind!=Ident||strcmp(l.t.text,type)) { fprintf(stderr,"compiler:%u: expected return type %s\n",l.t.line,type); free(src); return -1; } next(&l);
    if(l.t.kind!=Ident||strcmp(l.t.text,entry)) { fprintf(stderr,"compiler:%u: expected entry function %s\n",l.t.line,entry); free(src); return -1; } next(&l);
    if(take(&l,LParen,"'('")||take(&l,RParen,"')'")||take(&l,LBrace,"'{'")) { free(src); return -1; }
    if(l.t.kind!=Ident||strcmp(l.t.text,ret)) { fprintf(stderr,"compiler:%u: expected return statement\n",l.t.line); free(src); return -1; } next(&l);
    if(l.t.kind!=Number) { fprintf(stderr,"compiler:%u: expected integer literal (expressions not yet supported)\n",l.t.line); free(src); return -1; }
    errno=0; char *end=NULL; unsigned long long value=strtoull(l.t.text,&end,10);
    if(errno||!end||*end||value>2147483647ULL) { fprintf(stderr,"compiler:%u: literal outside signed 32-bit range\n",l.t.line); free(src); return -1; } next(&l);
    if(take(&l,Semi,"';'")||take(&l,RBrace,"'}'")||take(&l,Eof,"end of file")) { free(src); return -1; }
    FILE *out=fopen(output,"w"); if(!out) { perror(output); free(src); return -1; }
    const char *symbol=cg_string(s->abi,"entry_symbol"),*reg=cg_string(s->abi,"integer_return_register");
    const char *retins=cg_string(s->isa,"return_instruction");
    fprintf(out,".text\n.globl %s\n.type %s, @function\n%s:\n    mov $%llu, %s\n    %s\n.size %s, .-%s\n.section .note.GNU-stack,\"\",@progbits\n",
        symbol,symbol,symbol,value,reg,retins,symbol,symbol);
    int failed=ferror(out); if(fclose(out)) failed=1; free(src);
    if(failed) { fprintf(stderr,"compgen: output write failed\n"); return -1; }
    printf("compiled %s -> %s (non-optimizing)\n",input,output); return 0;
}
