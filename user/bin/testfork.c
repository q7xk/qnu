// user/bin/testfork.c: defines putn, main.
#include "../lib/syscall.h"

#define W(s) write(1, (s), sizeof(s) - 1)

static void putn(long v) {
    char b[24]; int i = 0;
    if (v < 0) { W("-"); v = -v; }
    if (!v) b[i++] = '0';
    while (v) { b[i++] = (char)('0' + (v % 10)); v /= 10; }
    while (i) write(1, &b[--i], 1);
}

int main(int argc, char **argv) {
    (void)argc; (void)argv;
    W("[tf] parent before fork\n");
    i64 pid = fork();
    if (pid == 0) {
        W("[tf] child pid=");
        putn(getpid());
        W(" exiting 7\n");
        exit(7);
    }
    if (pid < 0) { W("[tf] fork failed\n"); return 1; }
    W("[tf] parent child=");
    putn(pid);
    W(" waiting\n");
    int status = 0;
    i64 got = wait4(pid, &status, 0);
    W("[tf] wait4=");
    putn(got);
    W(" status=");
    putn(status);
    W("\n");
    exit(0);
    return 0;
}
