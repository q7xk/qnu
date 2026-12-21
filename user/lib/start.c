#include "syscall.h"
int main(int argc,char**argv,char**envp);
void _start(void){
    u64 *frame;
    __asm__ volatile("mov %%rsp,%0":"=r"(frame));
    int argc=(int)frame[0]; char **argv=(char**)frame[1];
    char **envp = argv + argc + 1;
    int r=main(argc,argv,envp); exit(r);
}
