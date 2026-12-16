extern fn main(argc: usize, argv: [*][*:0]u8) i32;

pub export fn _start() callconv(.naked) noreturn {
    asm volatile (
        \\mov (%%rsp), %%rdi
        \\mov 8(%%rsp), %%rsi
        \\call main
        \\mov %%rax, %%rdi
        \\mov $60, %%rax
        \\syscall
    );
}
