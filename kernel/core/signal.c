#include <qnu/signal.h>
#include <qnu/proc.h>
#include <qnu/log.h>

/* Process-group / per-process signal delivery on top of proc.c's
 * pending-signal machinery. (The previous implementation only logged
 * "delivered" and manipulated a global mask no syscall used — fake
 * success. Per-process masks live in proc_t via rt_sigprocmask.) */

int signal_send(int pid, int sig) {
    if (sig <= 0 || sig >= POSIX_NSIG) return -1;
    if (pid <= 0) return -1;
    return proc_kill(pid, sig) == 0 ? 0 : -1;
}

int signal_kill_pgid(int pgid, int sig) {
    if (pgid <= 0 || sig <= 0 || sig >= POSIX_NSIG) return -1;
    int n = 0;
    for (int i = 0; i < MAX_PROC; i++) {
        proc_t *p = proc_at(i);
        if (!p || p->state == PROC_UNUSED || p->pid <= 0) continue;
        if (p->pgid != pgid) continue;
        if (proc_kill(p->pid, sig) == 0) n++;
    }
    return n > 0 ? 0 : -1;
}
