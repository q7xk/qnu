// kernel/include/qnu/frame.h: defines task_frame_init.
#ifndef QNU_FRAME_H
#define QNU_FRAME_H

#include <qnu/types.h>

/*
 * Register frame built by common_{isr,irq}_stub and by syscall_entry.
 * The field order MUST stay in sync with the push order in asm:
 * low address -> rax ... r15, vector, error_code, rip, cs, rflags, rsp, ss.
 */
typedef struct task_frame {
    u64 rax, rbx, rcx, rdx, rsi, rdi, rbp;
    u64 r8, r9, r10, r11, r12, r13, r14, r15;
    u64 vector, error_code;
    u64 rip, cs, rflags, rsp, ss;
} task_frame_t;

#define QNU_FRAME_USER_CS   0x23
#define QNU_FRAME_USER_SS   0x1B
#define QNU_FRAME_KERNEL_CS 0x08
#define QNU_FRAME_KERNEL_SS 0x10
#define QNU_FRAME_IF        0x202
#define QNU_FRAME_SYSCALL   0x100

_Static_assert(sizeof(task_frame_t) == 176, "task_frame_t must match asm frame");

void task_frame_init(task_frame_t *f, u64 rip, u64 rsp, bool user, u64 arg0);

#endif
