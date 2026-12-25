// user/lib/start.zig: userland ELF entry startup in Zig (main, sys_exit).
extern fn main(argc: c_int, argv: [*]?[*:0]u8) c_int;

fn sys_exit(code: usize) noreturn {
    _ = asm volatile ("syscall"
        : [ret] "={rax}" (-> usize),
        : [n] "{rax}" (@as(usize, 60)),
          [a1] "{rdi}" (code),
        : .{ .rcx = true, .r11 = true, .memory = true });
    while (true) {}
}

pub export fn _start() callconv(.naked) noreturn {
    asm volatile (
        \\ xor %%rbp, %%rbp
        \\ mov (%%rsp), %%rdi
        \\ lea 8(%%rsp), %%rsi
        \\ and $-16, %%rsp
        \\ call main
        \\ mov %%rax, %%rdi
        \\ mov $60, %%eax
        \\ syscall
        \\1: hlt
        \\ jmp 1b
    );
    // Zig requires a body; naked means asm is emitted, but keep noreturn.
    while (true) {}
}
