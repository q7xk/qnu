// kernel/arch/aarch64/cpu/arch_aarch64.c: defines arch_aarch64_halt, arch_aarch64_irq_enable, arch_aarch64_irq_disable.
#include <qnu/log.h>
#include <qnu/types.h>

void arch_aarch64_halt(void) {
#if defined(__aarch64__)
    __asm__ volatile("wfe");
#endif
}

void arch_aarch64_irq_enable(void) {
#if defined(__aarch64__)
    __asm__ volatile("msr daifclr, #2");
#endif
}

void arch_aarch64_irq_disable(void) {
#if defined(__aarch64__)
    __asm__ volatile("msr daifset, #2");
#endif
}

void arch_aarch64_init(void) {
    log_write("[AArch64] CPU/MMU foundation initialized\n");
}
