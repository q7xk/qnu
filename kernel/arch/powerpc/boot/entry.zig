// kernel/arch/powerpc/boot/entry.zig: QNU entry source module.
extern fn kmain() noreturn;

var stack: [16384]u8 align(16) linksection(".bss") = undefined;

pub export fn _start() callconv(.naked) noreturn {
    asm volatile (
        \\mr 1, %[stack_top]
        \\bl kmain
        \\1:
        \\b 1b
        :
        : [stack_top] "r" (@intFromPtr(&stack) + stack.len),
    );
}
