#ifndef COMPGEN_SPEC_H
#define COMPGEN_SPEC_H
#include <json-c/json.h>
struct cg_specs {
    struct json_object *language, *grammar, *semantics, *compiler;
    struct json_object *target, *isa, *abi, *debugger;
};
int cg_specs_load(const char *dir, struct cg_specs *s);
void cg_specs_free(struct cg_specs *s);
const char *cg_string(struct json_object *obj, const char *key);
int cg_bool(struct json_object *obj, const char *key, int fallback);
#endif
