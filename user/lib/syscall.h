// user/lib/syscall.h: defines sys0, sys1, sys2.
#ifndef QNU_USER_SYSCALL_H
#define QNU_USER_SYSCALL_H
typedef unsigned long u64; typedef long i64;
static inline i64 sys0(i64 n){ i64 r; __asm__ volatile("syscall":"=a"(r):"a"(n):"rcx","r11","memory"); return r; }
static inline i64 sys1(i64 n,i64 a1){ i64 r; __asm__ volatile("syscall":"=a"(r):"a"(n),"D"(a1):"rcx","r11","memory"); return r; }
static inline i64 sys2(i64 n,i64 a1,i64 a2){ i64 r; __asm__ volatile("syscall":"=a"(r):"a"(n),"D"(a1),"S"(a2):"rcx","r11","memory"); return r; }
static inline i64 sys3(i64 n,i64 a1,i64 a2,i64 a3){ i64 r; __asm__ volatile("syscall":"=a"(r):"a"(n),"D"(a1),"S"(a2),"d"(a3):"rcx","r11","memory"); return r; }
static inline i64 sys4(i64 n,i64 a1,i64 a2,i64 a3,i64 a4){ i64 r; register i64 r10 __asm__("r10")=a4; __asm__ volatile("syscall":"=a"(r):"a"(n),"D"(a1),"S"(a2),"d"(a3),"r"(r10):"rcx","r11","memory"); return r; }
static inline i64 write(int fd,const void*buf,u64 len){ return sys3(1,fd,(i64)buf,(i64)len); }
static inline i64 read(int fd,void*buf,u64 len){ return sys3(0,fd,(i64)buf,(i64)len); }
static inline i64 open(const char*p,int flags){ return sys2(2,(i64)p,flags); }
static inline i64 close(int fd){ return sys1(3,fd); }
static inline void exit(int c){ sys1(60,c); for(;;){} }
static inline i64 getpid(void){ return sys0(39); }
static inline i64 fork(void){ return sys0(57); }
static inline i64 wait4(i64 pid,int*st,int opt){ return sys3(61,pid,(i64)st,opt); }
static inline i64 kill(i64 pid,i64 sig){ return sys2(62,pid,sig); }
static inline i64 rt_sigaction(int sig,void*act,void*old,u64 sz){ return sys4(13,sig,(i64)act,(i64)old,(i64)sz); }
static inline i64 uname(void*buf){ return sys1(63,(i64)buf); }
static inline i64 sysinfo(void*info){ return sys1(99,(i64)info); }
static inline i64 sys5(i64 n,i64 a1,i64 a2,i64 a3,i64 a4,i64 a5){
    i64 r; register i64 r10 __asm__("r10")=a4; register i64 r8 __asm__("r8")=a5;
    __asm__ volatile("syscall":"=a"(r):"a"(n),"D"(a1),"S"(a2),"d"(a3),"r"(r10),"r"(r8):"rcx","r11","memory");
    return r;
}
static inline i64 mmap(void*a,u64 len,u64 prot,u64 flags,int fd,u64 off){(void)off;return sys5(9,(i64)a,(i64)len,(i64)prot,(i64)flags,fd?(i64)fd:-1);}
static inline i64 mprotect(void*a,u64 len,u64 prot){return sys3(10,(i64)a,(i64)len,(i64)prot);}
static inline i64 munmap(void*a,u64 len){return sys2(11,(i64)a,(i64)len);}
static inline i64 fstat(int fd,void*st){return sys2(5,fd,(i64)st);}
static inline i64 lseek(int fd,i64 off,int wh){return sys3(8,fd,off,wh);}
static inline i64 clock_gettime(int clk,void*ts){return sys2(228,clk,(i64)ts);}
static inline i64 nanosleep(const void*req,void*rem){return sys2(35,(i64)req,(i64)rem);}
static inline i64 umask(int m){return sys1(95,m);}
static inline i64 gettid(void){return sys0(186);}
static inline i64 set_tid_address(void*p){return sys1(218,(i64)p);}
static inline i64 poll(void*fds,u64 n,int to){return sys3(7,(i64)fds,(i64)n,to);}
static inline i64 socketpair(int dom,int type,int prot,int*sv){return sys4(53,dom,type,(i64)sv,prot);}
static inline i64 futex(void*u,int op,int val){return sys3(202,(i64)u,op,val);}
static inline i64 rt_sigprocmask(int how,void*set,void*old,u64 sz){return sys4(14,how,(i64)set,(i64)old,sz);}
static inline i64 arch_prctl(int code,void*p){return sys2(158,code,(i64)p);}
static inline i64 getrandom(void*b,u64 n){return sys2(318,(i64)b,n);}
static inline i64 getcwd(char*b,u64 n){return sys2(79,(i64)b,n);}
static inline i64 brk(void*p){return sys1(12,(i64)p);}
#endif
