extern fn syscall_dispatch() callconv(.c) u64;
extern var sched_kernel_rsp0: u64;
extern var sched_need_switch: u8;
extern fn sched_set_current_rsp() callconv(.c) void;
extern fn sched_switch_from_interrupt() callconv(.c) u64;

pub export var syscall_user_rsp: u64 linksection(".bss") = 0;

pub export fn syscall_entry() callconv(.naked) noreturn {
    asm volatile (
        \\cli
        \\stac
        \\mov %%rsp, syscall_user_rsp(%%rip)
        \\mov sched_kernel_rsp0(%%rip), %%rsp
        \\pushq $0x1B
        \\pushq syscall_user_rsp(%%rip)
        \\push %%r11
        \\pushq $0x23
        \\push %%rcx
        \\pushq $0
        \\pushq $0x100
        \\push %%r15
        \\push %%r14
        \\push %%r13
        \\push %%r12
        \\push %%r11
        \\push %%r10
        \\push %%r9
        \\push %%r8
        \\push %%rbp
        \\push %%rdi
        \\push %%rsi
        \\push %%rdx
        \\push %%rcx
        \\push %%rbx
        \\push %%rax
        \\mov %%rsp, %%rdi
        \\call sched_set_current_rsp
        \\mov (%%rsp), %%rdi
        \\mov 40(%%rsp), %%rsi
        \\mov 32(%%rsp), %%rdx
        \\mov 24(%%rsp), %%rcx
        \\mov 72(%%rsp), %%r8
        \\mov 56(%%rsp), %%r9
        \\call syscall_dispatch
        \\mov %%rax, (%%rsp)
        \\cmpb $0, sched_need_switch(%%rip)
        \\je 1f
        \\mov %%rsp, %%rdi
        \\call sched_switch_from_interrupt
        \\mov %%rax, %%rsp
        \\1:
        \\clac
        \\pop %%rax
        \\pop %%rbx
        \\pop %%rcx
        \\pop %%rdx
        \\pop %%rsi
        \\pop %%rdi
        \\pop %%rbp
        \\pop %%r8
        \\pop %%r9
        \\pop %%r10
        \\pop %%r11
        \\pop %%r12
        \\pop %%r13
        \\pop %%r14
        \\pop %%r15
        \\add $16, %%rsp
        \\iretq
    );
}
