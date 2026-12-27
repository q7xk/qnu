// user/bin/testabi.c: defines pn, main.
#include "../lib/syscall.h"

#define W(s) write(1, (s), sizeof(s) - 1)

typedef struct { long sec, nsec; } timespec_t;
typedef struct { int fd; short events, revents; } pollfd_t;
typedef struct {
    unsigned long dev, ino, nlink;
    unsigned mode, uid, gid, pad;
    unsigned long rdev;
    long size, blksize, blocks, atime, mtime, ctime, unused[3];
} stat_t;

static void pn(long v) {
    char b[24]; int i = 0;
    if (v < 0) { W("-"); v = -v; }
    if (!v) b[i++] = '0';
    while (v) { b[i++] = (char)('0' + v % 10); v /= 10; }
    while (i) write(1, &b[--i], 1);
}

int main(int argc, char **argv) {
    (void)argc; (void)argv;
    timespec_t ts = {0, 1000000};
    W("[abi] start\n");

    W("[abi] clock="); pn(clock_gettime(0, &ts)); W(" sec="); pn(ts.sec); W("\n");

    int fd = (int)open("/hello.txt", 0);
    W("[abi] open="); pn(fd); W("\n");
    stat_t st;
    W("[abi] fstat="); pn(fstat(fd, &st)); W(" size="); pn(st.size); W(" mode="); pn(st.mode); W("\n");
    W("[abi] lseek="); pn(lseek(fd, 5, 0)); W("\n");

    void *p = (void *)mmap(0, 4096, 3, 0x22, -1, 0);
    W("[abi] mmap="); pn((long)p); W("\n");
    if ((long)p > 0) {
        *(int *)p = 42;
        W("[abi] mprotect="); pn(mprotect(p, 4096, 1)); W("\n");
        W("[abi] munmap="); pn(munmap(p, 4096)); W("\n");
    }

    unsigned long fs = 0;
    W("[abi] arch_getfs="); pn(arch_prctl(0x1003, &fs)); W(" fs="); pn((long)fs); W("\n");
    W("[abi] arch_setfs="); pn(arch_prctl(0x1002, (void *)0x1234)); W("\n");
    fs = 0;
    W("[abi] arch_getfs2="); pn(arch_prctl(0x1003, &fs)); W(" fs="); pn((long)fs); W("\n");

    W("[abi] umask="); pn(umask(022)); W("\n");
    W("[abi] gettid="); pn(gettid()); W("\n");
    int tid = 0;
    W("[abi] set_tid="); pn(set_tid_address(&tid)); W("\n");
    unsigned long mask = 0;
    W("[abi] sigprocmask="); pn(rt_sigprocmask(0, &mask, 0, 8)); W("\n");

    int sv[2] = {-1, -1};
    W("[abi] socketpair="); pn(socketpair(1, 1, 0, sv)); W(" fds="); pn(sv[0]); pn(sv[1]); W("\n");
    pollfd_t pf = {sv[0], 1, 0};
    W("[abi] poll="); pn(poll(&pf, 1, 0)); W("\n");

    unsigned long word = 0;
    W("[abi] futex_wait="); pn(futex(&word, 0, 1)); W("\n");
    timespec_t nap = {0, 1000000};
    W("[abi] nanosleep="); pn(nanosleep(&nap, 0)); W("\n");

    unsigned char rnd[8];
    W("[abi] getrandom="); pn(getrandom(rnd, 8)); W("\n");

    struct { long uptime; unsigned long loads[3], totalram, freeram, sharedram, bufferram, totalswap, freeswap; unsigned short procs, pad; unsigned long totalhigh, freehigh; unsigned mem_unit; char pad2[4]; } si;
    long si_r = sysinfo(&si);
    W("[abi] sysinfo="); pn(si_r); W(" uptime="); pn(si.uptime); W(" totalram="); pn((long)si.totalram); W("\n");

    int zfd = (int)open("/dev/zero", 0);
    char zbuf[4] = {1, 1, 1, 1};
    long zr = read(zfd, zbuf, 4);
    W("[abi] dev_zero="); pn(zfd); W(" read="); pn(zr); W(" byte="); pn(zbuf[0]); W("\n");
    close(zfd);

    int pfd = (int)open("/proc/uptime", 0);
    char pbuf[32];
    long pr = read(pfd, pbuf, 31);
    if (pr > 0) pbuf[pr] = 0; else pbuf[0] = 0;
    W("[abi] proc_uptime="); pn(pfd); W(" read="); pn(pr); W(" ["); W(pbuf); W("]\n");
    close(pfd);

    char cwd[64];
    long n = getcwd(cwd, sizeof(cwd));
    W("[abi] getcwd="); pn(n); W(" path="); write(1, cwd, (u64)n); W("\n");

    long b0 = brk(0);
    long b1 = brk((void *)(b0 + 0x2000));
    long b2 = brk((void *)(b0 + 0x1000));
    long b3 = brk(0);
    W("[abi] brk="); pn(b0); W(","); pn(b1); W(","); pn(b2); W(","); pn(b3); W("\n");
    exit(0);
    return 0;
}
