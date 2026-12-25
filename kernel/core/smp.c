// kernel/core/smp.c: symmetric multiprocessing startup (icr_wait, smp_send_ipi, smp_boot_ap).
#include <qnu/acpi.h>
#include <qnu/lapic.h>
#include <qnu/log.h>
#include <qnu/types.h>

#define MAX_CPUS 64
#define LAPIC_ICR_LO 0x300
#define LAPIC_ICR_HI 0x310
#define ICR_INIT     0x00000500
#define ICR_STARTUP  0x00000600
#define ICR_DELIVS   0x00001000
#define ICR_ASSERT   0x00004000
#define ICR_LEVEL    0x00008000

typedef struct {
    u32 apic_id;
    bool online;
    bool bsp;
    int current_pid;
} cpu_info_t;

static cpu_info_t cpus[MAX_CPUS];
static volatile u32 total_cpus = 1;
static volatile u32 online_cpus = 1;

static void icr_wait(volatile u32 *lapic) {
    for (int i = 0; i < 100000; i++) {
        if ((lapic[LAPIC_ICR_LO / 4] & ICR_DELIVS) == 0) return;
    }
}

void smp_send_ipi(u32 apic_id, u32 vector) {
    u64 base = (u64)acpi_madt_lapic();
    if (!base) return;
    volatile u32 *lapic = (volatile u32 *)base;
    lapic[LAPIC_ICR_HI / 4] = apic_id << 24;
    lapic[LAPIC_ICR_LO / 4] = vector | ICR_ASSERT;
    icr_wait(lapic);
}

static void smp_boot_ap(u32 apic_id, u8 vector_page) {
    u64 base = (u64)acpi_madt_lapic();
    if (!base) return;
    volatile u32 *lapic = (volatile u32 *)base;

    lapic[LAPIC_ICR_HI / 4] = apic_id << 24;
    lapic[LAPIC_ICR_LO / 4] = ICR_INIT | ICR_LEVEL | ICR_ASSERT;
    icr_wait(lapic);

    lapic[LAPIC_ICR_HI / 4] = apic_id << 24;
    lapic[LAPIC_ICR_LO / 4] = ICR_INIT | ICR_LEVEL;
    icr_wait(lapic);

    for (int sipi = 0; sipi < 2; sipi++) {
        lapic[LAPIC_ICR_HI / 4] = apic_id << 24;
        lapic[LAPIC_ICR_LO / 4] = ICR_STARTUP | vector_page;
        icr_wait(lapic);
    }
}

void smp_init(void) {
    u32 n = 1; /* SMP disabled: avoid AP boot page fault */
    if (n > MAX_CPUS) n = MAX_CPUS;
    total_cpus = n;
    online_cpus = 1;

    for (u32 i = 0; i < n; i++) {
        cpus[i].apic_id = i;
        cpus[i].bsp = (i == 0);
        cpus[i].online = (i == 0);
        cpus[i].current_pid = -1;
    }

    for (u32 i = 1; i < n; i++) {
        smp_boot_ap(cpus[i].apic_id, 0x08);
        /* Do not mark AP online until it executes smp_ap_online_ack() */
    }

    log_printf("[SMP] detected %u CPUs, online %u (APs awaiting trampoline ack)\n",
               total_cpus, online_cpus);
}

void smp_ap_online_ack(u32 apic_id) {
    for (u32 i = 0; i < total_cpus; i++) {
        if (cpus[i].apic_id == apic_id && !cpus[i].online) {
            cpus[i].online = true;
            __atomic_add_fetch(&online_cpus, 1, __ATOMIC_SEQ_CST);
            break;
        }
    }
}

void smp_tlb_shootdown(u64 vaddr) {
#if defined(__x86_64__)
    __asm__ volatile("invlpg (%0)" :: "r"(vaddr) : "memory");
#else
    (void)vaddr;
#endif
    for (u32 i = 0; i < total_cpus; i++) {
        if (cpus[i].online && !cpus[i].bsp) {
            smp_send_ipi(cpus[i].apic_id, 0xFE);
        }
    }
}

u32 smp_online_cpus(void) { return online_cpus; }
u32 smp_cpu_count(void) { return total_cpus; }
u32 smp_current_cpu(void) { return 0; }
