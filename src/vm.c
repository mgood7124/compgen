#include <inttypes.h>
#include <limits.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include "vm-spec.h"
#define STACK_CAP 256
struct vm { int32_t stack[STACK_CAP], locals[256]; size_t sp, pc, size; const uint8_t *code; };
static const struct cgvm_instruction *decode(uint8_t op) {
    for (size_t i=0;i<CGVM_INSTRUCTION_COUNT;i++) if(cgvm_instructions[i].opcode==op) return &cgvm_instructions[i];
    return NULL;
}
static int error(size_t pc,const char *s){fprintf(stderr,"cg-vm: offset %zu: %s\n",pc,s);return 1;}
static int pop(struct vm*v,int32_t*x){if(!v->sp)return 0;*x=v->stack[--v->sp];return 1;}
static int push(struct vm*v,int32_t x){if(v->sp==STACK_CAP)return 0;v->stack[v->sp++]=x;return 1;}
static int run(struct vm*v){
 for(;;){
  size_t at=v->pc; if(v->pc>=v->size)return error(at,"execution fell off program");
  const struct cgvm_instruction *in=decode(v->code[v->pc++]); if(!in)return error(at,"unknown opcode");
  if(in->operand_bytes>v->size-v->pc)return error(at,"truncated operand");
  const uint8_t *p=v->code+v->pc;v->pc+=in->operand_bytes;int32_t a,b;
  switch(in->operation){
  case CGVM_OP_HALT:return 0;
  case CGVM_OP_CONST_I32:{uint32_t u=(uint32_t)p[0]|(uint32_t)p[1]<<8|(uint32_t)p[2]<<16|(uint32_t)p[3]<<24;if(!push(v,(int32_t)u))return error(at,"stack overflow");break;}
  case CGVM_OP_ADD:case CGVM_OP_SUB:case CGVM_OP_MUL:case CGVM_OP_DIV_S:case CGVM_OP_EQ:
   if(!pop(v,&b)||!pop(v,&a))return error(at,"stack underflow");
   if(in->operation==CGVM_OP_ADD)a=(int32_t)((uint32_t)a+(uint32_t)b);
   else if(in->operation==CGVM_OP_SUB)a=(int32_t)((uint32_t)a-(uint32_t)b);
   else if(in->operation==CGVM_OP_MUL)a=(int32_t)((uint32_t)a*(uint32_t)b);
   else if(in->operation==CGVM_OP_EQ)a=(a==b);
   else {if(!b)return error(at,"division by zero");if(a==INT32_MIN&&b==-1)return error(at,"division overflow");a/=b;}
   if(!push(v,a))return error(at,"stack overflow");break;
  case CGVM_OP_DUP:if(!v->sp)return error(at,"stack underflow");if(!push(v,v->stack[v->sp-1]))return error(at,"stack overflow");break;
  case CGVM_OP_DROP:if(!pop(v,&a))return error(at,"stack underflow");break;
  case CGVM_OP_LOAD_LOCAL:if(!push(v,v->locals[p[0]]))return error(at,"stack overflow");break;
  case CGVM_OP_STORE_LOCAL:if(!pop(v,&v->locals[p[0]]))return error(at,"stack underflow");break;
  case CGVM_OP_JMP:case CGVM_OP_JZ:{
   int take=1;if(in->operation==CGVM_OP_JZ){if(!pop(v,&a))return error(at,"stack underflow");take=(a==0);}
   if(take){int16_t d=(int16_t)((uint16_t)p[0]|(uint16_t)p[1]<<8);int64_t dest=(int64_t)v->pc+d;if(dest<0||(uint64_t)dest>=v->size)return error(at,"branch out of range");v->pc=(size_t)dest;}break;}
  default:return error(at,"unimplemented generated operation");
  }
 }
}
int main(int argc,char**argv){
 if(argc!=2){fprintf(stderr,"usage: cg-vm PROGRAM.cgvm\n");return 2;}
 FILE*f=fopen(argv[1],"rb");if(!f){perror(argv[1]);return 2;}
 if(fseek(f,0,SEEK_END)){perror("seek");fclose(f);return 2;}long n=ftell(f);
 if(n<=0||fseek(f,0,SEEK_SET)){fprintf(stderr,"cg-vm: empty/unreadable program\n");fclose(f);return 2;}
 uint8_t*code=malloc((size_t)n);if(!code){perror("malloc");fclose(f);return 2;}
 if(fread(code,1,(size_t)n,f)!=(size_t)n){perror("read");free(code);fclose(f);return 2;}fclose(f);
 struct vm v={.size=(size_t)n,.code=code};int rc=run(&v);if(!rc&&v.sp)printf("%" PRId32 "\n",v.stack[v.sp-1]);free(code);return rc;
}
