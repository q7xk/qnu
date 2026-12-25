// kernel/arch/arm64/boot/entry.zig: QNU entry source module.
extern fn kmain() noreturn;

var stack: [65536]u8 align(16) linksection(".bss") = undefined;

pub export fn _start() callconv(.naked) noreturn {
    asm volatile (
        \\mov %[stack_top], %%x1
        \\mov %%x1, sp
        \\bl kmain
        \\1:
        \\wfe
        \\b 1b
        :
        : [stack_top] "r" (@intFromPtr(&stack) + stack.len),
    );
}
