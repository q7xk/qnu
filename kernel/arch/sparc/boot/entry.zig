extern fn kmain() noreturn;

var stack: [16384]u8 align(16) linksection(".bss") = undefined;

pub export fn _start() callconv(.naked) noreturn {
    asm volatile (
        \\mov %[stack_top], %%sp
        \\call kmain
        \\nop
        \\1:
        \\ba 1b
        \\nop
        :
        : [stack_top] "r" (@intFromPtr(&stack) + stack.len),
    );
}
