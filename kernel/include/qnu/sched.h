#ifndef QNU_SCHED_H
#define QNU_SCHED_H

#include <qnu/types.h>
#include <qnu/frame.h>

struct proc;

typedef enum { TASK_READY = 0, TASK_RUNNING, TASK_SLEEPING, TASK_DEAD } task_state_t;

/* Kernel stack top of the running task; syscall_entry loads RSP from this. */
extern u64 sched_kernel_rsp0;
/* Set by the timer tick (and by blocking syscalls) to request a switch. */
extern volatile bool sched_need_switch;

void sched_init(void);
void sched_start(void);            /* jumps into the first task, never returns */
void sched_tick(void);
void sched_yield(void);
void sched_sleep(u64 ms);
u64 sched_get_ticks(void);
void sched_ps(void);

int sched_create_kernel_thread(const char *name, void (*entry)(void *), void *arg);
int sched_create_user_task(struct proc *p, u64 cr3);
void sched_activate_task(int slot); /* READY after the caller fills the frame */
void sched_update_task_cr3(int slot, u64 cr3);
task_frame_t *sched_task_frame(int slot);
void sched_free_task(int slot);
void sched_block_current(u64 wake_tick);
void sched_task_exit(void);
void sched_wake_proc(struct proc *p);
struct proc *sched_current_proc(void);
u64 sched_current_rsp(void);
void sched_set_current_rsp(u64 rsp);
u64 sched_switch_from_interrupt(u64 current_rsp);
void sched_request_switch(void);

#endif
