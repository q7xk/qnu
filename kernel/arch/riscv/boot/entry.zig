// kernel/arch/riscv/boot/entry.zig: QNU entry source module.
extern fn kmain() noreturn;

var stack: [16384]u8 align(16) linksection(".bss") = undefined;

pub export fn _start() callconv(.naked) noreturn {
    asm volatile (
        \\mv sp, %[stack_top]
        \\call kmain
        \\1:
        \\wfi
        \\j 1b
        :
        : [stack_top] "r" (@intFromPtr(&stack) + stack.len),
    );
}
