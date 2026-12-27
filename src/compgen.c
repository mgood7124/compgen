#include "compgen.h"
#include <stdio.h>
#include <string.h>
static void usage(void) {
    puts("Usage:\n  compgen --spec-dir DIR --check\n  compgen --spec-dir DIR --source FILE --output FILE");
}
int main(int argc,char **argv) {
    const char *dir="specs",*source=NULL,*output=NULL; int check=0;
    for(int i=1;i<argc;i++) {
        if(!strcmp(argv[i],"--help")||!strcmp(argv[i],"-h")) { usage(); return 0; }
        if(!strcmp(argv[i],"--check")) { check=1; continue; }
        if((!strcmp(argv[i],"--spec-dir")||!strcmp(argv[i],"--source")||!strcmp(argv[i],"--output"))&&i+1<argc) {
            const char *k=argv[i++],*v=argv[i];
            if(!strcmp(k,"--spec-dir")) dir=v; else if(!strcmp(k,"--source")) source=v; else output=v;
        } else { fprintf(stderr,"compgen: unknown/incomplete argument %s\n",argv[i]); usage(); return 2; }
    }
    struct cg_specs s;
    if(cg_specs_load(dir,&s)) return 1;
    if(check) {
        printf("valid specs: %s / %s-%s; optimizations disabled\n",cg_string(s.language,"name"),cg_string(s.target,"os"),cg_string(s.target,"architecture"));
        cg_specs_free(&s); return 0;
    }
    if(!source||!output) { usage(); cg_specs_free(&s); return 2; }
    int rc=cg_compile_file(&s,source,output); cg_specs_free(&s); return rc?1:0;
}
