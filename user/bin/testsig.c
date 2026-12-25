// user/bin/testsig.c: defines handler, main.
#include "../lib/syscall.h"

#define W(s) write(1, (s), sizeof(s) - 1)

static void handler(int sig) {
    (void)sig;
    W("[sig] handler ran\n");
}

int main(int argc, char **argv) {
    (void)argc; (void)argv;
    unsigned long act = (unsigned long)&handler;
    W("[sig] installing handler\n");
    rt_sigaction(15, &act, 0, 0);
    W("[sig] before kill\n");
    kill(getpid(), 15);
    W("[sig] after kill\n");
    exit(0);
    return 0;
}
