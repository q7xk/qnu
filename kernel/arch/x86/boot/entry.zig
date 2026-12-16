extern fn kmain() noreturn;

var stack: [16384]u8 align(16) linksection(".bss") = undefined;

pub export fn _start() callconv(.naked) noreturn {
    asm volatile (
        \\mov %[stack_top], %%esp
        \\xor %%eax, %%eax
        \\call kmain
        \\1:
        \\hlt
        \\jmp 1b
        :
        : [stack_top] "r" (@intFromPtr(&stack) + stack.len),
    );
}
