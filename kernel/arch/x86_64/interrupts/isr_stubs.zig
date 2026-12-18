const std = @import("std");

extern fn isr_handler() callconv(.c) void;
extern fn irq_handler() callconv(.c) void;
extern fn sched_switch_from_interrupt() callconv(.c) u64;

const push_regs =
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
;

const pop_regs =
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
;

export fn common_isr_stub() callconv(.naked) noreturn {
    asm volatile (push_regs ++ "\n" ++
            \\mov %%rsp, %%rdi
            \\call isr_handler
            \\mov %%rsp, %%rdi
            \\call sched_switch_from_interrupt
            \\mov %%rax, %%rsp
        ++ "\n" ++ pop_regs ++ "\n" ++
            \\add $16, %%rsp
            \\iretq
    );
}

export fn common_irq_stub() callconv(.naked) noreturn {
    asm volatile (push_regs ++ "\n" ++
            \\mov %%rsp, %%rdi
            \\call irq_handler
            \\mov %%rsp, %%rdi
            \\call sched_switch_from_interrupt
            \\mov %%rax, %%rsp
        ++ "\n" ++ pop_regs ++ "\n" ++
            \\add $16, %%rsp
            \\iretq
    );
}

comptime {
    for (0..32) |i| {
        const has_err = (i == 8 or (i >= 10 and i <= 14) or i == 17 or i == 21 or i == 29 or i == 30);
        const name = std.fmt.comptimePrint("isr{d}", .{i});
        const body = if (has_err)
            std.fmt.comptimePrint(
                ".global {s}\n{s}:\n    pushq ${d}\n    jmp common_isr_stub\n",
                .{ name, name, i },
            )
        else
            std.fmt.comptimePrint(
                ".global {s}\n{s}:\n    pushq $0\n    pushq ${d}\n    jmp common_isr_stub\n",
                .{ name, name, i },
            );
        asm (body);
    }

    for (0..16) |i| {
        const name = std.fmt.comptimePrint("irq{d}", .{i});
        const vec = 32 + i;
        const body = std.fmt.comptimePrint(
            ".global {s}\n{s}:\n    pushq $0\n    pushq ${d}\n    jmp common_irq_stub\n",
            .{ name, name, vec },
        );
        asm (body);
    }

    // Stub tables referenced by arch/idt.c (idt_init)
    asm (".global isr_stub_table\nisr_stub_table:");
    for (0..32) |i| {
        asm (std.fmt.comptimePrint("\n    .quad isr{d}", .{i}));
    }
    asm ("\n");
    asm (".global irq_stub_table\nirq_stub_table:");
    for (0..16) |i| {
        asm (std.fmt.comptimePrint("\n    .quad irq{d}", .{i}));
    }
    asm ("\n");

    // Vector 48 = syscall entry, referenced by arch/idt.c
    asm (".global isr48\nisr48:\n    pushq $0\n    pushq $48\n    jmp common_isr_stub\n");
}
