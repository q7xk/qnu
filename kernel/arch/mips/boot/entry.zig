// kernel/arch/mips/boot/entry.zig: QNU entry source module.
extern fn kmain() noreturn;

var stack: [16384]u8 align(16) linksection(".bss") = undefined;

pub export fn _start() callconv(.naked) noreturn {
    asm volatile (
        \\move $sp, %[stack_top]
        \\jal kmain
        \\nop
        \\1:
        \\b 1b
        \\nop
        :
        : [stack_top] "r" (@intFromPtr(&stack) + stack.len),
    );
}
