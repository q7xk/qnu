// kernel/include/qnu/signal.h: defines signal_send, signal_kill_pgid, signal_procmask.
#ifndef QNU_SIGNAL_H
#define QNU_SIGNAL_H

#include <qnu/types.h>

#define POSIX_SIGHUP    1
#define POSIX_SIGINT    2
#define POSIX_SIGQUIT   3
#define POSIX_SIGILL    4
#define POSIX_SIGTRAP   5
#define POSIX_SIGABRT   6
#define POSIX_SIGBUS    7
#define POSIX_SIGFPE    8
#define POSIX_SIGKILL   9
#define POSIX_SIGUSR1   10
#define POSIX_SIGSEGV   11
#define POSIX_SIGUSR2   12
#define POSIX_SIGPIPE   13
#define POSIX_SIGALRM   14
#define POSIX_SIGTERM   15
#define POSIX_SIGCHLD   17
#define POSIX_SIGCONT   18
#define POSIX_SIGSTOP   19
#define POSIX_SIGTSTP   20
#define POSIX_SIGTTIN   21
#define POSIX_SIGTTOU   22
#define POSIX_NSIG      32

#define SIG_BLOCK   0
#define SIG_UNBLOCK 1
#define SIG_SETMASK 2

typedef u32 sigset_t;

typedef struct {
    u64 sa_handler;
    sigset_t sa_mask;
    u32 sa_flags;
} sigaction_t;

int signal_send(int pid, int sig);
int signal_kill_pgid(int pgid, int sig);
int signal_procmask(int how, const sigset_t *set, sigset_t *oldset);
sigset_t signal_pending(void);

#endif
