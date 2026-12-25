// kernel/arch/arm/boot/entry.zig: QNU entry source module.
extern fn kmain() noreturn;

var stack: [16384]u8 align(16) linksection(".bss") = undefined;

pub export fn _start() callconv(.naked) noreturn {
    asm volatile (
        \\mov sp, %[stack_top]
        \\bl kmain
        \\1:
        \\wfe
        \\b 1b
        :
        : [stack_top] "r" (@intFromPtr(&stack) + stack.len),
    );
}
