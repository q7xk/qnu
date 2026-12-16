pub export fn gdt_flush() callconv(.naked) void {
    asm volatile (
        \\lgdt (%%rdi)
        \\push $0x08
        \\lea 1f(%%rip), %%rax
        \\push %%rax
        \\lretq
        \\1:
        \\mov $0x10, %%ax
        \\mov %%ax, %%ds
        \\mov %%ax, %%es
        \\mov %%ax, %%ss
        \\xor %%ax, %%ax
        \\mov %%ax, %%fs
        \\mov %%ax, %%gs
        \\ret
    );
}

pub export fn tss_flush() callconv(.naked) void {
    asm volatile (
        \\mov $0x28, %%ax
        \\ltr %%ax
        \\ret
    );
}
