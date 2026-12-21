#include "syscall.h"
int main(int argc,char**argv,char**envp);
/* Naked _start: the SysV entry stack ([argc][argv...][NULL][envp...])
 * must be read before any prologue runs. The previous version read
 * %rsp inside a normal C function, i.e. after the compiler pushed
 * rbp, so argc/argv were garbage (argc happened to read saved-rbp=0,
 * which is why every program appeared to receive no arguments). */
__attribute__((naked)) void _start(void){
    __asm__ volatile(
        "mov (%rsp), %rdi\n"          /* argc */
        "lea 8(%rsp), %rsi\n"         /* argv */
        "lea 16(%rsp,%rdi,8), %rdx\n" /* envp = argv + argc + 1 */
        "xor %rbp, %rbp\n"
        "call main\n"
        "mov %eax, %edi\n"
        "mov $60, %eax\n"             /* SYS_exit */
        "syscall\n"
        "hlt\n"
    );
}
