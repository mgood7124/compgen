#define _GNU_SOURCE
#include <sys/ptrace.h>
#include <sys/wait.h>
#include <sys/types.h>
#include <sys/user.h>
#include <unistd.h>
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static void show_regs(pid_t pid) {
#if defined(__x86_64__)
    struct user_regs_struct r;
    if(ptrace(PTRACE_GETREGS,pid,0,&r)==-1) { perror("PTRACE_GETREGS"); return; }
    printf("RIP=%#llx RSP=%#llx RBP=%#llx RAX=%#llx RBX=%#llx RCX=%#llx RDX=%#llx\n",
      (unsigned long long)r.rip,(unsigned long long)r.rsp,(unsigned long long)r.rbp,
      (unsigned long long)r.rax,(unsigned long long)r.rbx,(unsigned long long)r.rcx,(unsigned long long)r.rdx);
#else
    (void)pid; puts("register display is x86-64 only");
#endif
}
static int wait_event(pid_t pid) {
    int st; if(waitpid(pid,&st,0)<0) { perror("waitpid"); return -1; }
    if(WIFSTOPPED(st)) { printf("stopped: signal %d\n",WSTOPSIG(st)); show_regs(pid); return 0; }
    if(WIFEXITED(st)) printf("process exited: %d\n",WEXITSTATUS(st));
    else if(WIFSIGNALED(st)) printf("process terminated: signal %d\n",WTERMSIG(st));
    return 1;
}
static void usage(void) { puts("cgdb PID\nCommands: regs | continue | step | detach | quit"); }
int main(int argc,char **argv) {
    if(argc!=2||!strcmp(argv[1],"--help")) { usage(); return argc==2?0:2; }
    char *end=NULL; long id=strtol(argv[1],&end,10);
    if(!end||*end||id<=0) { usage(); return 2; }
    pid_t pid=(pid_t)id;
    if(ptrace(PTRACE_ATTACH,pid,0,0)==-1) { perror("PTRACE_ATTACH (check UID/Yama policy)"); return 1; }
    if(wait_event(pid)!=0) { (void)ptrace(PTRACE_DETACH,pid,0,0); return 1; }
    char *line=NULL; size_t cap=0;
    for(;;) {
        fputs("cgdb> ",stdout); fflush(stdout);
        if(getline(&line,&cap,stdin)<0) break;
        line[strcspn(line,"\r\n")]=0;
        if(!strcmp(line,"regs")) show_regs(pid);
        else if(!strcmp(line,"continue")||!strcmp(line,"c")) {
            if(ptrace(PTRACE_CONT,pid,0,0)==-1) { perror("PTRACE_CONT"); break; }
            if(wait_event(pid)!=0) break;
        } else if(!strcmp(line,"step")||!strcmp(line,"s")) {
            if(ptrace(PTRACE_SINGLESTEP,pid,0,0)==-1) { perror("PTRACE_SINGLESTEP"); break; }
            if(wait_event(pid)!=0) break;
        } else if(!strcmp(line,"detach")||!strcmp(line,"quit")||!strcmp(line,"q")) {
            if(ptrace(PTRACE_DETACH,pid,0,0)==-1) perror("PTRACE_DETACH");
            free(line); return 0;
        } else if(*line) puts("commands: regs, continue, step, detach, quit");
    }
    free(line); (void)ptrace(PTRACE_DETACH,pid,0,0); return 0;
}
