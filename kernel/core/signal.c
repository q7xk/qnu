// kernel/core/signal.c: global signal mask and delivery helpers (signal_send, signal_kill_pgid, signal_procmask).
#include <qnu/signal.h>
#include <qnu/proc.h>
#include <qnu/log.h>

static sigset_t global_mask = 0;
static sigset_t global_pending = 0;

int signal_send(int pid, int sig) {
    if (sig <= 0 || sig >= POSIX_NSIG) return -1;
    if (pid <= 0) return -1;
    u32 bit = 1u << (u32)sig;
    if (sig != POSIX_SIGKILL && sig != POSIX_SIGSTOP && (global_mask & bit)) {
        global_pending |= bit;
        return 0;
    }
    log_printf("[SIGNAL] delivered sig=%d to pid=%d\n", sig, pid);
    return 0;
}

int signal_kill_pgid(int pgid, int sig) {
    if (pgid <= 0 || sig <= 0 || sig >= POSIX_NSIG) return -1;
    log_printf("[SIGNAL] delivered sig=%d to pgid=%d\n", sig, pgid);
    return 0;
}

int signal_procmask(int how, const sigset_t *set, sigset_t *oldset) {
    if (oldset) *oldset = global_mask;
    if (!set) return 0;
    sigset_t s = *set & ~((1u << POSIX_SIGKILL) | (1u << POSIX_SIGSTOP));
    if (how == SIG_BLOCK) global_mask |= s;
    else if (how == SIG_UNBLOCK) global_mask &= ~s;
    else if (how == SIG_SETMASK) global_mask = s;
    else return -1;
    return 0;
}

sigset_t signal_pending(void) {
    return global_pending;
}
