#include <qnu/proc.h>
#include <qnu/sched.h>
#include <qnu/frame.h>
#include <qnu/elf.h>
#include <qnu/mm.h>
#include <qnu/log.h>
#include <qnu/boot.h>
#include <qnu/uaccess.h>

static proc_t procs[MAX_PROC];
static proc_t *current;
static int next_pid = 1;

/* mov rax, 15 ; syscall  -> rt_sigreturn restores the saved frame. */
static const u8 sig_trampoline[] = {
    0x48, 0xC7, 0xC0, 0x0F, 0x00, 0x00, 0x00, 0x0F, 0x05
};

/* proc_exec expects kernel pointers (caller copies user argv/envp first).
 * Cap per-string length to bound any kernel-side read. */
#define MAX_ARG_LEN 4095

static inline u64 hhdm(void) { return boot_info_get()->hhdm_offset; }

static bool fatal_signal(int sig) {
    switch (sig) {
        case 1: case 2: case 3: case 4: case 6: case 8: case 9:
        case 11: case 13: case 14: case 15: return true;
        default: return false; /* SIGCHLD and friends are ignored by default */
    }
}

void proc_init(void) {
    __builtin_memset(procs, 0, sizeof(procs));
    current = &procs[0];
    procs[0].pid = 0;
    procs[0].state = PROC_RUNNING;
    procs[0].task_slot = -1;
    procs[0].wait_pid = -1;
    for (int i = 0; i < 31; i++) procs[0].name[i] = "kernel"[i];
    procs[0].cwd[0] = '/';
    next_pid = 1;
    log_ok("Process subsystem initialized");
}

proc_t *proc_kernel(void) { return &procs[0]; }
proc_t *proc_current(void) { return current; }
void proc_set_current(proc_t *p) { if (p) current = p; }

proc_t *proc_alloc(const char *name) {
    for (int i = 1; i < MAX_PROC; i++) {
        if (procs[i].state != PROC_UNUSED) continue;
        proc_t *p = &procs[i];
        __builtin_memset(p, 0, sizeof(*p));
        p->pid = next_pid++;
        p->ppid = current ? current->pid : 0;
        p->pgid = (current && current->pid > 0 && current->pgid > 0) ? current->pgid : p->pid;
        /* Inherit credentials from the parent (kernel/shell spawns
         * still get uid 0 = the single-user default). */
        p->uid = current ? current->uid : 0;
        p->gid = current ? current->gid : 0;
        p->state = PROC_READY;
        p->task_slot = -1;
        p->wait_pid = -1;
        for (int j = 0; j < 31 && name[j]; j++) p->name[j] = name[j];
        if (current) {
            for (int j = 0; j < PROC_FD_MAX; j++) {
                p->fds[j] = current->fds[j];
                if (p->fds[j].used && p->fds[j].node) vfs_node_get(p->fds[j].node);
            }
            for (int j = 0; j < 127 && current->cwd[j]; j++) p->cwd[j] = current->cwd[j];
        } else {
            p->cwd[0] = '/';
        }
        return p;
    }
    return NULL;
}

proc_t *proc_at(int idx) {
    if (idx < 0 || idx >= MAX_PROC) return NULL;
    return &procs[idx];
}

proc_t *proc_get(int pid) {
    for (int i = 0; i < MAX_PROC; i++)
        if (procs[i].state != PROC_UNUSED && procs[i].pid == pid) return &procs[i];
    return NULL;
}

/* Load an ELF image + initial stack into the address space selected
 * by `cr3` (caller must have switched CR3 to it). On failure returns a
 * negative errno and leaves cleanup (switch back + destroy) to the
 * caller. On success the SysV entry stack is at *sp_out. */
static int load_user_image(vfs_node_t *f, const char *path, char *const argv[],
                           char *const envp[], u64 cr3,
                           u64 *entry_out, u64 *sp_out, int *argc_out,
                           u64 **argv_area_out, u64 **env_area_out) {
    u64 *pml4_root = (u64 *)(cr3 + hhdm());
    u64 entry = 0;
    if (!elf_load(f->data, f->size, &entry, pml4_root)) return -8; /* ENOEXEC */
    vmm_map_trampoline(cr3, QNU_SIG_TRAMPOLINE_VA, sig_trampoline, sizeof(sig_trampoline));

    u64 ustack_top = 0x00007FFFFFFFE000ULL;
    for (int i = 0; i < 16; i++) {
        void *pg = pmm_alloc_page();
        if (!pg) return -12;
        vmm_map_to(pml4_root, ustack_top - (u64)(i + 1) * 0x1000,
                   (u64)pg - hhdm(), vmm_pte_flags(VM_READ | VM_WRITE | VM_USER));
    }

    int argc = 0;
    if (argv) while (argv[argc]) argc++;
    if (argc > 31) argc = 31;
    const char *args[32];
    if (argc == 0) { args[0] = path; argc = 1; }
    else for (int i = 0; i < argc; i++) args[i] = argv[i];
    args[argc] = NULL;

    u64 sp = ustack_top - 4096;
    u64 argv_ptrs[32];
    for (int i = 0; i < argc; i++) {
        const char *src = args[i];
        int len = 0;
        while (len < MAX_ARG_LEN && src[len]) len++;
        if (len == MAX_ARG_LEN) return -7; /* E2BIG */
        sp -= (u64)len + 1;
        u8 *dst = (u8 *)sp;
        for (int j = 0; j <= len; j++) dst[j] = (u8)src[j];
        argv_ptrs[i] = sp;
    }
    argv_ptrs[argc] = 0;

    int envc = 0;
    if (envp) while (envp[envc]) envc++;
    if (envc > 31) envc = 31;
    u64 env_ptrs[32];
    for (int i = 0; i < envc; i++) {
        const char *src = envp[i];
        int len = 0;
        while (len < MAX_ARG_LEN && src[len]) len++;
        if (len == MAX_ARG_LEN) return -7;
        sp -= (u64)len + 1;
        u8 *dst = (u8 *)sp;
        for (int j = 0; j <= len; j++) dst[j] = (u8)src[j];
        env_ptrs[i] = sp;
    }
    env_ptrs[envc] = 0;
    /* SysV process-entry stack: [argc][argv...][NULL][envp...][NULL]
     * [AT_NULL, 0] — see user/lib/start.c. */
    sp &= ~0xFULL;
    sp -= (u64)(1 + (argc + 1) + (envc + 1) + 2) * 8;
    u64 *area = (u64 *)sp;
    area[0] = (u64)argc;
    for (int i = 0; i < argc; i++) area[1 + i] = argv_ptrs[i];
    area[1 + argc] = 0;
    for (int i = 0; i < envc; i++) area[2 + argc + i] = env_ptrs[i];
    area[2 + argc + envc] = 0;
    area[3 + argc + envc] = 0; /* AT_NULL */
    area[4 + argc + envc] = 0;
    *entry_out = entry;
    *sp_out = sp;
    *argc_out = argc;
    *argv_area_out = area + 1;
    *env_area_out = area + 2 + argc;
    return 0;
}

int proc_exec(const char *path, char *const argv[], char *const envp[]) {
    vfs_node_t *f = vfs_lookup(path);
    if (!f || f->type != VFS_FILE || !f->data || f->size == 0) {
        log_write("exec: not found\n");
        return -1;
    }
    proc_t *p = proc_alloc(path);
    if (!p) { log_write("exec: no proc slot\n"); return -12; }

    /* fd_alloc* starts at fd 3, so nothing ever installs stdin/stdout/stderr.
     * Install /dev/null as fds 0/1/2 so programs have working standard streams. */
    {
        /* stdio: /dev/console (serial log; stdin reads via TTY layer). */
        vfs_node_t *null = vfs_lookup("/dev/null");
        vfs_node_t *console = vfs_lookup("/dev/console");
        for (int fd = 0; fd < 3; fd++) {
            p->fds[fd].used = true;
            p->fds[fd].type = QNU_FD_FILE;
            p->fds[fd].node = console ? console : null;
            p->fds[fd].off = 0;
            p->fds[fd].pipe = NULL;
            p->fds[fd].open_flags = 2; /* RDWR */
            if (p->fds[fd].node) vfs_node_get(p->fds[fd].node);
        }
    }

    u64 cr3 = vmm_new_address_space();
    if (!cr3) { p->state = PROC_UNUSED; return -12; }
    p->cr3 = cr3;
    u64 entry = 0;
    u64 old_cr3 = vmm_current_cr3();

    vmm_switch(p->cr3);
    u64 sp = 0;
    int argc = 0;
    u64 *argv_area = NULL, *env_area = NULL;
    int rc = load_user_image(f, path, argv, envp, cr3, &entry, &sp, &argc,
                             &argv_area, &env_area);
    if (rc) {
        vmm_switch(old_cr3); vmm_destroy_address_space(cr3);
        p->state = PROC_UNUSED; p->cr3 = 0;
        return rc;
    }

    p->entry = entry;
    p->user_rsp = sp;
    p->brk_base = 0x0000000040000000ULL;
    p->brk = p->brk_base;

    int slot = sched_create_user_task(p, cr3);
    if (slot < 0) { vmm_switch(old_cr3); vmm_destroy_address_space(cr3); p->state = PROC_UNUSED; p->cr3 = 0; return -12; }
    task_frame_t *fr = sched_task_frame(slot);
    task_frame_init(fr, entry, sp, true, argc);
    fr->rsi = (u64)argv_area;
    fr->rdx = (u64)env_area;
    p->kernel_rsp = (u64)fr;
    p->state = PROC_READY;
    sched_activate_task(slot); /* publish only after frame is complete */

    vmm_switch(old_cr3);
    log_printf("[proc] exec %s pid=%d entry=%lx\n", path, p->pid, entry);
    return p->pid;
}

#if defined(__x86_64__)
static void proc_wrmsr(u32 msr, u64 v) {
    u32 lo = (u32)v, hi = (u32)(v >> 32);
    __asm__ volatile("wrmsr" :: "a"(lo), "d"(hi), "c"(msr));
}
#define MSR_FS_BASE 0xC0000100
#define MSR_GS_BASE 0xC0000101
#endif

/* POSIX execve: replace the current process image in place. Same pid,
 * same fd table, signal dispositions reset (SIG_IGN preserved), mask
 * and pending signals preserved. On failure the process is untouched
 * (the new image is built in a scratch address space first). The
 * current syscall frame is rewritten so the syscall returns directly
 * into the new program's _start — execve never returns on success. */
int proc_exec_replace(const char *path, char *const argv[], char *const envp[]) {
    proc_t *p = current;
    if (!p || p->pid <= 0) return -1;
    vfs_node_t *f = vfs_lookup(path);
    if (!f || f->type != VFS_FILE || !f->data || f->size == 0) return -2;
    u64 old_cr3 = vmm_current_cr3();
    u64 old_as = p->cr3;
    u64 cr3 = vmm_new_address_space();
    if (!cr3) return -12;
    vmm_switch(cr3);
    u64 entry = 0, sp = 0;
    int argc = 0;
    u64 *argv_area = NULL, *env_area = NULL;
    int rc = load_user_image(f, path, argv, envp, cr3, &entry, &sp, &argc,
                             &argv_area, &env_area);
    if (rc) {
        vmm_switch(old_cr3);
        vmm_destroy_address_space(cr3);
        return rc;
    }
    if (old_as) vmm_destroy_address_space(old_as);
    p->cr3 = cr3;
    p->entry = entry;
    p->user_rsp = sp;
    p->brk_base = 0x0000000040000000ULL;
    p->brk = p->brk_base;
    {
        const char *b = path;
        for (const char *q = path; *q; q++) if (*q == '/') b = q + 1;
        __builtin_memset(p->name, 0, sizeof(p->name));
        for (int i = 0; i < 31 && b[i]; i++) p->name[i] = b[i];
    }
    for (int i = 1; i < 32; i++)
        if (p->sig_handlers[i] != QNU_SIG_IGN) p->sig_handlers[i] = QNU_SIG_DFL;
    p->sig_frame = 0;
    p->clear_child_tid = 0;
    p->futex_addr = 0;
    p->fs_base = 0;
    p->gs_base = 0;
#if defined(__x86_64__)
    proc_wrmsr(MSR_FS_BASE, 0);
    proc_wrmsr(MSR_GS_BASE, 0);
#endif
    sched_update_task_cr3(p->task_slot, cr3);
    u64 frsp = sched_current_rsp();
    if (frsp) {
        task_frame_t *fr = (task_frame_t *)frsp;
        fr->rip = entry;
        fr->rsp = sp;
        fr->cs = QNU_FRAME_USER_CS;
        fr->ss = QNU_FRAME_USER_SS;
        fr->rflags = (fr->rflags & ~0x400ULL) | QNU_FRAME_IF; /* clear DF */
        fr->rax = (u64)argc;
        fr->rbx = 0; fr->rcx = 0; fr->rdx = (u64)env_area;
        fr->rsi = (u64)argv_area; fr->rdi = 0; fr->rbp = 0;
        fr->r8 = fr->r9 = fr->r10 = fr->r11 = 0;
        fr->r12 = fr->r13 = fr->r14 = fr->r15 = 0;
    }
    log_printf("[proc] execve replace pid=%d %s entry=%lx\n", p->pid, path, entry);
    return 0;
}

int proc_fork(void) {
    proc_t *parent = current;
    if (!parent) return -12;
    proc_t *p = proc_alloc(parent->name);
    if (!p) return -12;

    u64 cr3 = vmm_clone_address_space(parent->cr3);
    if (!cr3) { p->state = PROC_UNUSED; return -12; }
    p->cr3 = cr3;
    p->brk_base = parent->brk_base;
    p->brk = parent->brk;
    p->entry = parent->entry;
    p->user_rsp = parent->user_rsp;
    for (int i = 0; i < 32; i++) p->sig_handlers[i] = parent->sig_handlers[i];
    p->sigmask = parent->sigmask;
    p->umask = parent->umask;
    p->fs_base = parent->fs_base;
    p->gs_base = parent->gs_base;
    p->pending_sigs = 0;
    p->sig_frame = 0;

    int slot = sched_create_user_task(p, cr3);
    if (slot < 0) { p->state = PROC_UNUSED; return -12; }
    task_frame_t *child = sched_task_frame(slot);
    u64 parent_rsp = sched_current_rsp();
    if (parent_rsp && parent_rsp != QNU_SIG_TRAMPOLINE_VA)
        *child = *(task_frame_t *)parent_rsp;
    else
        task_frame_init(child, p->entry, p->user_rsp, true, 0);
    child->rax = 0; /* fork() returns 0 in the child */
    p->kernel_rsp = (u64)child;
    p->state = PROC_READY;
    sched_activate_task(slot); /* publish only after frame is complete */

    log_printf("[proc] fork pid=%d from %d\n", p->pid, parent->pid);
    return p->pid;
}

void proc_release_resources(proc_t *p) {
    if (!p || p->pid <= 0) return;
    u64 caller_cr3 = vmm_current_cr3();
    if (p->cr3) {
        vmm_switch_kernel();
        vmm_destroy_address_space(p->cr3);
        p->cr3 = 0;
        vmm_switch(caller_cr3);
    }
    sched_free_task(p->task_slot);
    p->task_slot = -1;
    p->state = PROC_UNUSED;

    /* Drop vfs_node references held by this proc's FDs so the last holder
     * (across fork/dup) frees the node. Per-FD pipe/node puts are also done
     * in fd_release on close. */
    for (int i = 0; i < PROC_FD_MAX; i++)
        if (p->fds[i].used && p->fds[i].node) vfs_node_put(p->fds[i].node);
}

void proc_exit(int code) {
    if (!current || current->pid <= 0) return;
    current->exit_code = code;
    current->state = PROC_ZOMBIE;
    if (current->clear_child_tid && user_range_write_ok((void *)current->clear_child_tid, sizeof(u32))) {
        qnu_stac();
        *(u32 *)current->clear_child_tid = 0;
        qnu_clac();
        proc_wake_futex(current->clear_child_tid);
        current->clear_child_tid = 0;
    }
    sched_task_exit(); /* never schedule a zombie's task again */

    proc_t *parent = proc_get(current->ppid);
    if (parent) parent->pending_sigs |= (1u << (QNU_SIGCHLD - 1));
    sched_wake_proc(parent);

    /* Orphans are never waited for: drop their address space right away. */
    if (!parent) {
        vmm_switch_kernel();
        vmm_destroy_address_space(current->cr3);
        current->cr3 = 0;
    }
    sched_request_switch();
    log_printf("[proc] pid=%d exit=%d\n", current->pid, code);
}

int proc_kill(int pid, int sig) {
    if (sig < 1 || sig > 31) return -22;
    proc_t *p = proc_get(pid);
    if (!p) return -3;
    /* Permission: root, self, or same real uid may signal. */
    if (current && current->pid > 0 && current->uid != 0 &&
        current->uid != p->uid) return -1; /* EPERM (branch convention) */
    p->pending_sigs |= (1u << (sig - 1));
    if (p->state == PROC_STOPPED && (sig == 18 || sig == QNU_SIGKILL))
        p->state = PROC_READY; /* CONT resumes; KILL must reach a stopped task to die */
    sched_wake_proc(p);
    if (p == current) sched_request_switch();
    return 0;
}

i64 proc_wait4(int pid, int *status, int options) {
    if (!current) return -10; /* -ECHILD */
    /* Kernel-shell callers (pid 0) pass kernel status pointers. */
    if (status && current->pid > 0 && !user_range_write_ok(status, sizeof(int))) return -14;
    if (pid > 0) {
        proc_t *t = proc_get(pid);
        if (!t || t->ppid != current->pid) return -10; /* only our children */
    }
    /* The sti/hlt loop below ends with cli; save/restore IF so a
     * kernel-context caller (shell, IF=1) survives the wait. */
    u64 saved_flags;
    __asm__ volatile("pushfq; popq %0" : "=r"(saved_flags) :: "memory");
    /* Blocking waits use a sti/hlt rescan loop (syscall entry runs with
     * interrupts off): block-then-return-0 lost the child pid and could
     * lose the wakeup entirely. Final scan+reap runs with IRQs off, so
     * two waiters cannot reap the same zombie. */
    for (;;) {
        if (current) current->wait_pid = pid;
        bool has_child = false;
        for (int i = 1; i < MAX_PROC; i++) {
            proc_t *p = &procs[i];
            if (p->state == PROC_UNUSED || p->ppid != current->pid) continue;
            if (pid > 0 && p->pid != pid) continue;
            if (p->state == PROC_STOPPED && (options & 2)) { /* WUNTRACED */
                if (status) *status = ((p->stop_sig & 0xff) << 8) | 0x7f;
                int spid = p->pid;
                __asm__ volatile("pushq %0; popfq" :: "r"(saved_flags) : "memory");
                return spid;
            }
            if (p->state != PROC_ZOMBIE) { has_child = true; continue; }
            if (status) *status = (p->exit_code & 0xff) << 8;
            int rpid = p->pid;
            proc_release_resources(p);
            if (current) current->wait_pid = -1;
            __asm__ volatile("pushq %0; popfq" :: "r"(saved_flags) : "memory");
            return rpid;
        }
        if (options & 1) return 0; /* WNOHANG (pre-hlt, flags untouched) */
        if (!has_child) {
            __asm__ volatile("pushq %0; popfq" :: "r"(saved_flags) : "memory");
            return -10; /* -ECHILD */
        }
        __asm__ volatile("sti; hlt; cli" ::: "memory");
    }
}

/* Reap every zombie whose parent is gone or is the kernel shell
 * (pid 0). Called from shell_poll so shell-spawned exec children do
 * not leak proc/task slots forever (MAX_PROC is small). */
int proc_reap_any(void) {
    int reaped = 0;
    for (int i = 1; i < MAX_PROC; i++) {
        proc_t *p = &procs[i];
        if (p->state != PROC_ZOMBIE) continue;
        proc_t *parent = proc_get(p->ppid);
        if (!parent || p->ppid == 0) {
            proc_release_resources(p);
            reaped++;
        }
    }
    return reaped;
}

int proc_wake_futex(u64 addr) {
    int woken = 0;
    for (int i = 1; i < MAX_PROC; i++) {
        proc_t *p = &procs[i];
        if (p->state == PROC_SLEEPING && p->futex_addr == addr) {
            p->futex_addr = 0;
            sched_wake_proc(p);
            woken++;
        }
    }
    return woken;
}

int proc_rt_sigaction(int sig, u64 act, u64 old, u64 sigsetsize) {
    (void)sigsetsize;
    if (sig < 1 || sig > 31) return -22;
    if (!current) return -3;
    if (old) {
        u64 v = current->sig_handlers[sig];
        if (copy_to_user((void *)old, &v, sizeof(v))) return -14;
    }
    if (act) {
        u64 v;
        if (copy_from_user(&v, (void *)act, sizeof(v))) return -14;
        current->sig_handlers[sig] = v;
    }
    return 0;
}

int proc_rt_sigreturn(void) {
    if (!current || !current->sig_frame) return -22;
    if (!user_range_ok((void *)current->sig_frame, sizeof(task_frame_t))) return -14;
    u64 frame_rsp = sched_current_rsp();
    if (!frame_rsp) return -22;
    task_frame_t saved = *(task_frame_t *)current->sig_frame;
    *(task_frame_t *)frame_rsp = saved;
    current->sig_frame = 0;
    return (i64)saved.rax;
}

void proc_check_signals(void *frame) {
    if (!current || current->pid <= 0 || !frame) return;
    u32 pending = current->pending_sigs;
    for (int sig = 1; sig <= 31; sig++) {
        u32 bit = 1u << (sig - 1);
        if (!(pending & bit)) continue;
        if (sig != QNU_SIGKILL && (current->sigmask & bit)) continue;
        current->pending_sigs &= ~bit;
        if (sig == 18) { /* SIGCONT: resume if stopped (custom handler subset) */
            if (current->state == PROC_STOPPED) {
                current->state = PROC_READY;
                sched_wake_proc(current);
            }
            continue;
        }
        u64 handler = current->sig_handlers[sig];
        if (handler == QNU_SIG_IGN) continue;
        if (handler == QNU_SIG_DFL && (sig == 19 || sig == 20)) {
            /* SIGSTOP/SIGTSTP default action: stop this task. */
            current->stop_sig = sig;
            sched_block_current(0);
            current->state = PROC_STOPPED;
            return;
        }
        task_frame_t *f = (task_frame_t *)frame;
        if (handler == QNU_SIG_DFL) {
            if (fatal_signal(sig)) { proc_exit(128 + sig); return; }
            continue;
        }
        if (!user_range_exec_ok((void *)handler, 1)) continue;
        /* Handler runs on the user stack and grows downward; keep the saved
           frame well below its return address so it cannot be overwritten. */
        u64 save = (f->rsp - 512) & ~0xFULL;
        if (save < 0x1000) continue;
        u64 saved_addr = save - 4096;
        if (!user_range_write_ok((void *)saved_addr, 4096 + 8)) continue;
        qnu_stac(); /* may be called from an interrupt with SMAP active */
        *(u64 *)save = QNU_SIG_TRAMPOLINE_VA;
        *(task_frame_t *)saved_addr = *f;
        qnu_clac();
        current->sig_frame = saved_addr;
        f->rip = handler;
        f->rdi = (u64)sig;
        f->rsp = save;
        return; /* one signal per return to user mode */
    }
}

void proc_ps(void) {
    log_write("PID PPID STATE    NAME\n");
    for (int i = 0; i < MAX_PROC; i++) {
        proc_t *p = &procs[i];
        if (p->state == PROC_UNUSED) continue;
        const char *st = p->state == PROC_READY ? "READY" :
                         p->state == PROC_RUNNING ? "RUN" :
                         p->state == PROC_SLEEPING ? "SLEEP" : "ZOMB";
        log_printf("%d   %d    %s  %s%s\n", p->pid, p->ppid, st, p->name,
                   p == current ? " *" : "");
    }
}
