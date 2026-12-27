#define _POSIX_C_SOURCE 200809L
#include "spec.h"
#include <stdio.h>
#include <string.h>
#include <limits.h>

static struct json_object *load_one(const char *dir, const char *name) {
    char path[PATH_MAX];
    if (snprintf(path,sizeof path,"%s/%s.json",dir,name)>=(int)sizeof path) {
        fprintf(stderr,"compgen: specification path too long\n"); return NULL;
    }
    struct json_object *o=json_object_from_file(path);
    if (!o) fprintf(stderr,"compgen: cannot parse %s: %s\n",path,json_util_get_last_err());
    return o;
}
const char *cg_string(struct json_object *o,const char *key) {
    struct json_object *v=NULL;
    return o&&json_object_object_get_ex(o,key,&v)&&json_object_is_type(v,json_type_string)?json_object_get_string(v):NULL;
}
int cg_bool(struct json_object *o,const char *key,int fallback) {
    struct json_object *v=NULL;
    return o&&json_object_object_get_ex(o,key,&v)&&json_object_is_type(v,json_type_boolean)?json_object_get_boolean(v):fallback;
}
void cg_specs_free(struct cg_specs *s) {
    struct json_object **p=(struct json_object **)s;
    for(size_t i=0;i<sizeof(*s)/sizeof(*p);i++) if(p[i]) json_object_put(p[i]);
    memset(s,0,sizeof(*s));
}
int cg_specs_load(const char *dir,struct cg_specs *s) {
    memset(s,0,sizeof(*s));
    const char *names[]={"language","grammar","semantics","compiler","target","isa","abi","debugger"};
    struct json_object **slots[]={&s->language,&s->grammar,&s->semantics,&s->compiler,&s->target,&s->isa,&s->abi,&s->debugger};
    for(size_t i=0;i<8;i++) if(!(*slots[i]=load_one(dir,names[i]))) { cg_specs_free(s); return -1; }
    const char *arch=cg_string(s->target,"architecture"),*os=cg_string(s->target,"os");
    const char *lang=cg_string(s->language,"name"),*entry=cg_string(s->abi,"entry_symbol");
    const char *reg=cg_string(s->abi,"integer_return_register");
    if(!arch||!os||!lang||!entry||!reg||!cg_string(s->language,"entry_function")) {
        fprintf(stderr,"compgen: required language, target or ABI field is missing\n"); cg_specs_free(s); return -1;
    }
    if(strcmp(arch,"x86_64")||strcmp(os,"linux")) {
        fprintf(stderr,"compgen: bootstrap supports only linux/x86_64\n"); cg_specs_free(s); return -1;
    }
    if(cg_bool(s->compiler,"optimizations_enabled",1)) {
        fprintf(stderr,"compgen: refusing optimizing compiler spec; optimizations_enabled must be false\n"); cg_specs_free(s); return -1;
    }
    if(!cg_string(s->grammar,"function")||!cg_string(s->grammar,"return_statement")||
       !cg_string(s->semantics,"evaluation_order")||!cg_string(s->isa,"return_instruction")) {
        fprintf(stderr,"compgen: incomplete grammar, semantics or ISA spec\n"); cg_specs_free(s); return -1;
    }
    return 0;
}
