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

void arch_cpu_init(void) {
    gdt_init();
    idt_init();

    u32 a, b, c, d;
    u64 cr4 = read_cr4();
    qnu_cpuid(0, 0, &a, &b, &c, &d);
    u32 maxleaf = a;
    qnu_cpuid(1, 0, &a, &b, &c, &d);
    if (c & (1u << 0)) cr4 |= 1ULL << 16;  /* FSGSBASE (arch_prctl ARCH_SET_FS) */
    if (maxleaf >= 7) {
        qnu_cpuid(7, 0, &a, &b, &c, &d);
        if (b & (1u << 7))  cr4 |= 1ULL << 20; /* SMEP */
        if (b & (1u << 20)) cr4 |= 1ULL << 21; /* SMAP */
    }
    log_printf("[cpu] maxleaf=%u cr4=%lx\n", maxleaf, cr4);
    /* write_cr4(cr4); */
}

void interrupts_init(void) {
    pic_init();
    __asm__ volatile ("sti");
}
