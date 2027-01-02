#include <qnu/arch.h>
#include <qnu/log.h>

void gdt_init(void);
void idt_init(void);
void pic_init(void);

static inline void qnu_cpuid(u32 leaf, u32 sub, u32 *a, u32 *b, u32 *c, u32 *d) {
    __asm__ volatile("cpuid" : "=a"(*a), "=b"(*b), "=c"(*c), "=d"(*d)
                     : "a"(leaf), "c"(sub));
}
static inline u64 read_cr4(void) { u64 v; __asm__ volatile("mov %%cr4,%0":"=r"(v)); return v; }
static inline void write_cr4(u64 v) { __asm__ volatile("mov %0,%%cr4"::"r"(v):"memory"); }
static inline u64 read_msr(u32 m) {
    u32 lo, hi;
    __asm__ volatile("rdmsr" : "=a"(lo), "=d"(hi) : "c"(m));
    return ((u64)hi << 32) | lo;
}
static inline void write_msr(u32 m, u64 v) {
    __asm__ volatile("wrmsr" : : "c"(m), "a"((u32)v), "d"((u32)(v >> 32)) : "memory");
}

void arch_cpu_init(void) {
    gdt_init();
    idt_init();

    u32 a, b, c, d;
    u64 orig = read_cr4();
    u64 cr4 = orig;
    qnu_cpuid(0, 0, &a, &b, &c, &d);
    u32 maxleaf = a;
    if (maxleaf >= 7) {
        qnu_cpuid(7, 0, &a, &b, &c, &d);
        if (b & (1u << 7)) cr4 |= 1ULL << 20; /* SMEP: no kernel execution of user pages */
        /* SMAP (bit 21) intentionally left off: stac/clac are unavailable on
           CPUs/emulators that do not implement it. */
    }
    /* Enable NXE in EFER so userland PTE_NX bits are architectural, not reserved. */
    qnu_cpuid(0x80000000, 0, &a, &b, &c, &d);
    if (a >= 0x80000001) {
        qnu_cpuid(0x80000001, 0, &a, &b, &c, &d);
        if (d & (1u << 20))
            write_msr(0xC0000080, read_msr(0xC0000080) | (1ULL << 11));
    }
    /* FS/GS bases are kept in MSRs; CR4.FSGSBASE is not required. */
    if (cr4 != orig) write_cr4(cr4);
}

void interrupts_init(void) {
    pic_init();
    __asm__ volatile ("sti");
}
