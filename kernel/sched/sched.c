#include <qnu/sched.h>
#include <qnu/mm.h>
#include <qnu/log.h>
#include <qnu/proc.h>

#define MAX_TASKS 32
#define STACK_SIZE 16384

typedef struct task {
    task_state_t state;
    u64 rsp;                /* kernel-stack pointer to the saved register frame */
    u64 kernel_stack_top;   /* TSS.RSP0 while this task runs */
    u64 kernel_stack_base;  /* exact kmalloc pointer, for kfree */
    u64 cr3;
    bool user;
    struct proc *proc;
    u64 wake_tick;
    char name[32];
    struct task *next;
} task_t;

static task_t tasks[MAX_TASKS];
static task_t *current;
static int task_count;
static bool started;
static volatile u64 sched_ticks;

volatile bool sched_need_switch;
u64 sched_kernel_rsp0;

extern void tss_set_rsp0(u64 rsp0);

#define MSR_FS_BASE 0xC0000100
#define MSR_GS_BASE 0xC0000101
static inline u64 qnu_rdmsr(u32 msr) {
    u32 lo, hi; __asm__ volatile("rdmsr":"=a"(lo),"=d"(hi):"c"(msr));
    return ((u64)hi << 32) | lo;
}
static inline void qnu_wrmsr(u32 msr, u64 v) {
    u32 lo = (u32)v, hi = (u32)(v >> 32);
    __asm__ volatile("wrmsr"::"a"(lo),"d"(hi),"c"(msr));
}
extern void sched_jump_to_task(u64 frame_rsp);
extern u64 pit_get_ticks(void);

void task_frame_init(task_frame_t *f, u64 rip, u64 rsp, bool user, u64 arg0) {
    __builtin_memset(f, 0, sizeof(*f));
    f->rax = arg0;
    f->rip = rip;
    f->rsp = rsp;
    f->cs = user ? QNU_FRAME_USER_CS : QNU_FRAME_KERNEL_CS;
    f->ss = user ? QNU_FRAME_USER_SS : QNU_FRAME_KERNEL_SS;
    f->rflags = QNU_FRAME_IF;
}

static void task_enqueue(task_t *t) {
    if (!current) { current = t; t->next = t; }
    else { t->next = current->next; current->next = t; }
}

static int task_alloc(const char *name, struct proc *p, u64 cr3, bool user) {
    int idx = -1;
    for (int i = 0; i < MAX_TASKS; i++) {
        if (tasks[i].state == TASK_DEAD) { idx = i; break; }
    }
    if (idx < 0) return -1;

    u8 *stack = (u8 *)kmalloc(STACK_SIZE);
    if (!stack) return -1;

    task_t *t = &tasks[idx];
    t->kernel_stack_base = (u64)stack;
    t->kernel_stack_top = ((u64)stack + STACK_SIZE) & ~0xFULL;
    t->rsp = t->kernel_stack_top - sizeof(task_frame_t);
    t->cr3 = cr3;
    t->user = user;
    t->proc = p;
    t->wake_tick = 0;
    int ni = 0;
    for (; ni < 31 && name[ni]; ni++) t->name[ni] = name[ni];
    t->name[ni] = 0;
    task_frame_init((task_frame_t *)t->rsp, 0, t->kernel_stack_top, user, 0);
    /* Not runnable yet: callers fill RIP/RSP after task_alloc returns.
     * Publish as SLEEPING; sched_activate_task() makes it READY once
     * the frame is complete (a timer IRQ in between must not be able
     * to select a rip=0 frame). */
    t->state = TASK_SLEEPING;
    task_enqueue(t);
    task_count++;
    return idx;
}

/* Kernel threads are entered through the same iretq frame as user tasks. */
static void kernel_task_trampoline(void *arg, void (*entry)(void *)) {
    entry(arg);
    if (current) current->state = TASK_DEAD;
    sched_need_switch = true;
    for (;;) __asm__ volatile("hlt");
}

void sched_init(void) {
    for (int i = 0; i < MAX_TASKS; i++) {
        tasks[i].state = TASK_DEAD;
        tasks[i].next = NULL;
        tasks[i].proc = NULL;
    }
    current = NULL;
    task_count = 0;
    started = false;
    sched_ticks = 0;
    sched_need_switch = false;
    sched_kernel_rsp0 = 0;
    log_ok("Scheduler initialized");
}

int sched_create_kernel_thread(const char *name, void (*entry)(void *), void *arg) {
    int slot = task_alloc(name, proc_kernel(), vmm_get_pml4(), false);
    if (slot < 0) return -1;
    task_frame_t *f = (task_frame_t *)tasks[slot].rsp;
    f->rip = (u64)&kernel_task_trampoline;
    f->rdi = (u64)arg;
    f->rsi = (u64)entry;
    sched_activate_task(slot);
    return slot;
}

void sched_update_task_cr3(int slot, u64 cr3) {
    if (slot < 0 || slot >= MAX_TASKS) return;
    tasks[slot].cr3 = cr3;
}

void sched_activate_task(int slot) {
    if (slot < 0 || slot >= MAX_TASKS) return;
    if (tasks[slot].state == TASK_SLEEPING) tasks[slot].state = TASK_READY;
}

int sched_create_user_task(struct proc *p, u64 cr3) {
    if (!p) return -1;
    int slot = task_alloc(p->name, p, cr3, true);
    if (slot >= 0) p->task_slot = slot;
    return slot;
}

task_frame_t *sched_task_frame(int slot) {
    if (slot < 0 || slot >= MAX_TASKS) return NULL;
    return (task_frame_t *)tasks[slot].rsp;
}

void sched_free_task(int slot) {
    if (slot < 0 || slot >= MAX_TASKS) return;
    task_t *t = &tasks[slot];
    /* Unlink and mark dead BEFORE freeing the stack. */
    if (t->next == t) {
        if (current == t) current = NULL;
        t->next = NULL;
    } else {
        for (int i = 0; i < MAX_TASKS; i++) {
            if (tasks[i].next == t) tasks[i].next = t->next;
        }
    }
    t->state = TASK_DEAD;
    t->proc = NULL;
    t->rsp = 0;
    u64 base = t->kernel_stack_base;
    t->kernel_stack_top = 0;
    t->kernel_stack_base = 0;
    if (task_count) task_count--;
    if (base) kfree((void *)base);
}

void sched_start(void) {
    if (!current) return;
    started = true;
    current->state = TASK_RUNNING;
    sched_kernel_rsp0 = current->kernel_stack_top;
    tss_set_rsp0(current->kernel_stack_top);
    vmm_switch(current->cr3);
    proc_set_current(current->proc);
    sched_need_switch = false;
    sched_jump_to_task(current->rsp);
}

void sched_tick(void) {
    sched_ticks++;
    u64 now = pit_get_ticks();
    for (int i = 0; i < MAX_TASKS; i++) {
        if (tasks[i].state == TASK_SLEEPING && tasks[i].wake_tick != 0 && now >= tasks[i].wake_tick) {
            tasks[i].state = TASK_READY;
            if (tasks[i].proc && tasks[i].proc->pid > 0 && tasks[i].proc->state == PROC_SLEEPING)
                tasks[i].proc->state = PROC_READY;
        }
    }
    sched_need_switch = true;
}

void sched_request_switch(void) { sched_need_switch = true; }

void sched_yield(void) {
    if (current && current->state == TASK_RUNNING) current->state = TASK_READY;
    sched_need_switch = true;
}

void sched_sleep(u64 ms) {
    if (!current) return;
    u64 ticks = ms / 10;
    if (ticks == 0) ticks = 1;
    current->wake_tick = pit_get_ticks() + ticks;
    current->state = TASK_SLEEPING;
    if (current->proc && current->proc->pid > 0) current->proc->state = PROC_SLEEPING;
    sched_need_switch = true;
}

void sched_block_current(u64 wake_tick) {
    if (!current) return;
    current->state = TASK_SLEEPING;
    if (current->proc && current->proc->pid > 0) current->proc->state = PROC_SLEEPING;
    current->wake_tick = wake_tick;
    sched_need_switch = true;
}

void sched_task_exit(void) {
    if (current) current->state = TASK_DEAD;
    sched_need_switch = true;
}

void sched_wake_proc(struct proc *p) {
    if (!p) return;
    for (int i = 0; i < MAX_TASKS; i++) {
        if (tasks[i].proc == p && tasks[i].state == TASK_SLEEPING) {
            tasks[i].state = TASK_READY;
            tasks[i].wake_tick = 0;
            if (p->pid > 0 && p->state == PROC_SLEEPING) p->state = PROC_READY;
            sched_need_switch = true;
        }
    }
}

struct proc *sched_current_proc(void) {
    if (!current) return proc_kernel();
    return current->proc ? current->proc : proc_kernel();
}

u64 sched_current_rsp(void) { return current ? current->rsp : 0; }
void sched_set_current_rsp(u64 rsp) { if (current) current->rsp = rsp; }
u64 sched_get_ticks(void) { return sched_ticks; }

u64 sched_switch_from_interrupt(u64 current_rsp) {
    /* kmain has not handed control to a task yet; never switch it out. */
    if (!started || !current) return current_rsp;
    current->rsp = current_rsp;

    if (current->user && current->proc && current->proc->pid > 0)
        proc_check_signals((void *)current_rsp);

    if (!sched_need_switch && current->state == TASK_RUNNING) return current_rsp;

    task_t *prev = current;
    if (prev->proc && prev->proc->pid > 0) {
        prev->proc->fs_base = qnu_rdmsr(MSR_FS_BASE);
        prev->proc->gs_base = qnu_rdmsr(MSR_GS_BASE);
    }
    task_t *next = prev->next;
    for (int i = 0; i <= MAX_TASKS && next; i++) {
        if (next->state == TASK_READY || next->state == TASK_RUNNING) break;
        next = next->next;
    }
    if (!next) next = prev;

    if (next != prev) {
        if (prev->state == TASK_RUNNING) {
            prev->state = TASK_READY;
            if (prev->proc && prev->proc->pid > 0 && prev->proc->state == PROC_RUNNING)
                prev->proc->state = PROC_READY;
        }
        next->state = TASK_RUNNING;
        if (next->proc && next->proc->pid > 0) next->proc->state = PROC_RUNNING;
        current = next;
        sched_kernel_rsp0 = next->kernel_stack_top;
        tss_set_rsp0(next->kernel_stack_top);
        vmm_switch(next->cr3);
        qnu_wrmsr(MSR_FS_BASE, next->proc && next->proc->pid > 0 ? next->proc->fs_base : 0);
        qnu_wrmsr(MSR_GS_BASE, next->proc && next->proc->pid > 0 ? next->proc->gs_base : 0);
        proc_set_current(next->proc ? next->proc : proc_kernel());
    }
    sched_need_switch = false;
    return current->rsp;
}

void sched_ps(void) {
    log_write("SLOT STATE   PID NAME\n");
    for (int i = 0; i < MAX_TASKS; i++) {
        if (tasks[i].state == TASK_DEAD) continue;
        const char *st = tasks[i].state == TASK_RUNNING ? "RUN" :
                         tasks[i].state == TASK_READY ? "READY" :
                         tasks[i].state == TASK_SLEEPING ? "SLEEP" : "DEAD";
        int pid = tasks[i].proc ? tasks[i].proc->pid : 0;
        log_printf("%d    %s  %d   %s%s\n", i, st, pid, tasks[i].name,
                   &tasks[i] == current ? " *" : "");
    }
}
