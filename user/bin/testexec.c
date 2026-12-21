/* execve semantics test: child execve()s /bin/seq (must REPLACE the
 * child image and never return), parent wait4()s it, then a failing
 * execve must return an error and leave the process alive. */
#include "../lib/syscall.h"
static void puts_(const char*s){int l=0;while(s[l])l++;write(1,s,l);}
static void putn(long v){char b[24];int i=0;if(v==0){write(1,"0",1);return;}while(v>0){b[i++]='0'+(v%10);v/=10;}while(i-->0)write(1,&b[i],1);}
int main(int argc,char**argv){(void)argc;(void)argv;
    puts_("[te] start pid="); putn(getpid()); puts_("\n");
    long pid = sys0(57); /* fork */
    if(pid==0){
        char *args[]={"/bin/seq","7","9",0};
        char *env[]={0};
        long r = sys3(59,(long)"/bin/seq",(long)args,(long)env);
        puts_("[te] child execve returned r="); putn(r); puts_(" (BAD)\n");
        exit(42);
    }
    if(pid<0){ puts_("[te] fork failed\n"); return 1; }
    puts_("[te] parent child="); putn(pid); puts_(" waiting\n");
    int st=0; long w = wait4(pid,&st,0);
    puts_("[te] wait4="); putn(w); puts_(" status="); putn(st); puts_("\n");
    char *bad[]={"/bin/nonexistent",0};
    char *env[]={0};
    long r = sys3(59,(long)"/bin/nonexistent",(long)bad,(long)env);
    puts_("[te] bad execve r="); putn(r); puts_(" alive pid="); putn(getpid()); puts_("\n");
    return 0;
}
