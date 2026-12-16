#include <qnu/log.h>
#include <qnu/types.h>

void arch_riscv64_halt(void) {
#if defined(__riscv)
    __asm__ volatile("wfi");
#endif
}

void arch_riscv64_irq_enable(void) {
#if defined(__riscv)
    __asm__ volatile("csrsi sstatus, 2");
#endif
}

void arch_riscv64_irq_disable(void) {
#if defined(__riscv)
    __asm__ volatile("csrci sstatus, 2");
#endif
}

void arch_riscv64_init(void) {
    log_write("[RISC-V 64] CPU/MMU foundation initialized\n");
}
