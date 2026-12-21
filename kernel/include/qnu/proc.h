#ifndef QNU_PROC_H
#define QNU_PROC_H

#include <qnu/types.h>
#include <qnu/vfs.h>

#define MAX_PROC 16
#define PROC_FD_MAX 32

#define QNU_FD_FILE  1
#define QNU_FD_PIPE_R 2
#define QNU_FD_PIPE_W 3

/* Signal dispositions stored in proc_t.sig_handlers. */
#define QNU_SIG_DFL 0
#define QNU_SIG_IGN 1

#define QNU_SIGCHLD 17
#define QNU_SIGKILL 9
#define QNU_SIGTERM 15

/* User address of the signal-return trampoline mapped into every process. */
#define QNU_SIG_TRAMPOLINE_VA 0x0000000000100000ULL

typedef enum { PROC_UNUSED = 0, PROC_READY, PROC_RUNNING, PROC_SLEEPING, PROC_ZOMBIE, PROC_STOPPED } proc_state_t;

typedef struct {
    vfs_node_t *node;
    u64 off;
    bool used;
    int type;
    void *pipe;
    int open_flags; /* access mode: 0 RDONLY, 1 WRONLY, 2 RDWR */
} proc_fd_t;

typedef struct proc {
    int pid;
    int ppid;
    int pgid; /* process group id (job control) */
    u32 uid, gid;
    proc_state_t state;
    char name[32];
    u64 entry;
    u64 user_rsp;
    u64 kernel_rsp;
    u64 kernel_stack;          /* kmalloc base, freed on reap */
    u64 brk;
    u64 brk_base;
    u64 cr3;
    int task_slot;             /* scheduler slot, -1 if none */
    int wait_pid;              /* pid passed to wait4 when blocked */
    int stop_sig;              /* signal that stopped us (WUNTRACED) */
    proc_fd_t fds[PROC_FD_MAX];
    char cwd[128];
    u64 sig_handlers[32];
    u32 pending_sigs;
    u64 sig_frame;             /* saved frame address for rt_sigreturn */
    u64 sigmask;               /* blocked signals (rt_sigprocmask) */
    u64 futex_addr;            /* user address this task is waiting on */
    u64 clear_child_tid;       /* set_tid_address() */
    u64 fs_base, gs_base;      /* arch_prctl TLS bases */
    u32 umask;
    int exit_code;
    int waited;
} proc_t;

void proc_init(void);
proc_t *proc_kernel(void);
proc_t *proc_current(void);
void proc_set_current(proc_t *p);
proc_t *proc_alloc(const char *name);
proc_t *proc_get(int pid);
proc_t *proc_at(int idx); /* kernel-internal table iteration */
int proc_exec(const char *path, char *const argv[], char *const envp[]);
int proc_exec_replace(const char *path, char *const argv[], char *const envp[]);
int proc_fork(void);
int proc_wake_futex(u64 addr);
void proc_exit(int code);
int proc_kill(int pid, int sig);
i64 proc_wait4(int pid, int *status, int options);
int proc_reap_any(void);
int proc_rt_sigaction(int sig, u64 act, u64 old, u64 sigsetsize);
int proc_rt_sigreturn(void);
void proc_check_signals(void *frame);
void proc_release_resources(proc_t *p);
void proc_ps(void);

#endif
