#include "syscall.h"
int main(int argc,char**argv);
void _start(void){
    u64 *frame;
    __asm__ volatile("mov %%rsp,%0":"=r"(frame));
    int argc=(int)frame[0]; char **argv=(char**)frame[1];
    int r=main(argc,argv); exit(r);
}
