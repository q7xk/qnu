extern fn kmain() noreturn;

var stack: [16384]u8 align(16) linksection(".bss") = undefined;

pub export fn _start() callconv(.naked) noreturn {
    asm volatile (
        \\cli
        \\lea %[stack_top], %%rsp
        \\xor %%rbp, %%rbp
        \\call kmain
        \\1:
        \\cli
        \\hlt
        \\jmp 1b
        :
        : [stack_top] "p" (@intFromPtr(&stack) + stack.len),
    );
}
