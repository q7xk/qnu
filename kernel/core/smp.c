#include <qnu/acpi.h>
#include <qnu/boot.h>
#include <qnu/lapic.h>
#include <qnu/log.h>
#include <qnu/types.h>

/* AP startup trampoline (stage-1 bring-up): real-mode stub at phys
 * 0x8000 that switches the AP to 32-bit protected mode, writes its
 * APIC id to the mailbox at 0x8F00+id*4, then halts. APs are PARKED
 * there: online for accounting, never scheduled (per-CPU GDT/IDT/
 * stacks and a 64-bit entry are the next stage). Assembled offline
 * from the .code16/.code32 source kept in docs/MODULES_RUST.md notes:
 * cli; lgdt; PE=1; ljmp; flat segs; esp=0x9000; mov APIC_ID reg to
 * mailbox; hlt loop. Page 0x8000 is reserved in pmm_init. */
static const unsigned char ap_trampoline[] = {
    0xfa,0x31,0xc0,0x8e,0xd8,0x8e,0xc0,0x8e,0xd0,0xbc,0x00,0x7c,
    0x0f,0x01,0x16,0x64,0x80,0x0f,0x20,0xc0,0x66,0x83,0xc8,0x01,
    0x0f,0x22,0xc0,0xea,0x20,0x80,0x08,0x00,0x66,0xb8,0x10,0x00,
    0x8e,0xd8,0x8e,0xc0,0x8e,0xe0,0x8e,0xe8,0x8e,0xd0,0xbc,0x00,
    0x90,0x00,0x00,0xa1,0x20,0x00,0xe0,0xfe,0xc1,0xe8,0x18,0xc1,
    0xe0,0x02,0x05,0x00,0x8f,0x00,0x00,0xc7,0x00,0xce,0x11,0x0a,
    0x00,0xf4,0xeb,0xfd,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,
    0xff,0xff,0x00,0x00,0x00,0x9a,0xcf,0x00,0xff,0xff,0x00,0x00,
    0x00,0x92,0xcf,0x00,0x17,0x00,0x4c,0x80,0x00,0x00,
};
#define AP_TRAMP_PHYS 0x8000ULL
#define AP_MAILBOX_PHYS 0x8F00ULL
#define AP_ACK_MAGIC 0xA11CEu

static volatile u32 *smp_lapic(void) {
    u64 base = (u64)acpi_madt_lapic();
    if (!base) return NULL;
    return (volatile u32 *)(base + boot_info_get()->hhdm_offset);
}

static void smp_delay(int iters) {
    for (volatile int i = 0; i < iters; i++) {
        __asm__ volatile("pause");
    }
}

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
    volatile u32 *lapic = smp_lapic();
    if (!lapic) return;
    lapic[LAPIC_ICR_HI / 4] = apic_id << 24;
    lapic[LAPIC_ICR_LO / 4] = vector | ICR_ASSERT;
    icr_wait(lapic);
}

/* INIT/SIPI sequence, then poll the AP mailbox for the trampoline's
 * ack. Returns true when the AP acknowledged (parked in its hlt
 * loop). Delays follow the usual ~10ms INIT and 200us SIPI lore,
 * approximated with pause loops calibrated generously. */
static bool smp_boot_ap(u32 apic_id) {
    if (apic_id >= 64) return false; /* mailbox is one reserved page */
    volatile u32 *lapic = smp_lapic();
    if (!lapic) return false;

    lapic[LAPIC_ICR_HI / 4] = apic_id << 24;
    lapic[LAPIC_ICR_LO / 4] = ICR_INIT | ICR_LEVEL | ICR_ASSERT;
    icr_wait(lapic);
    smp_delay(200000);

    lapic[LAPIC_ICR_HI / 4] = apic_id << 24;
    lapic[LAPIC_ICR_LO / 4] = ICR_INIT | ICR_LEVEL;
    icr_wait(lapic);
    smp_delay(200000);

    for (int sipi = 0; sipi < 2; sipi++) {
        lapic[LAPIC_ICR_HI / 4] = apic_id << 24;
        lapic[LAPIC_ICR_LO / 4] = ICR_STARTUP | (AP_TRAMP_PHYS >> 12);
        icr_wait(lapic);
        smp_delay(20000);
    }

    volatile u32 *mailbox = (volatile u32 *)(AP_MAILBOX_PHYS + boot_info_get()->hhdm_offset);
    for (int i = 0; i < 2000000; i++) {
        if (mailbox[apic_id] == AP_ACK_MAGIC) return true;
        __asm__ volatile("pause");
    }
    return false;
}

void smp_init(void) {
    u32 n = acpi_madt_cpus();
    if (n == 0) n = 1;
    if (n > MAX_CPUS) n = MAX_CPUS;
    total_cpus = n;
    online_cpus = 1;

    for (u32 i = 0; i < n; i++) {
        cpus[i].apic_id = acpi_madt_apic_id(i);
        cpus[i].bsp = (i == 0);
        cpus[i].online = (i == 0);
        cpus[i].current_pid = -1;
    }

    if (n > 1) {
        /* Install the trampoline at phys 0x8000 (via HHDM) and clear
         * the mailbox page region 0x8F00..0x9000. */
        u64 hhdm = boot_info_get()->hhdm_offset;
        volatile unsigned char *dst = (volatile unsigned char *)(AP_TRAMP_PHYS + hhdm);
        for (unsigned i = 0; i < sizeof(ap_trampoline); i++) dst[i] = ap_trampoline[i];
        volatile u32 *mailbox = (volatile u32 *)(AP_MAILBOX_PHYS + hhdm);
        for (int i = 0; i < 64; i++) mailbox[i] = 0;
        __asm__ volatile("" ::: "memory");

        for (u32 i = 1; i < n; i++) {
            if (smp_boot_ap(cpus[i].apic_id)) {
                cpus[i].online = true;
                online_cpus++;
            } else {
                log_printf("[SMP] AP apic=%u did not ack (left offline)\n", cpus[i].apic_id);
            }
        }
    }

    log_printf("[SMP] detected %u CPUs, online %u (APs parked at trampoline, stage-1)\n",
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
    /* No IPI is sent: APs are parked in 32-bit hlt loops with no IDT
     * or kernel CR3, and vector 0xFE has no gate. Local flush only
     * until APs run kernel code (stage-2). */
    (void)smp_send_ipi;
}

u32 smp_online_cpus(void) { return online_cpus; }
u32 smp_cpu_count(void) { return total_cpus; }
u32 smp_current_cpu(void) { return 0; }
